using System;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.Reflection;
using UnityEditor;
using UnityEngine;
using UnityEngine.EventSystems;
using UnityEngine.UI;

/// <summary>
/// EditMode tests of the caught TV's words (FrontRoomsCaughtTvWords), built on an empty object: no game, no scene, no stage, no sound.
/// What stands on a page is read back from Unity's own text layout (a TextGenerator with each Text's settings), never from the class's
/// own numbers. Covered: A (beside the set) in ten languages, with no RULE line and each of the seven, in five shapes; B (under it) in
/// ten languages and five shapes; C (on its glass) in ten languages with the eight logs: every row inside its column and the frame, none
/// over another, the rows of one line on one baseline and on whole pixels, the log in two columns with every word there, the last line
/// above the frame's foot. The staircase: the cards' order and times, the hairline's tick, Reduce Motion's one hand-over. The lift, frame by
/// frame, against the caught card's own numbers in FrontRooms3DGame (private, so by reflection). A window that changes. TRY AGAIN's click.
/// Batch: -executeMethod FrontRoomsCaughtTvWordsTests.RunBatch -quit (throws on FAIL), with graphics (text layout, C's texture):
/// fr test map FrontRoomsCaughtTvWordsTests --graphics. -caughtTvWordsTable FILE writes what every page measured. ASCII, no tuples.
/// </summary>
public static class FrontRoomsCaughtTvWordsTests
{
    const string TableFlag = "-caughtTvWordsTable";
    const float Frame = 1f / 60f;
    static readonly Vector2Int Full = new Vector2Int(1920, 1080);
    // The shapes the game offers (16:9, 16:10, 21:9, 32:9) and a monitor's 4:3, two of them at sizes that round the type.
    static readonly Vector2Int[] Shapes = { Full, new Vector2Int(1440, 900), new Vector2Int(1024, 768), new Vector2Int(2560, 1080), new Vector2Int(3840, 1080) };

    static int checks;
    static GameObject holder;
    static List<string> table;

    [MenuItem("FrontRooms/Map/Test caught TV words")]
    public static void Run() => Execute();

    public static void RunBatch() => Execute();

    static void Execute()
    {
        checks = 0;
        var args = Environment.GetCommandLineArgs();
        var flag = Array.IndexOf(args, TableFlag);
        table = flag >= 0 && flag + 1 < args.Length ? new List<string> { "set\tlanguage\tframe\trule\tlog rows\tright\tof\tfoot\tof" } : null;
        var language = FrontRoomsLanguage.Current;
        var clock = FrontRoomsTouchMotion.EditorClock;
        var clockStep = FrontRoomsTouchMotion.EditorStep;
        holder = new GameObject("CAUGHT TV WORDS TEST") { hideFlags = HideFlags.HideAndDontSave };
        try
        {
            Check("A: ten languages, no RULE and the seven, five shapes", () => Pages(FrontRoomsCaughtTvSet.Cart, Shapes, 7));
            Check("B: ten languages, five shapes", () => Pages(FrontRoomsCaughtTvSet.Station, Shapes, 0));
            Check("C: ten languages, no RULE and the seven, on its glass", () => Pages(FrontRoomsCaughtTvSet.Office, new[] { Full }, 7));
            FrontRoomsLanguage.PreviewForTest(FrontRoomsLanguage.All[0]);
            Check("the staircase of A, B and C: the cards .13 s apart, from 28 units right, whole at .24 s, landed at .34 s; the hairline's tick", Staircase);
            Check("Reduce Motion: every card at .6 s over .10 s, nothing moves", Still);
            Check("the lift ends on the frame the caught card's own ends, none to four log lines, Reduce Motion too; before the words it brings none", Lift);
            Check("the window changed: at rest at once when they had come, else they come as ever; C keeps one texture", Resize);
            Check("TRY AGAIN's click: once its line has come, the line with air round it, the left button alone, C's where the glass shows it", Click);
        }
        finally
        {
            UnityEngine.Object.DestroyImmediate(holder);
            FrontRoomsLanguage.PreviewForTest(language);
            FrontRoomsTouchMotion.EditorClock = clock;
            FrontRoomsTouchMotion.EditorStep = clockStep;
            if (table != null) File.WriteAllText(args[flag + 1], string.Join("\n", table) + "\n");
        }
        Debug.Log("[CaughtTvWordsTests] PASS (" + checks + " checks)");
    }

