using System;
using System.Collections.Generic;
using System.Text;

/// <summary>
/// The phone screen's type (交互设计, 12-04): the reference renderer's text (W/info_type/phone/lcd_render.py, frozen at
/// 408ce7a7: Canvas.tw, Canvas.text, Canvas.wrap, wrap, split_long, hyphen_within, wrap_label, wrap_cjk, wrap_label_cjk,
/// cjk_width, LATIN_RUN, is_caps, balance_cjk, draw_cjk_runs) ported line for line, so the same words give the same lines
/// and the same dots (PHONE_SCREEN_SPEC.md sections 3.3 and 10.2). Glyphs come from the baked atlases
/// (FrontRoomsPhoneAssets), never from a font.
/// Latin and Cyrillic: the VISITOR face, a 6-dot advance (a run of n characters is 6n - 1 dots wide), drawn at once.
/// CJK (zh-Hans, zh-Hant, ja, ko): the language's 16-dot face on half-dots, a half glyph 4 dots, a wide one 8; the runs
/// are drawn last, in <see cref="Finish"/>, over everything, as the reference draws them at render time. Every size
/// follows the type scale T (1, or 2 past the fit: double type, spec section 3.4; D21, option C). A token longer than its
/// line first takes the phone-only soft hyphens of PhoneHyphens.txt (MarkWords; spec 3.4 "Long words", lcd_render 536f02f1).
/// A CJK character no line may start with carries the token before it down rather than hang past the column (WrapCjkLines;
/// spec 5.3, lcd_render e972b2af).
/// Where the reference leans on Python's string rules (str.split, strip, isspace, islower, re's \s), <see cref="PyStr"/>
/// keeps them as Python has them, so a line breaks where the reference breaks it. Code points outside ASCII are written as
/// numbers, so no invisible or look-alike character sits in the code.
/// </summary>
internal sealed partial class FrontRoomsPhoneCanvas
{
    /// <summary>Words longer than their line that <see cref="Wrap"/> split (the reference's broken list).</summary>
    public readonly List<string> Broken = new List<string>();

    const int TypeAdvance = FrontRoomsPhoneAssets.VisitorAdvance;
    // lcd_render SHY (U+00AD): where 叙事设计 lets a long word break; drawn as '-' at a break, nothing and no room elsewhere.
    const char SoftHyphen = (char)0x00AD;
    // U+00B7, the separator of titles and places (R.M., Facilities · Remodeling): it never starts a line (spec 3.3, D17-D18).
    const char MiddleDot = (char)0x00B7;
    static readonly string MiddleJoin = " " + MiddleDot + " ";
    static readonly string[] MiddleJoinSplit = { MiddleJoin };
    static readonly string MiddleDotTail = " " + MiddleDot;
    // U+FFFD, the stand-in for a character past the BMP (OneUnitPerCharacter): in no face, in no rule's set.
    const char NotInAnyFace = (char)0xFFFD;
    // lcd_render NO_START: no CJK line starts with closing punctuation, a small kana, the long-vowel mark or ・ (spec 3.3,
    // D22-D23): ，。、：；！？）」』》〉 , . : ; ! ? ) ー ・ ぁぃぅぇぉっゃゅょゎ ァィゥェォッャュョヮヵヶ ％
    static readonly string NoStart = CodePoints(0xFF0C, 0x3002, 0x3001, 0xFF1A, 0xFF1B, 0xFF01, 0xFF1F, 0xFF09, 0x300D,
        0x300F, 0x300B, 0x3009, ',', '.', ':', ';', '!', '?', ')', 0x30FC, 0x30FB,
        0x3041, 0x3043, 0x3045, 0x3047, 0x3049, 0x3063, 0x3083, 0x3085, 0x3087, 0x308E,
        0x30A1, 0x30A3, 0x30A5, 0x30A7, 0x30A9, 0x30C3, 0x30E3, 0x30E5, 0x30E7, 0x30EE, 0x30F5, 0x30F6, 0xFF05);
    // balance_cjk: a break after one of these wins over a more even one (toks[i - 1] in '，、。；：,;:').
    static readonly string BalanceBreakAfter = CodePoints(0xFF0C, 0x3001, 0x3002, 0xFF1B, 0xFF1A, ',', ';', ':');
    // draw_cjk_runs: the strike ends at the last ink of a character not in '。，、．.,', so it never runs through a final 。
    static readonly string StrikeSkips = CodePoints(0x3002, 0xFF0C, 0x3001, 0xFF0E, '.', ',');

    static string CodePoints(params int[] cps)
    {
        var a = new char[cps.Length];
        for (var i = 0; i < cps.Length; i++) a[i] = (char)cps[i];
        return new string(a);
    }

    partial void ResetText()
    {
        Broken.Clear();
    }

