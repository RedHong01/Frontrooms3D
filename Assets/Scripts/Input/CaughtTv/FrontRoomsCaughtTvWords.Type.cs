using System.Collections.Generic;
using UnityEngine;
using UnityEngine.UI;
using Object = UnityEngine.Object;

// How the caught TV's rows are set: from the page's top left corner, in units, y down; on their baselines and on whole pixels; a line too
// long for its column broken where its language breaks.
internal sealed partial class FrontRoomsCaughtTvWords
{
    const float PaperGrey = .94f;

    readonly TextGenerator probe = new TextGenerator();

    // The next card of the staircase, top first.
    RectTransform NewCard(string name)
    {
        var rt = Node(name, page);
        var group = rt.gameObject.AddComponent<CanvasGroup>();
        group.blocksRaycasts = group.interactable = false;
        cards.Add(new Card { Rect = rt, Group = group });
        return rt;
    }

    static RectTransform Node(string name, Transform parent)
    {
        var rt = (RectTransform)new GameObject(name, typeof(RectTransform)) { layer = parent.gameObject.layer }.transform;
        rt.SetParent(parent, false);
        rt.anchorMin = rt.anchorMax = rt.pivot = new Vector2(0f, 1f);
        rt.anchoredPosition = rt.sizeDelta = Vector2.zero;
        return rt;
    }

    static Image Block(Transform parent, string name, float strength)
    {
        var i = Node(name, parent).gameObject.AddComponent<Image>();
        i.color = Paper(strength);
        i.raycastTarget = false;
        return i;
    }

    // A row of type in its English face and size; FrontRoomsLanguage.Style gives it the language's.
    static Text Write(RectTransform card, string name, Font face, int size, float strength, string words)
    {
        var t = Node(name, card).gameObject.AddComponent<Text>();
        t.rectTransform.sizeDelta = new Vector2(SheetW, size * 2f);
        t.font = face;
        t.fontSize = size;
        t.alignment = TextAnchor.UpperLeft;
        t.horizontalOverflow = HorizontalWrapMode.Overflow;
        t.verticalOverflow = VerticalWrapMode.Overflow;
        t.supportRichText = false;
        t.raycastTarget = false;
        t.color = Paper(strength);
        FrontRoomsLanguage.Style(t);
        t.text = words;
        return t;
    }

    // Words in a column, broken into the rows it holds, the first on this baseline. Returns the last one's.
    float Paragraph(RectTransform card, string name, Font face, int size, float strength, string words, float x, float width, float baseline, float pitch)
    {
        var t = Write(card, name, face, size, strength, words);
        var rows = Rows(t, words, width);
        for (var i = 0; i < rows.Count; i++)
        {
            if (i > 0) t = Write(card, name + " row " + (i + 1), face, size, strength, rows[i]);
            else t.text = rows[0];
            Put(t, x, baseline + i * pitch, false);
        }
        return baseline + Mathf.Max(0, rows.Count - 1) * pitch;
    }

    // A row on its baseline, from x on or round x. By the baseline, never the box or the ink: a language's face has another ascent than the
    // English one, and a word's ink ends where its letters do.
    void Put(Text t, float x, float baseline, bool centred)
    {
        Stand(t, out var depth, out _);
        t.rectTransform.anchoredPosition = new Vector2(Snap(centred ? x - t.preferredWidth * .5f : x), depth - Snap(baseline));
    }

    float Snap(float units) => Mathf.Round(units * k) / k;

    // Where a Text's baseline lies under its box's top, and how high its capitals stand: the H as its own face draws it.
    void Stand(Text t, out float depth, out float caps)
    {
        var box = FirstLetter(t, "H");
        depth = -box.yMin / k;
        caps = box.height / k;
    }

    // The room a row's first letter leaves before its ink.
    float Bearing(Text t) => FirstLetter(t, t.text).xMin / k;

    // The ink box of a row's first letter, in pixels from the Text's top left corner, y up.
    Rect FirstLetter(Text t, string s)
    {
        probe.Populate(s, t.GetGenerationSettings(t.rectTransform.rect.size));
        var v = probe.verts;
        if (v.Count < 4) return new Rect(0f, -t.fontSize * k, 0f, .7f * t.fontSize * k);
        Vector2 low = v[0].position, high = low;
        for (var i = 1; i < 4; i++)
        {
            low = Vector2.Min(low, v[i].position);
            high = Vector2.Max(high, v[i].position);
        }
        return new Rect(low, high - low);
    }

    // The pen's x before each letter of a row and after its last, in units.
    float[] Pen(Text t, string s)
    {
        probe.Populate(s, t.GetGenerationSettings(t.rectTransform.rect.size));
        var letters = probe.characters;
        var x = new float[s.Length + 1];
        for (var i = 0; i < x.Length; i++) x[i] = i < letters.Count ? letters[i].cursorPos.x / k : i > 0 ? x[i - 1] : 0f;
        return x;
    }

    float Width(Text t, string s)
    {
        var pen = Pen(t, s);
        return pen[s.Length] - pen[0];
    }

    // The rows a column holds of one line: each ends after the last full stop that fits, else the last comma or middle dot, else at the last
    // space, or between two letters of Chinese or Japanese. A word longer than the column is cut where the column ends.
    List<string> Rows(Text t, string s, float width)
    {
        var pen = Pen(t, s);
        var rows = new List<string>();
        for (var from = 0; from < s.Length;)
        {
            var cut = s.Length;
            if (pen[cut] - pen[from] > width)
            {
                cut = from + 1;
                var best = 0;
                for (var i = from + 1; i < s.Length && pen[i] - pen[from] <= width; i++)
                {
                    var rank = EndsRow(s, i);
                    if (rank < best) continue;
                    best = rank;
                    cut = i;
                }
            }
            rows.Add(s.Substring(from, cut - from));
            for (from = cut; from < s.Length && s[from] == ' ';) from++;
        }
        return rows;
    }

    // What never starts a row: the closing marks, the middle dot (it rides with the word before it), the small kana.
    const string NoStart = "。，、！？：；）」』】…ー.,!?:;)·ぁぃぅぇぉっゃゅょァィゥェォッャュョ";

    // How good a row's end before letter i is: 3 after a full stop, 2 after a comma or a middle dot, 1 elsewhere, 0 not at all.
    static int EndsRow(string s, int i)
    {
        char a = s[i - 1], b = s[i];
        if (b != ' ' && !(Wide(a) && Wide(b))) return 0;
        var next = b == ' ' && i + 1 < s.Length ? s[i + 1] : b;
        if (NoStart.IndexOf(next) >= 0) return 0;
        return ".。".IndexOf(a) >= 0 ? 3 : ",，、·".IndexOf(a) >= 0 ? 2 : 1;
    }

    // Chinese and Japanese letters and marks; Korean breaks at its spaces.
    static bool Wide(char c) => c >= '\u2E80' && (c < '\uAC00' || c > '\uD7A3');

    static Color Paper(float alpha) => new Color(PaperGrey, PaperGrey, PaperGrey, alpha);

    // Off at once: a destroyed object still draws until the frame ends.
    static void Drop(GameObject go)
    {
        go.SetActive(false);
        Destroy(go);
    }

    static void Destroy(Object o)
    {
        if (Application.isPlaying) Object.Destroy(o);
        else Object.DestroyImmediate(o);
    }
}