    // ---------------------------------------------------------------- the pages

    static string Pages(FrontRoomsCaughtTvSet set, Vector2Int[] shapes, int rules)
    {
        foreach (var language in FrontRoomsLanguage.All)
        {
            FrontRoomsLanguage.PreviewForTest(language);
            for (var rule = -1; rule < rules; rule++)
            {
                var log = LogLines(rule);
                foreach (var shape in shapes)
                {
                    var words = Build(set, shape, log);
                    words.Tick(999f);
                    var page = language.Code + "\t" + shape.x + "x" + shape.y + "\t" + (rule + 1);
                    var wrong = Problem(set, shape, log, page);
                    words.Dispose();
                    if (wrong != null) return page.Replace('\t', ' ') + ": " + wrong;
                }
            }
        }
        return null;
    }

    // One thing that stands on the page, in units, y down. The key cap has no baseline: its middle stands in for it.
    sealed class Piece
    {
        public string Name, Words;
        public int Card;
        public float Left, Baseline, Middle;    // where its box starts; its baseline; the middle of its capitals
        public Rect Ink;
    }

    // What is wrong with the page that stands under holder, at rest; null when nothing is.
    static string Problem(FrontRoomsCaughtTvSet set, Vector2Int frame, string[] log, string page)
    {
        float k;
        var all = Pieces(out k);
        // What the rows may use: A its column, B the content frame, C the width of its four numbers.
        var f = FrontRooms3DGame.HudFramePixels(frame.x, frame.y);
        bool beside = set == FrontRoomsCaughtTvSet.Cart, glass = set == FrontRoomsCaughtTvSet.Office;
        var left = glass ? 360f : (f.xMin + (beside ? .6296f * f.width : 0f)) / k;
        var right = glass ? 1560f : f.xMax / k - (beside ? 70f : 0f);
        var foot = glass ? 1080f : frame.y / k;
        var edge = .5f + 1f / k;
        float widest = 0f, lowest = 0f;
        for (var i = 0; i < all.Count; i++)
        {
            var p = all[i];
            if (p.Ink.xMin < left - edge || p.Ink.xMax > right + edge)
                return p.Name + " from " + N(p.Ink.xMin) + " to " + N(p.Ink.xMax) + ", its column " + N(left) + " to " + N(right) + " ('" + p.Words + "')";
            widest = Mathf.Max(widest, p.Ink.xMax);
            lowest = Mathf.Max(lowest, p.Ink.yMax);
            var px = p.Baseline * k;
            if (Mathf.Abs(px - Mathf.Round(px)) > .02f) return p.Name + " stands between two pixels, " + N(px);
            for (var j = 0; j < i; j++)
            {
                if (all[j].Ink.Overlaps(p.Ink)) return p.Name + " over " + all[j].Name + " ('" + p.Words + "', '" + all[j].Words + "')";
                if (all[j].Card < p.Card && all[j].Baseline >= p.Baseline) return p.Name + " stands above " + all[j].Name + ", an earlier card";
            }
        }
        if (all.Count < 12 || all[0].Ink.yMin < 24f || lowest > foot - 24f) return all.Count + " pieces from " + N(all[0].Ink.yMin) + " to " + N(lowest) + " of " + N(foot);
        for (var i = 1; i < 4; i++)
            foreach (var kind in new[] { "number ", "label " })
            {
                Piece a = Named(all, kind + (i - 1)), b = Named(all, kind + i);
                if (a.Card == b.Card && a.Baseline != b.Baseline) return b.Name + " off its row's baseline";
            }
        Piece word = Named(all, "word"), cap = Named(all, "cap");
        if (Mathf.Abs(word.Middle - cap.Middle) > 1.01f / k) return "TRY AGAIN's capitals round " + N(word.Middle) + ", the cap round " + N(cap.Middle);
        var wrong = set == FrontRoomsCaughtTvSet.Station ? null : LogProblem(all, log);
        if (wrong == null && table != null)
            table.Add(set + "\t" + page + "\t" + all.FindAll(p => p.Name.StartsWith("log value", StringComparison.Ordinal)).Count + "\t" + N(widest) + "\t" + N(right) + "\t" + N(lowest) + "\t" + N(foot));
        return wrong;
    }