    // The reference's draw_cjk_runs: every CJK run, in drawing order, into the half-dot mask, after the screen. A glyph's
    // row 0 sits at 2 x (y - Toff) + 6T half-dots (twice the line top + 6T: spec 3.3, D30, D40), each face pixel T x T
    // half-dots; a strike is the glyph's half-dot rows 7T to 9T, from the run's start to its last ink. Like the reference
    // it ignores the clip and keeps to the frame. A Latin screen has nothing to finish: its text is drawn by Text.
    partial void FinishText()
    {
        if (!Cjk || Runs.Count == 0) return;
        var face = CjkFaceReady();
        var t = T;
        for (var i = 0; i < Runs.Count; i++)
        {
            var run = Runs[i];
            var s = run.S ?? "";
            var v = (byte)run.V;
            var xh = 2 * run.X;                       // int(round(2 * x)): x is whole dots
            var top = 2 * (run.Y - Toff) + 6 * t;
            var cx = xh;
            var last = xh;
            for (var k = 0; k < s.Length; k++)
            {
                var ch = s[k];
                if (ch == SoftHyphen) continue;       // nothing drawn, no room (as on a Latin screen)
                if (!face)
                {
                    cx += CjkAdvance(ch, false) * t;
                    continue;
                }
                bool wide;
                var slot = FrontRoomsPhoneAssets.CjkSlot(ch, out wide);
                var gw = wide ? 2 * FrontRoomsPhoneAssets.SlotW : FrontRoomsPhoneAssets.SlotW;
                if (slot >= 0)
                {
                    var right = -1;
                    for (var r = 0; r < FrontRoomsPhoneAssets.SlotH; r++)
                    {
                        var bits = FrontRoomsPhoneAssets.CjkRow(slot, r);
                        if (wide) bits |= FrontRoomsPhoneAssets.CjkRow(slot + 1, r) << FrontRoomsPhoneAssets.SlotW;
                        if (bits == 0) continue;
                        for (var c = 0; c < gw; c++)
                        {
                            if (((bits >> c) & 1) == 0) continue;
                            PlotHalfDots(cx + c * t, top + r * t, t, v);
                            if (c > right) right = c;
                        }
                    }
                    // last = max(last, cx + xs.max() + 1), on the T-scaled glyph
                    if (right >= 0 && StrikeSkips.IndexOf(ch) < 0) last = Math.Max(last, cx + (right + 1) * t);
                }
                cx += gw * t;
            }
            if (!run.Struck) continue;
            for (var y = top + 7 * t; y < top + 9 * t; y++)
                for (var x = xh; x < last; x++)
                    PlotHalfDots(x, y, 1, v);
        }
    }

    /// <summary>The reference's tw(): a run's width in dots at this type scale (Latin 6n - 1, a soft hyphen not counted;
    /// CJK the face's advances, 4 or 8 dots a character).</summary>
    public int Tw(string s)
    {
        if (string.IsNullOrEmpty(s)) return 0;
        if (Cjk) return CjkHalfDots(s, CjkFaceReady()) * T / 2;   // cjk_width x t: half-dots / 2, always whole dots
        var n = 0;
        for (var i = 0; i < s.Length; i++)
        {
            if (s[i] == SoftHyphen) continue;
            if (char.IsHighSurrogate(s[i]) && i + 1 < s.Length && char.IsLowSurrogate(s[i + 1])) i++;   // one character
            n++;
        }
        return n > 0 ? (n * TypeAdvance - 1) * T : 0;
    }

    /// <summary>The reference's text(): y is the glyph cell's row 0 (line top + Toff). Records the run; Latin draws now,
    /// CJK in Finish. Returns the run's width (Tw).</summary>
    public int Text(int x, int y, string s, int v = 1, bool struck = false)
    {
        s = s ?? "";
        var caps = struck && IsCaps(s);
        s = OneUnitPerCharacter(s);
        Runs.Add(new Run { X = x, Y = y, S = s, V = v, Struck = struck });
        var w = Tw(s);
        if (Cjk) return w;
        var t = T;
        if (FrontRoomsPhoneAssets.VisitorReady())
        {
            var cx = x;
            for (var i = 0; i < s.Length; i++)
            {
                var ch = s[i];
                if (ch == SoftHyphen) continue;
                // the glyph, U+00A0 as the space, or the face's '?' (F.glyph(ch) or F.glyph('?')); rows 0-10, columns 0-5:
                // the atlas inks column 5 only in the em dash, as the reference fills it from column 4
                var slot = FrontRoomsPhoneAssets.VisitorSlot(ch);
                for (var r = 0; slot >= 0 && r < FrontRoomsPhoneAssets.VisitorRows; r++)
                {
                    var bits = FrontRoomsPhoneAssets.VisitorRow(slot, r);
                    for (var c = 0; bits != 0 && c < FrontRoomsPhoneAssets.VisitorCols; c++)
                    {
                        if (((bits >> c) & 1) == 0) continue;
                        if (t == 1) Dot(cx + c, y + r, v);
                        else Rect(cx + c * t, y + r * t, t, t, v);
                    }
                }
                cx += TypeAdvance * t;
            }
        }
        if (struck)   // 1 dot (T) through the x-height: cell row 5 for capitals, 6 for mixed case (spec 3.3, D25)
        {
            var row = caps ? 5 : 6;
            if (t == 1) HLine(x, y + row, w, v);
            else Rect(x, y + row * t, w, t, v);
        }
        return w;
    }

    /// <summary>The reference's wrap(): lines for a width in dots (body text, or a label: titles and places).</summary>
    public List<string> Wrap(string s, int width, bool label = false)
    {
        s = OneUnitPerCharacter(s ?? "");
        if (Cjk)
        {
            var face = CjkFaceReady();
            var lines = label ? WrapCjkLabel(s, width, face) : WrapCjkLines(s, width, face);
            if (Lang == "ko")   // Korean breaks between words: a word wider than the line is split
            {
                var words = PyStr.Split(s);
                for (var i = 0; i < words.Count; i++)
                    if (T * CjkHalfDots(words[i], face) > 2 * width) Broken.Add(words[i]);
            }
            else   // a Latin run wider than the line is split (N40): LATIN_RUN.findall(s), each run whole
            {
                var i = 0;
                while (i < s.Length)
                {
                    var j = i;
                    var hd = 0;
                    while (j < s.Length && IsLatinRun(s[j])) hd += CjkAdvance(s[j++], face);
                    if (j == i) i++;
                    else
                    {
                        if (T * hd > 2 * width) Broken.Add(s.Substring(i, j - i));
                        i = j;
                    }
                }
            }
            return lines;
        }
        var cols = FloorDiv(width + T, TypeAdvance * T);   // D10, D40: floor((w + t) / 6t)
        s = MarkWords(s, cols);                            // the phone-only soft hyphens (spec 3.4, 97 section 3.5)
        var parts = s.Split(' ');
        for (var i = 0; i < parts.Length; i++)
            if (Visible(parts[i]) > cols) Broken.Add(parts[i]);
        return label ? WrapLatinLabel(s, cols) : WrapLatinLines(s, cols);
    }

    // ------------------------------------------------------------------ the phone-only soft hyphens (spec 3.4; 97 section 3.5)
    // language -> word in lower case (U+2019 read as ') -> the marks, each the count of the word's characters before it;
    // null until the first wrap reads Resources/Phone/PhoneHyphens.txt (FrontRoomsPhoneAssets.HyphensText), or until
    // FrontRoomsPhoneView.WarmStatics reads it during the title (EnsureHyphens; 关卡设计's ask, 2026-12-05 13:0x).
    static Dictionary<string, Dictionary<string, int[]>> hyphens;
    const char RightQuote = (char)0x2019;

    /// <summary>The reference's hyphens(): PhoneHyphens.txt's text, one language a line and its words, U+00B7 for U+00AD; a
    /// line starting with # is skipped (null or empty: no list, so no word is marked).</summary>
    public static void LoadHyphens(string text)
    {
        var all = new Dictionary<string, Dictionary<string, int[]>>();
        foreach (var ln in (text ?? string.Empty).Split('\n'))
        {
            var p = PyStr.Split(ln);
            if (p.Count == 0 || ln.StartsWith("#", StringComparison.Ordinal)) continue;
            Dictionary<string, int[]> d;
            if (!all.TryGetValue(p[0], out d)) all[p[0]] = d = new Dictionary<string, int[]>();
            for (var k = 1; k < p.Count; k++)
            {
                var marks = new List<int>();
                var plain = new StringBuilder(p[k].Length);
                foreach (var ch in p[k])
                {
                    if (ch == MiddleDot) marks.Add(plain.Length);
                    else plain.Append(ch);
                }
                d[plain.ToString().Replace(RightQuote, '\'').ToLowerInvariant()] = marks.ToArray();
            }
        }
        hyphens = all;
    }

    /// <summary>No list read: the next wrap reads the file again (FrontRoomsPhoneAssets.ResetStatics, for a run entered
    /// without a domain reload).</summary>
    internal static void ForgetHyphens()
    {
        hyphens = null;
    }

    /// <summary>The list is read (WarmStatics asks for the file only while it is not).</summary>
    internal static bool HyphensRead => hyphens != null;

    /// <summary>Reads the list once: at the first wrap, or ahead of it in FrontRoomsPhoneView.WarmStatics' step. A missing file
    /// reads as no list (one warning), and is not looked for again.</summary>
    internal static void EnsureHyphens()
    {
        if (hyphens == null) LoadHyphens(FrontRoomsPhoneAssets.HyphensText());
    }

    /// <summary>The reference's mark over a line's text (Canvas.wrap): each token (split at spaces) longer than its line gets
    /// mark_word. The list is read once, at the first call.</summary>
    string MarkWords(string s, int cols)
    {
        EnsureHyphens();
        Dictionary<string, int[]> list;
        if (Lang == null || !hyphens.TryGetValue(Lang, out list) || list.Count == 0) return s;
        // No token longer than its line (Visible, spaces apart): nothing to mark, and no split on the common path.
        var run = 0;
        var longToken = false;
        for (var k = 0; k < s.Length; k++)
        {
            var ch = s[k];
            if (ch == ' ') { run = 0; continue; }
            if (ch == SoftHyphen) continue;
            if (++run > cols) { longToken = true; break; }
        }
        if (!longToken) return s;
        var parts = s.Split(' ');
        var changed = false;
        for (var i = 0; i < parts.Length; i++)
        {
            if (Visible(parts[i]) <= cols) continue;
            var m = MarkWord(parts[i], list);
            if (m == null) continue;
            parts[i] = m;
            changed = true;
        }
        return changed ? string.Join(" ", parts) : s;
    }