    // The log: every label on one edge, every value's rows on another, right of their labels; the first row on its label's baseline; no row
    // starts with a closing mark; the words are the game's, all of them.
    static string LogProblem(List<Piece> all, string[] log)
    {
        for (var i = 0; i < log.Length; i++)
        {
            var label = Named(all, "log label " + i);
            var rows = all.FindAll(p => p.Name == "log value " + i || p.Name.StartsWith("log value " + i + " row ", StringComparison.Ordinal));
            if (label == null || rows.Count == 0) return "log line " + i + " is not there";
            if (label.Left != Named(all, "log label 0").Left || label.Baseline != rows[0].Baseline) return label.Name + " off the labels' edge or its value's baseline";
            var words = label.Words;
            foreach (var r in rows)
            {
                if (r.Left != Named(all, "log value 0").Left || r.Left < label.Ink.xMax) return r.Name + " off the values' edge";
                if (".,!?:;)\u00B7\u3001\u3002\uFF0C\uFF01\uFF1A\uFF1B\uFF1F".IndexOf(r.Words[0]) >= 0) return r.Name + " starts with a closing mark ('" + r.Words + "')";
                words += r.Words;
            }
            if (words.Replace(" ", string.Empty) != log[i].Replace(" ", string.Empty)) return "log line " + i + " reads '" + words + "', not '" + log[i] + "'";
        }
        return null;
    }

    // Every row, the hairline and the key cap of the page under holder, from Unity's own layout.
    static List<Piece> Pieces(out float scale)
    {
        var all = new List<Piece>();
        var page = Find("page");
        scale = page.GetComponentInParent<Canvas>().scaleFactor;
        using (var generator = new TextGenerator())
            foreach (var card in Cards())
                foreach (RectTransform rt in card)
                {
                    var at = card.anchoredPosition + rt.anchoredPosition;
                    var p = new Piece { Name = rt.name == "Prompt bar" ? "cap" : rt.name, Card = card.GetSiblingIndex(), Left = at.x };
                    var text = rt.GetComponent<Text>();
                    if (text == null)
                    {
                        // The hairline from its top left corner, the cap from the middle of its left side.
                        p.Ink = new Rect(at.x, -at.y - (1f - rt.pivot.y) * rt.rect.height, rt.rect.width, rt.rect.height);
                        p.Baseline = -at.y;
                        p.Middle = p.Ink.center.y;
                    }
                    else
                    {
                        if (text.text.Length == 0) continue;
                        var settings = text.GetGenerationSettings(rt.rect.size);
                        var h = Box(generator, "H", settings, at, scale);
                        p.Words = text.text;
                        p.Ink = Box(generator, text.text, settings, at, scale);
                        p.Baseline = h.yMax;
                        p.Middle = h.center.y;
                    }
                    all.Add(p);
                }
        return all;
    }

    static Rect Box(TextGenerator generator, string words, TextGenerationSettings settings, Vector2 at, float scale)
    {
        generator.Populate(words, settings);
        var v = generator.verts;
        if (v.Count == 0) throw new Exception("Unity laid out no text (no font, or no graphics: run with --graphics)");
        Vector2 low = new Vector2(float.MaxValue, float.MaxValue), high = -low;
        for (var i = 0; i + 3 < v.Count; i += 4)
        {
            if ((v[i].position - v[i + 2].position).sqrMagnitude < .01f) continue;   // a space
            for (var j = 0; j < 4; j++)
            {
                low = Vector2.Min(low, v[i + j].position);
                high = Vector2.Max(high, v[i + j].position);
            }
        }
        return Rect.MinMaxRect(at.x + low.x / scale, -at.y - high.y / scale, at.x + high.x / scale, -at.y - low.y / scale);
    }

    // ---------------------------------------------------------------- the motion