    // re's [^\W\d_]: a letter, or a number that is not a decimal digit
    static bool RunChar(char c) => char.IsLetter(c) || (char.IsNumber(c) && !char.IsDigit(c));

    /// <summary>mark_word(): each run of letters (an inner ' or U+2019 between letters is part of it) found in the list in any
    /// case, as a whole word, takes U+00AD at its marks; null when nothing changed.</summary>
    static string MarkWord(string tok, Dictionary<string, int[]> list)
    {
        StringBuilder sb = null;
        var done = 0;
        var i = 0;
        while (i < tok.Length)
        {
            if (!RunChar(tok[i]))
            {
                i++;
                continue;
            }
            var j = i;
            while (true)
            {
                while (j < tok.Length && RunChar(tok[j])) j++;
                if (j + 1 < tok.Length && (tok[j] == '\'' || tok[j] == RightQuote) && RunChar(tok[j + 1]))
                {
                    j++;
                    continue;
                }
                break;
            }
            int[] marks;
            var run = tok.Substring(i, j - i);
            if (list.TryGetValue(run.Replace(RightQuote, '\'').ToLowerInvariant(), out marks) && marks.Length > 0)
            {
                if (sb == null) sb = new StringBuilder(tok.Length + 4);
                sb.Append(tok, done, i - done);
                var k = 0;
                for (var q = 0; q < run.Length; q++)
                {
                    while (k < marks.Length && marks[k] == q)
                    {
                        sb.Append(SoftHyphen);
                        k++;
                    }
                    sb.Append(run[q]);
                }
                done = j;
            }
            i = j;
        }
        if (sb == null) return null;
        sb.Append(tok, done, tok.Length - done);
        return sb.ToString();
    }

    /// <summary>The reference's balance_cjk(): two balanced lines for a centred CJK label, or null.</summary>
    public List<string> BalanceCjk(string word, int width)
    {
        word = OneUnitPerCharacter(word ?? "");
        var best = new BalanceBest();
        if (Lang == "ko")
        {
            // Korean breaks between words, as Latin does
            var ws = PyStr.Split(word);
            for (var i = 1; i < ws.Count; i++)
                BalanceConsider(JoinWords(ws, 0, i), JoinWords(ws, i, ws.Count - i), false, width, ref best);
        }
        else
        {
            // Chinese and Japanese break between characters, never before a NO_START one, Latin runs whole; a break after
            // punctuation, or in Japanese where kana meets kanji or katakana (立ち止まると / 読めます), wins
            var toks = CjkTokens(word);
            var at = new int[toks.Count + 1];
            for (var i = 0; i < toks.Count; i++) at[i + 1] = at[i] + toks[i].Length;   // the tokens spell the word
            for (var i = 1; i < toks.Count; i++)
            {
                if (IsNoStart(toks[i])) continue;
                var preferred = BalanceBreakAfter.IndexOf(toks[i - 1], StringComparison.Ordinal) >= 0   // Python's `in` on a str
                    || (Lang == "ja" && IsHiragana(toks[i - 1][0]) && IsKanjiKana(toks[i][0]));
                BalanceConsider(PyStr.RStrip(word.Substring(0, at[i])), PyStr.LStrip(word.Substring(at[i])), preferred, width,
                    ref best);
            }
        }
        return best.A != null ? new List<string> { best.A, best.B } : null;
    }

    /// <summary>No lower-case letter in it (the strike's row: 5 for capitals, 6 for mixed case).</summary>
    public static bool IsCaps(string s)
    {
        if (string.IsNullOrEmpty(s)) return true;   // not any([]) is True
        for (var i = 0; i < s.Length; i++)
        {
            if (char.IsHighSurrogate(s[i]) && i + 1 < s.Length && char.IsLowSurrogate(s[i + 1]))
            {
                if (char.IsLower(s, i)) return false;
                i++;
                continue;
            }
            if (PyStr.IsLower(s[i])) return false;
        }
        return true;
    }

    // ------------------------------------------------------------------ CJK widths and dots
    // The canvas's language face, loaded on first use (FrontRoomsPhoneAssets keeps one CJK face: the current one).
    bool CjkFaceReady()
    {
        if (FrontRoomsPhoneAssets.LoadedLanguage != Lang) FrontRoomsPhoneAssets.EnsureLanguage(Lang);
        return FrontRoomsPhoneAssets.CjkReady(Lang);
    }

    // cjk_glyph's advance in half-dots: 8 a half glyph, 16 a wide one, from the face's lists (a character the face lacks
    // takes its '?', a half one); a soft hyphen none. Without a face (missing files, warned once) ASCII is half and the
    // rest wide, so the layout still holds together while nothing draws.
    static int CjkAdvance(char c, bool face)
    {
        if (c == SoftHyphen) return 0;
        if (!face) return c < 0x80 ? FrontRoomsPhoneAssets.SlotW : 2 * FrontRoomsPhoneAssets.SlotW;
        bool wide;
        FrontRoomsPhoneAssets.CjkSlot(c, out wide);
        return wide ? 2 * FrontRoomsPhoneAssets.SlotW : FrontRoomsPhoneAssets.SlotW;
    }