    static string Staircase()
    {
        foreach (FrontRoomsCaughtTvSet set in Enum.GetValues(typeof(FrontRoomsCaughtTvSet)))
        {
            var words = Build(set, Full, LogLines(-1));
            var start = Plan(set).WordsAt;
            var cards = Cards();
            var n = cards.Count;
            var want = set == FrontRoomsCaughtTvSet.Cart ? 9 : set == FrontRoomsCaughtTvSet.Station ? 4 : 7;
            if (n != want) return set + ": " + n + " cards, not " + want;
            float[] shown = new float[n], whole = new float[n], landed = new float[n];
            var rule = set == FrontRoomsCaughtTvSet.Cart ? Find("hairline").GetComponent<Image>() : null;
            float brightest = 0f, brightestAt = 0f;
            var dt = set == FrontRoomsCaughtTvSet.Office ? Frame : 1f / 240f;   // C draws its texture at every step
            for (var t = start - .1f; t < start + 2.2f; t += dt)
            {
                words.Tick(t);
                for (var i = 0; i < n; i++)
                {
                    float x = cards[i].anchoredPosition.x, a = Alpha(cards[i]);
                    if (shown[i] == 0f && a > 0f)
                    {
                        shown[i] = t;
                        if (x > 28f || x < 28f * Mathf.Pow(1f - dt / .34f, 4f) - .01f) return set + ": card " + i + " comes from " + N(x);
                    }
                    if (whole[i] == 0f && a >= 1f) whole[i] = t;
                    if (landed[i] == 0f && shown[i] > 0f && x == 0f) landed[i] = t;
                }
                if (words.Started != shown[0] > 0f) return set + ": Started is " + words.Started + " at " + N(t - start);
                if (rule != null && rule.color.a > brightest)
                {
                    brightest = rule.color.a;
                    brightestAt = t;
                }
            }
            for (var i = 0; i < n; i++)
            {
                var due = start + .04f + .13f * i;
                if (Off(shown[i], due, dt) || Off(whole[i], due + .24f, dt) || Off(landed[i], due + .34f, dt))
                    return set + ": card " + i + " shown " + N(shown[i] - start) + ", whole " + N(whole[i] - start) + ", landed " + N(landed[i] - start) + ", due " + N(due - start);
            }
            // The sentence is the fifth card: .07 at rest, 1 - .93 x .70 at the tick.
            if (rule != null && (Off(brightestAt, start + .04f + .13f * 4 + .18f, dt) || Mathf.Abs(brightest - .349f) > .01f || Mathf.Abs(rule.color.a - .07f) > .001f))
                return "the hairline's tick " + N(brightest) + " at " + N(brightestAt - start) + ", after it " + N(rule.color.a);
            words.Dispose();
        }
        return null;
    }

    static string Still()
    {
        var words = Build(FrontRoomsCaughtTvSet.Cart, Full, LogLines(-1), true);
        foreach (var t in new[] { .5f, .59f, .62f, .65f, .701f, 3f })
        {
            words.Tick(t);
            var a = Alpha(Cards()[0]);
            foreach (var c in Cards()) if (c.anchoredPosition.x != 0f || Alpha(c) != a) return c.name + " is not with the others at " + N(t);
            if (t < .6f ? a != 0f : t > .7f ? a != 1f : a <= 0f || a >= 1f) return "strength " + N(a) + " at " + N(t);
        }
        words.Dispose();
        return null;
    }