    // cjk_width(s) x 2: whole half-dots (the reference's dot widths are these / 2.0). A surrogate pair is one character,
    // counted as OneUnitPerCharacter's stand-in.
    static int CjkHalfDots(string s, bool face)
    {
        var n = 0;
        for (var i = 0; i < s.Length; i++)
        {
            var c = s[i];
            if (char.IsHighSurrogate(c) && i + 1 < s.Length && char.IsLowSurrogate(s[i + 1]))
            {
                i++;
                c = NotInAnyFace;
            }
            else if (char.IsSurrogate(c)) c = NotInAnyFace;
            n += CjkAdvance(c, face);
        }
        return n;
    }

    // n x n half-dots at (hx, hy) inside the half-dot frame (2W x 2H), the clip ignored as draw_cjk_runs ignores it. On a
    // density-1 canvas each half-dot lands on its dot (exact for T 2, whose face pixels are whole dots: D60).
    void PlotHalfDots(int hx, int hy, int n, byte v)
    {
        for (var yy = hy; yy < hy + n; yy++)
        {
            if (yy < 0 || yy >= 2 * H) continue;
            for (var xx = hx; xx < hx + n; xx++)
            {
                if (xx < 0 || xx >= 2 * W) continue;
                if (Density == 2) A[yy * Mw + xx] = v;
                else A[(yy >> 1) * W + (xx >> 1)] = v;
            }
        }
    }

    // ------------------------------------------------------------------ Latin wrapping (lcd_render wrap, split_long, wrap_label)
    // Greedy by words; the separator · stays at the end of its line (never starts one) or goes where keeping it would
    // overflow; a word longer than the line breaks with a hyphen (spec 3.3, D17, D48).
    static List<string> WrapLatinLines(string s, int cols)
    {
        var lines = new List<string>();
        var words = new List<string>();
        var split = s.Split(' ');   // str.split(' '): the empty words of double spaces are kept, as Python keeps them
        for (var i = 0; i < split.Length; i++)
        {
            if (split[i].Length == 1 && split[i][0] == MiddleDot && words.Count > 0) words[words.Count - 1] += MiddleDotTail;
            else words.Add(split[i]);
        }
        var line = "";
        for (var i = 0; i < words.Count; i++)
        {
            var word = words[i];
            // word.Length > 0 only matters below 2 columns, where the reference never ends (split_long makes no progress)
            while (word.Length > 0 && Visible(word) > cols)
            {
                if (line.Length > 0)
                {
                    lines.Add(line);
                    line = "";
                }
                string head;
                SplitLongWord(word, cols, out head, out word);
                lines.Add(head);
            }
            word = StripShy(word);
            if (line.Length == 0) line = word;
            else if (line.Length + 1 + word.Length <= cols) line += " " + word;
            else if (word.EndsWith(MiddleDotTail, StringComparison.Ordinal) && line.Length + 1 + word.Length - 2 <= cols)
            {
                lines.Add(line + " " + word.Substring(0, word.Length - 2));
                line = "";
            }
            else
            {
                lines.Add(line);
                line = word;
            }
        }
        if (line.Length > 0) lines.Add(line);
        return lines;
    }

    // split_long: a word longer than its line breaks after a hyphen it has, or at a soft hyphen (drawn as -), as far along
    // as fits; with neither, before the line's last column, adding the hyphen.
    static void SplitLongWord(string word, int cols, out string head, out string rest)
    {
        var best = -1;
        var add = false;
        var vis = 0;
        for (var i = 0; i < word.Length; i++)
        {
            var ch = word[i];
            if (ch == SoftHyphen)
            {
                if (vis + 1 <= cols)
                {
                    best = i;
                    add = true;
                }
                continue;
            }
            vis++;
            if (ch == '-' && vis <= cols && i < word.Length - 1)
            {
                best = i + 1;
                add = false;
            }
        }
        if (best >= 0)
        {
            head = StripShy(word.Substring(0, best)) + (add ? "-" : "");
            rest = word.Substring(best + (add ? 1 : 0));
            return;
        }
        var plain = StripShy(word);
        var cut = Math.Min(plain.Length, Math.Max(1, cols - 1));   // plain[:cols - 1]; at least one character (see above)
        head = plain.Substring(0, cut) + "-";
        rest = plain.Substring(cut);
    }

    // wrap_label: titles and places (R.M., Facilities · Remodeling; LEVEL 0 · COPY ROOM) break between their · parts
    // first and drop the · at a break; a part longer than the line wraps by words.
    static List<string> WrapLatinLabel(string s, int cols)
    {
        var lines = new List<string>();
        var line = "";
        var parts = s.Split(MiddleJoinSplit, StringSplitOptions.None);
        for (var i = 0; i < parts.Length; i++)
        {
            var part = parts[i];
            if (line.Length == 0) line = part;
            else if (Visible(line) + 3 + Visible(part) <= cols) line += MiddleJoin + part;
            else
            {
                lines.Add(StripShy(line));
                line = part;
            }
            if (Visible(line) > cols)
            {
                var ws = WrapLatinLines(line, cols);
                for (var k = 0; k < ws.Count - 1; k++) lines.Add(ws[k]);
                line = ws.Count > 0 ? ws[ws.Count - 1] : "";   // ws[-1]: the reference fails on an empty one
            }
        }
        line = StripShy(line);
        if (line.Length > 0) lines.Add(line);
        return lines;
    }

    // hyphen_within: whether SplitLongWord(word, cols) breaks at a hyphen or soft hyphen of the word's own rather than
    // forcing one (N40: WrapCjkLines starts a fresh line for a long Latin run when only the fresh line has such a break)
    static bool HyphenWithin(string word, int cols)
    {
        var vis = 0;
        for (var i = 0; i < word.Length; i++)
        {
            var ch = word[i];
            if (ch == SoftHyphen)
            {
                if (vis + 1 <= cols) return true;
                continue;
            }
            vis++;
            if (ch == '-' && vis <= cols && i < word.Length - 1) return true;
        }
        return false;
    }

    // len(word) - word.count(SHY)
    static int Visible(string word)
    {
        var n = word.Length;
        for (var i = 0; i < word.Length; i++)
            if (word[i] == SoftHyphen) n--;
        return n;
    }

    // word.replace(SHY, '')
    static string StripShy(string word)
    {
        if (word.IndexOf(SoftHyphen) < 0) return word;
        var sb = new StringBuilder(word.Length);
        for (var i = 0; i < word.Length; i++)
            if (word[i] != SoftHyphen) sb.Append(word[i]);
        return sb.ToString();
    }

    // ------------------------------------------------------------------ CJK wrapping (lcd_render wrap_cjk, wrap_label_cjk)
    // Widths compare as the reference compares them, w + tw > width / t in dots, here t x half-dots > 2 x width so every
    // number stays whole. Greedy: Latin runs stay whole; Chinese and Japanese break between any two characters, Korean
    // between words (어절), a word longer than the line breaking anywhere; no line starts with a NO_START character (spec
    // 3.3, 5.3, D22-D24). Where one would, the token before it goes down with it, with any NO_START tokens between them
    // (追い出し, 12-04, lcd_render e972b2af): nothing hangs past the column, where 。 ） ー or っ met the scroll bar. It still
    // hangs, as before, where the run would take every token of the line with it (one token, or nothing but NO_START,
    // before it), where the token before it is white space, or where the run is wider than a line. N40 (12-04): a Latin
    // run wider than a whole line breaks as a Latin word does (SplitLongWord, in columns of the face's M): it fills the
    // line it starts on when it can break there at a hyphen of its own, or when even a fresh line would force the break;
    // else, or with under 3 columns left, it starts the next line. So no word a new line keeps whole is forced apart, and
    // nothing runs off the glass.
    List<string> WrapCjkLines(string s, int width, bool face)
    {
        var toks = Lang == "ko" ? KoreanTokens(s, width, face) : CjkTokens(s);
        var lines = new List<string>();
        var line = new StringBuilder();
        var w = 0;
        // the reference's held: how many tokens the line holds, always the last ones read (toks[i - held] to toks[i - 1]),
        // since a token is skipped only on an empty line
        var held = 0;
        var unit = CjkHalfDots("M", face);   // a Latin column in this face, in half-dots
        for (var i = 0; i < toks.Count; i++)
        {
            var tok = toks[i];
            var tw = CjkHalfDots(tok, face);
            if (line.Length == 0 && PyStr.IsSpace(tok)) continue;
            if (T * tw > 2 * width && IsLatinRunToken(tok))
            {
                // int(width / t // unit) and int((width / t - w) // unit): whole columns, floored as Python floors them
                // (below zero too, where a NO_START character still hangs past the line's end)
                int full = FloorDiv(2 * width, T * unit), room = FloorDiv(2 * width - T * w, T * unit);
                if (line.Length > 0 && (room < 3 || !HyphenWithin(tok, room) && HyphenWithin(tok, full)))
                {
                    lines.Add(PyStr.RStrip(line.ToString()));
                    line.Length = 0;
                    w = 0;
                    held = 0;
                    room = full;
                }
                string head, tail;
                SplitLongWord(tok, room, out head, out tail);
                line.Append(head);
                lines.Add(PyStr.RStrip(line.ToString()));
                line.Length = 0;
                w = 0;
                held = 0;
                toks[i] = tail;   // toks.insert(0, rest): the rest is the next token
                i--;
                continue;
            }
            if (line.Length > 0 && T * (w + tw) > 2 * width)
            {
                if (IsNoStart(tok))
                {
                    // 追い出し: k steps back over the NO_START tokens that end the line; the run from the token before them
                    // (toks[first]) to this one goes down, if the line keeps a token, that one is not white space and the
                    // run fits a line. Else it hangs, as before.
                    var k = held;
                    while (k > 0 && IsNoStart(toks[i - held + k - 1])) k--;
                    var first = i - held + k - 1;
                    if (k > 1 && !PyStr.IsSpace(toks[first]))
                    {
                        int runW = tw, runLength = 0;
                        for (var j = first; j < i; j++)
                        {
                            runW += CjkHalfDots(toks[j], face);
                            runLength += toks[j].Length;
                        }
                        if (T * runW <= 2 * width)
                        {
                            var keep = line.Length - runLength;
                            lines.Add(PyStr.RStrip(line.ToString(0, keep)));
                            line.Remove(0, keep);
                            line.Append(tok);
                            w = runW;
                            held = i - first + 1;
                            continue;
                        }
                    }
                }
                else
                {
                    lines.Add(PyStr.RStrip(line.ToString()));
                    line.Length = 0;
                    w = 0;
                    held = 0;
                    if (PyStr.IsSpace(tok) || (tok.Length == 1 && tok[0] == MiddleDot)) continue;
                }
            }
            line.Append(tok);
            w += tw;
            held++;
        }
        var rest = line.ToString();
        if (PyStr.Strip(rest).Length > 0) lines.Add(PyStr.RStrip(rest));
        return lines;
    }