    static string Lift()
    {
        var now = 100f;
        FrontRoomsTouchMotion.EditorClock = () => now;
        FrontRoomsTouchMotion.EditorStep = Frame;
        var game = typeof(FrontRooms3DGame);
        const BindingFlags own = BindingFlags.NonPublic | BindingFlags.Static;
        foreach (var still in new[] { false, true })
            for (var lines = 0; lines <= 4; lines++)
            {
                var at = (still ? "Reduce Motion, " : string.Empty) + lines + " log lines, ";
                var log = LogLines(0);
                Array.Resize(ref log, lines);
                var words = Build(FrontRoomsCaughtTvSet.Cart, Full, log, still);
                words.Tick(999f);
                // The caught card's hand is the stats, the log and TRY AGAIN; the scene reloads on the first frame on which none of it moves.
                var step = (float)game.GetMethod("CardOutStepFor", own).Invoke(null, new object[] { 2 + lines, still });
                var last = (1 + lines) * step + (float)game.GetField(still ? "CardReducedOutS" : "CardOutS", own).GetRawConstantValue();
                words.Lift();
                float seen = 1f, x = 0f;
                for (var f = 1; seen > 0f; f++, now += Frame)
                {
                    words.Tick(1000f + now);
                    float most = 0f, right = 0f;
                    foreach (var c in Cards())
                    {
                        most = Mathf.Max(most, Alpha(c));
                        right = Mathf.Max(right, c.anchoredPosition.x);
                    }
                    var reloads = f * Frame >= last;
                    if (reloads != (most == 0f)) return at + "frame " + f + ": " + (reloads ? "the scene reloads over words at " + N(most) : "the words are gone before the card");
                    if (most > seen || right < x || right > (still ? 0f : 12f)) return at + "frame " + f + ": strength " + N(most) + ", " + N(right) + " to the right";
                    seen = most;
                    x = right;
                }
                words.Dispose();
            }
        var early = Build(FrontRoomsCaughtTvSet.Cart, Full, LogLines(-1));
        early.Tick(1f);
        early.Lift();
        early.Tick(9f);
        foreach (var c in Cards()) if (Alpha(c) != 0f || early.Started) return c.name + " comes after the press";
        early.Dispose();
        return null;
    }

    static string Resize()
    {
        foreach (var set in new[] { FrontRoomsCaughtTvSet.Cart, FrontRoomsCaughtTvSet.Office })
        {
            var words = Build(set, Full, LogLines(-1));
            var texture = words.OnGlass;
            if ((texture != null) != (set == FrontRoomsCaughtTvSet.Office)) return set + ": the texture is C's alone";
            words.Tick(1f);
            words.Resize(new Vector2Int(1600, 1200));
            words.Tick(1.1f);
            if (Alpha(Cards()[0]) != 0f) return set + ": the words came with the window";
            words.Tick(Plan(set).WordsAt + .1f);
            if (Alpha(Cards()[0]) <= 0f) return set + ": the words do not come after the window changed";
            words.Resize(new Vector2Int(3840, 2160));
            foreach (var c in Cards()) if (Alpha(c) != 1f || c.anchoredPosition.x != 0f) return set + ": " + c.name + " is not at rest at once";
            if (texture != null && (!ReferenceEquals(texture, words.OnGlass) || texture.height != 1620)) return "the glass's texture is " + texture.width + "x" + texture.height;
            words.Dispose();
        }
        return null;
    }

    static string Click()
    {
        foreach (var set in new[] { FrontRoomsCaughtTvSet.Cart, FrontRoomsCaughtTvSet.Office })
        {
            var glass = set == FrontRoomsCaughtTvSet.Office;
            var words = Build(set, Full, LogLines(-1));
            var clicks = 0;
            words.Clicked += () => clicks++;
            var hit = Find("try again hit");
            words.Tick(Plan(set).WordsAt + .5f);
            if (hit.gameObject.activeSelf) return set + ": a click counts before the line has come";
            words.Tick(999f);
            if (hit.gameObject.activeSelf == glass) return glass ? "C takes a click with no glass to follow" : "A takes no click";
            // A glass that shows the sheet at half its size, its corner a tenth into the frame.
            words.FromGlass = uv => new Vector2(.1f, .1f) + uv * .5f;
            words.Tick(999f);
            float k;
            var all = Pieces(out k);
            Rect cap = Named(all, "cap").Ink, word = Named(all, "word").Ink;
            var area = new Rect(hit.anchoredPosition.x, -hit.anchoredPosition.y, hit.sizeDelta.x, hit.sizeDelta.y);
            if (glass) area = new Rect((area.x - 192f) * 2f, (area.y - 432f) * 2f, area.width * 2f, area.height * 2f);
            if (area.xMin > cap.xMin - 10f || area.xMax < word.xMax + 10f || area.yMin > cap.yMin - 10f || area.yMax < cap.yMax + 10f || area.height > cap.height * 2.2f)
                return set + ": the click area " + area + " for a line from " + cap + " to " + word;
            var click = new PointerEventData(null) { button = PointerEventData.InputButton.Right };
            hit.GetComponent<EventTrigger>().OnPointerClick(click);
            if (clicks != 0) return set + ": the right button counts";
            click.button = PointerEventData.InputButton.Left;
            hit.GetComponent<EventTrigger>().OnPointerClick(click);
            if (clicks != 1) return set + ": " + clicks + " clicks of one";
            words.Lift();
            if (hit.gameObject.activeSelf) return set + ": a click counts while the words leave";
            words.Dispose();
        }
        return null;
    }