    // wrap_label for CJK: break between the · parts first, the · dropped at a break.
    List<string> WrapCjkLabel(string s, int width, bool face)
    {
        var lines = new List<string>();
        var line = "";
        var join = CjkHalfDots(MiddleJoin, face);
        var parts = s.Split(MiddleJoinSplit, StringSplitOptions.None);
        for (var i = 0; i < parts.Length; i++)
        {
            var part = parts[i];
            if (line.Length == 0) line = part;
            else if (T * (CjkHalfDots(line, face) + join + CjkHalfDots(part, face)) <= 2 * width) line += MiddleJoin + part;
            else
            {
                lines.Add(line);
                line = part;
            }
            if (T * CjkHalfDots(line, face) > 2 * width)
            {
                var ws = WrapCjkLines(line, width, face);
                for (var k = 0; k < ws.Count - 1; k++) lines.Add(ws[k]);
                line = ws.Count > 0 ? ws[ws.Count - 1] : "";
            }
        }
        if (line.Length > 0) lines.Add(line);
        return lines;
    }

    // wrap_cjk's Korean tokens: re.findall(r'\S+|\s+', s), a word wider than the line taken one character at a time,
    // unless it is all one Latin run (N40: that one breaks as a Latin word, in WrapCjkLines).
    List<string> KoreanTokens(string s, int width, bool face)
    {
        var toks = new List<string>();
        var i = 0;
        while (i < s.Length)
        {
            var white = PyStr.IsSpace(s[i]);
            var j = i + 1;
            while (j < s.Length && PyStr.IsSpace(s[j]) == white) j++;
            var run = s.Substring(i, j - i);
            if (white || T * CjkHalfDots(run, face) <= 2 * width || IsLatinRunToken(run)) toks.Add(run);
            else
                for (var k = i; k < j; k++) toks.Add(s[k].ToString());
            i = j;
        }
        return toks;
    }

    // re.findall(r'[A-Za-z0-9.,:\'"()\-/]+|\s+|.', s): a Latin run whole, a run of white space, or one character.
    static List<string> CjkTokens(string s)
    {
        var toks = new List<string>();
        var i = 0;
        while (i < s.Length)
        {
            var c = s[i];
            var j = i + 1;
            if (IsLatinRun(c))
                while (j < s.Length && IsLatinRun(s[j])) j++;
            else if (PyStr.IsSpace(c))
                while (j < s.Length && PyStr.IsSpace(s[j])) j++;
            toks.Add(s.Substring(i, j - i));
            i = j;
        }
        return toks;
    }

    static bool IsLatinRun(char c)
    {
        return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')
            || c == '.' || c == ',' || c == ':' || c == '\'' || c == '"' || c == '(' || c == ')' || c == '-' || c == '/';
    }

    // LATIN_RUN.fullmatch(tok): one or more characters, every one of the run's
    static bool IsLatinRunToken(string tok)
    {
        if (string.IsNullOrEmpty(tok)) return false;
        for (var i = 0; i < tok.Length; i++)
            if (!IsLatinRun(tok[i])) return false;
        return true;
    }

    // t in NO_START: only a one-character token can be one
    static bool IsNoStart(string tok)
    {
        return tok.Length == 1 && NoStart.IndexOf(tok[0]) >= 0;
    }

    // HIRA [ぁ-ゟ] (U+3041-U+309F) and KANJI_KANA [㐀-鿿゠-ヿ] (U+3400-U+9FFF, U+30A0-U+30FF), matched (re.match) on a
    // token's first character
    static bool IsHiragana(char c)
    {
        return c >= 0x3041 && c <= 0x309F;
    }

    static bool IsKanjiKana(char c)
    {
        return (c >= 0x3400 && c <= 0x9FFF) || (c >= 0x30A0 && c <= 0x30FF);
    }

    // ------------------------------------------------------------------ balance_cjk's choice
    // min(cand) over (0 if preferred else 1, max(tw(a), tw(b)), a, b): Python orders tuples field by field and strings by
    // code point, which CompareOrdinal matches on BMP text.
    struct BalanceBest
    {
        public string A, B;
        public int Pref, Width;
    }

    void BalanceConsider(string a, string b, bool preferred, int width, ref BalanceBest best)
    {
        if (a.Length == 0 || b.Length == 0) return;
        var ta = Tw(a);
        var tb = Tw(b);
        if (ta > width || tb > width) return;
        var p = preferred ? 0 : 1;
        var m = Math.Max(ta, tb);
        if (best.A != null)
        {
            if (p != best.Pref)
            {
                if (p > best.Pref) return;
            }
            else if (m != best.Width)
            {
                if (m > best.Width) return;
            }
            else
            {
                var c = string.CompareOrdinal(a, best.A);
                if (c > 0 || (c == 0 && string.CompareOrdinal(b, best.B) >= 0)) return;
            }
        }
        best.A = a;
        best.B = b;
        best.Pref = p;
        best.Width = m;
    }

    // ' '.join(ws[start:start + count])
    static string JoinWords(List<string> ws, int start, int count)
    {
        var sb = new StringBuilder();
        for (var i = start; i < start + count; i++)
        {
            if (i > start) sb.Append(' ');
            sb.Append(ws[i]);
        }
        return sb.ToString();
    }

    // Python counts characters, C# UTF-16 units: a character past the BMP (none in the tables or the faces) becomes one
    // U+FFFD, which no face has, so it draws the face's '?' (decision 14) while every count, cut and break test stays
    // Python's (a '?' itself would be a NO_START character and break differently). Allocates only when there is one.
    static string OneUnitPerCharacter(string s)
    {
        var i = 0;
        while (i < s.Length && !char.IsSurrogate(s[i])) i++;
        if (i == s.Length) return s;
        var sb = new StringBuilder(s.Length);
        for (var k = 0; k < s.Length; k++)
        {
            var c = s[k];
            if (!char.IsSurrogate(c))
            {
                sb.Append(c);
                continue;
            }
            if (char.IsHighSurrogate(c) && k + 1 < s.Length && char.IsLowSurrogate(s[k + 1])) k++;
            sb.Append(NotInAnyFace);
        }
        return sb.ToString();
    }

    /// <summary>Python's str rules where the reference relies on them (it runs on Python 3.9, Unicode 13): isspace and
    /// re's \s (both Unicode: U+00A0 and U+3000 are white space), split() with no separator, strip(), islower()
    /// (Unicode's Lowercase property, Ll and Other_Lowercase, so ª and º are lower case).</summary>
    internal static class PyStr
    {
        /// <summary>str.isspace() for one character: U+0009-000D, U+001C-0020, U+0085, U+00A0, U+1680, U+2000-200A,
        /// U+2028, U+2029, U+202F, U+205F, U+3000.</summary>
        public static bool IsSpace(char c)
        {
            if (c <= 0x20) return c == 0x20 || (c >= 0x09 && c <= 0x0D) || (c >= 0x1C && c <= 0x1F);
            if (c < 0x85) return false;
            return c == 0x85 || c == 0xA0 || c == 0x1680 || (c >= 0x2000 && c <= 0x200A) || c == 0x2028 || c == 0x2029
                || c == 0x202F || c == 0x205F || c == 0x3000;
        }

        /// <summary>str.isspace(): not empty, and every character white space.</summary>
        public static bool IsSpace(string s)
        {
            if (string.IsNullOrEmpty(s)) return false;
            for (var i = 0; i < s.Length; i++)
                if (!IsSpace(s[i])) return false;
            return true;
        }

        /// <summary>str.islower() for one character: Ll, and Other_Lowercase (ª º, modifier letters, small roman
        /// numerals, circled small letters ...).</summary>
        public static bool IsLower(char c)
        {
            if (c < 0x80) return c >= 'a' && c <= 'z';
            if (char.IsLower(c)) return true;
            return c == 0xAA || c == 0xBA || (c >= 0x02B0 && c <= 0x02B8) || (c >= 0x02C0 && c <= 0x02C1)
                || (c >= 0x02E0 && c <= 0x02E4) || c == 0x0345 || c == 0x037A || (c >= 0x1D2C && c <= 0x1D6A)
                || c == 0x1D78 || (c >= 0x1D9B && c <= 0x1DBF) || c == 0x2071 || c == 0x207F
                || (c >= 0x2090 && c <= 0x209C) || (c >= 0x2170 && c <= 0x217F) || (c >= 0x24D0 && c <= 0x24E9)
                || (c >= 0x2C7C && c <= 0x2C7D) || (c >= 0xA69C && c <= 0xA69D) || c == 0xA770
                || (c >= 0xA7F8 && c <= 0xA7F9) || (c >= 0xAB5C && c <= 0xAB5F);
        }

        /// <summary>str.split() with no separator: runs of white space split, none kept, no empty words.</summary>
        public static List<string> Split(string s)
        {
            var words = new List<string>();
            if (s == null) return words;
            var i = 0;
            while (i < s.Length)
            {
                while (i < s.Length && IsSpace(s[i])) i++;
                var j = i;
                while (j < s.Length && !IsSpace(s[j])) j++;
                if (j > i) words.Add(s.Substring(i, j - i));
                i = j;
            }
            return words;
        }

        public static string Strip(string s)
        {
            return LStrip(RStrip(s));
        }

        public static string RStrip(string s)
        {
            var j = s.Length;
            while (j > 0 && IsSpace(s[j - 1])) j--;
            return j == s.Length ? s : s.Substring(0, j);
        }

        public static string LStrip(string s)
        {
            var i = 0;
            while (i < s.Length && IsSpace(s[i])) i++;
            return i == 0 ? s : s.Substring(i);
        }
    }
}