    // ---------------------------------------------------------------- what the checks build and read

    static FrontRoomsCaughtTvPlan Plan(FrontRoomsCaughtTvSet set) => FrontRoomsCaughtTvPlan.For(set);

    // A run's numbers as wide as they come, and the longest place the sentence names.
    static FrontRoomsCaughtTvWords Build(FrontRoomsCaughtTvSet set, Vector2Int frame, string[] log, bool still = false)
    {
        var place = FrontRoomsLanguage.F("{0} / LOW ROOMS", FrontRoomsLanguage.F("LEVEL B{0}", "13"));
        var stats = new FrontRoomsTouchCaught { Seconds = 3600, Zones = 38, Keys = 12, DoorsBroken = 24, Alarm = log, Where = place };
        var words = FrontRoomsCaughtTvWords.Build(holder.transform, Plan(set), stats, frame, still);
        if (words == null) throw new Exception("nothing was built (a face or the texture is missing)");
        return words;
    }

    // The log as the game hands it over (FrontRoomsCodexLines.CaughtLog): this language's longest ALARM and LOCATED, the RULE, NEXT.
    static string[] LogLines(int rule)
    {
        string why = string.Empty, how = string.Empty;
        foreach (FrontRoomsCaughtWhy w in Enum.GetValues(typeof(FrontRoomsCaughtWhy))) why = Longer(why, FrontRoomsCaughtCause.WhyLineLocal(w));
        foreach (FrontRoomsCaughtHow h in Enum.GetValues(typeof(FrontRoomsCaughtHow))) how = Longer(how, FrontRoomsCaughtCause.HowLineLocal(h));
        var lines = new List<string> { why, how };
        if (rule >= 0) lines.Add(FrontRoomsCodexLines.LogLine((FrontRoomsRule)rule));
        lines.Add(FrontRoomsLanguage.T("NEXT: LEVEL 0 \u00B7 NEW BUILDING"));
        return FrontRoomsCaughtCause.AlignedLines(lines.ToArray(), FrontRoomsCaughtCause.MonospacedLogFace);
    }

    static string Longer(string a, string b) => b != null && b.Length > a.Length ? b : a;

    // The cards of the page that stands, top first.
    static List<RectTransform> Cards()
    {
        var cards = new List<RectTransform>();
        foreach (RectTransform t in Find("page")) cards.Add(t);
        return cards;
    }

    static float Alpha(RectTransform card) => card.GetComponent<CanvasGroup>().alpha;

    static RectTransform Find(string name)
    {
        foreach (var t in holder.GetComponentsInChildren<RectTransform>(true)) if (t.name == name) return t;
        return null;
    }

    static Piece Named(List<Piece> all, string name) => all.Find(p => p.Name == name);

    static bool Off(float at, float due, float step) => Mathf.Abs(at - due) > 1.5f * step;

    static string N(float v) => v.ToString("0.0##", CultureInfo.InvariantCulture);

    // One check: what it finds wrong stops the run, by name; null is right.
    static void Check(string name, Func<string> wrong)
    {
        checks++;
        string found;
        try { found = wrong(); }
        catch (Exception e) { throw new Exception("[CaughtTvWordsTests] FAIL: " + name + " (" + e.GetType().Name + ": " + e.Message + ")\n" + e.StackTrace); }
        if (found != null) throw new Exception("[CaughtTvWordsTests] FAIL: " + name + ": " + found);
        Debug.Log("[CaughtTvWordsTests] ok: " + name);
    }
}
