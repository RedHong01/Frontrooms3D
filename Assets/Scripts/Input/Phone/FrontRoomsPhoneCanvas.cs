using System;
using System.Collections.Generic;
using UnityEngine;

/// <summary>
/// The phone screen's dot grid (交互设计, 12-04): 144 x 192 dots, x left to right, y down from the glass's top
/// (平面视觉 · 信息设计's PHONE_SCREEN_SPEC.md section 3). It mirrors their reference renderer's Canvas
/// (W/info_type/phone/lcd_render.py, read at 7c477998) call for call, so every screen ports line for line and draws the
/// same dots. Values: 0 off, 1 ink, 2 ink that is a fill pattern (the walked rooms' one dot in nine); an inverse part is
/// an ink band with its words knocked out (0). The mask is the same in looks A and B: 游戏视觉's FrontRooms/PhoneDots
/// gives the colours.
/// On a CJK screen (zh-Hans, zh-Hant, ja, ko) the mask has twice the density, 288 x 384 half-dots: every call here takes
/// dots and fills 2 x 2 half-dots, so the layout is the same, and the 16-dot CJK faces draw on half-dots
/// (FrontRoomsPhoneCanvas.Type.cs). Text is also recorded as runs, as the reference does: the toast grows its band
/// round them, a cleared band drops them, and CJK runs are drawn last, in <see cref="Finish"/>.
/// Python's rules hold where the reference relies on them: <see cref="FloorDiv"/> and <see cref="Mod"/> for // and %
/// (which floor), <see cref="PyRound"/> for round() (half to even).
/// </summary>
internal sealed partial class FrontRoomsPhoneCanvas
{
    // ------------------------------------------------------------------ the grid (dots; spec sections 3 and 4)
    public const int W = 144, H = 192;
    /// <summary>Side margin.</summary>
    public const int Margin = 4;
    /// <summary>The annunciator strip's rows (0..11, outside the matrix; FrontRoomsPhoneStrip draws it).</summary>
    public const int StripRows = 12;
    public const int StripGap = 2;
    /// <summary>The matrix's first row: nothing in the mask above it.</summary>
    public const int MatrixTop = StripRows + StripGap;
    /// <summary>Single type's text line pitch, glyph top and soft-key band (rule, one clear row, 13-row keys).</summary>
    public const int LinePitch1 = 14, GlyphTop1 = 1, SoftKeys1 = 15;
    /// <summary>A glyph cell's drawn rows (accents to descenders), per type scale.</summary>
    public const int GlyphRows = 11;

    public struct Run
    {
        public int X, Y;
        public string S;
        public int V;
        public bool Struck;
    }

    /// <summary>1 (Latin: 144 x 192) or 2 (CJK: 288 x 384 half-dots).</summary>
    public int Density { get; private set; }
    /// <summary>The mask's size in its own texels.</summary>
    public int Mw => W * Density;
    public int Mh => H * Density;
    /// <summary>The mask, row-major, y down (row 0 is the glass's top), Mw x Mh bytes.</summary>
    public byte[] A { get; private set; }
    /// <summary>The language code (FrontRoomsLanguage.Current.Code): faces, widths and wrapping follow it.</summary>
    public string Lang { get; private set; }
    public bool Cjk { get; private set; }
    /// <summary>The type scale: 1 single type; 2 double type (spec section 3.4; D21, option C, past the fit): every dot of a
    /// letter or of an icon that stands with words is 2 x 2; hairlines, margins, the strip and the map's drawing stay.</summary>
    public int T { get; private set; }
    /// <summary>The line pitch, glyph top and soft-key band at this type scale (14t, t, 15 or 2 + 13t).</summary>
    public int Lp => LinePitch1 * T;
    public int Toff => GlyphTop1 * T;
    public int Sk => T == 1 ? SoftKeys1 : 2 + 13 * T;

    /// <summary>Text drawn since the last <see cref="Reset"/>, in drawing order (a cleared band drops what it touches).</summary>
    public readonly List<Run> Runs = new List<Run>();

    int cx0, cy0, cx1 = W, cy1 = H;
    byte[] upload;

    public FrontRoomsPhoneCanvas(int density = 1, string lang = "en", int t = 1)
    {
        Reset(density, lang, t);
    }

    /// <summary>A blank screen for this language and type scale: everything off, no clip, no runs.</summary>
    public void Reset(int density, string lang, int t)
    {
        Density = density == 2 ? 2 : 1;
        Lang = string.IsNullOrEmpty(lang) ? "en" : lang;
        Cjk = IsCjk(Lang);
        T = t == 2 ? 2 : 1;
        var n = Mw * Mh;
        if (A == null || A.Length != n) A = new byte[n];
        else Array.Clear(A, 0, n);
        Runs.Clear();
        ResetClip();
        ResetText();
    }

    public static bool IsCjk(string lang) => lang == "zh-Hans" || lang == "zh-Hant" || lang == "ja" || lang == "ko";

    /// <summary>The mask density a language draws at: 2 for CJK, else 1.</summary>
    public static int DensityFor(string lang) => IsCjk(lang) ? 2 : 1;

    // ------------------------------------------------------------------ Python's arithmetic
    /// <summary>Python's a // b (floors toward minus infinity).</summary>
    public static int FloorDiv(int a, int b)
    {
        var q = a / b;
        if ((a % b != 0) && ((a < 0) != (b < 0))) q--;
        return q;
    }

    /// <summary>Python's a % b (the sign of b).</summary>
    public static int Mod(int a, int b)
    {
        var r = a % b;
        return r != 0 && ((r < 0) != (b < 0)) ? r + b : r;
    }

    /// <summary>Python's round(x): to the nearest whole number, halves to even.</summary>
    public static int PyRound(double x) => (int)Math.Round(x, MidpointRounding.ToEven);

    // ------------------------------------------------------------------ geometry (dots)
    public void SetClip(int x0, int y0, int x1, int y1)
    {
        cx0 = Math.Max(0, x0);
        cy0 = Math.Max(0, y0);
        cx1 = Math.Min(W, x1);
        cy1 = Math.Min(H, y1);
    }

    public void ResetClip()
    {
        cx0 = 0;
        cy0 = 0;
        cx1 = W;
        cy1 = H;
    }

    public bool InClip(int x, int y) => x >= cx0 && x < cx1 && y >= cy0 && y < cy1;

    /// <summary>One dot (2 x 2 half-dots on a CJK screen), inside the clip.</summary>
    public void Dot(int x, int y, int v = 1)
    {
        if (x < cx0 || x >= cx1 || y < cy0 || y >= cy1) return;
        var b = (byte)v;
        if (Density == 1)
        {
            A[y * W + x] = b;
            return;
        }
        var mw = Mw;
        var i = 2 * y * mw + 2 * x;
        A[i] = b;
        A[i + 1] = b;
        A[i + mw] = b;
        A[i + mw + 1] = b;
    }

    /// <summary>The value at a dot (its top-left half-dot on a CJK screen); 0 outside the grid.</summary>
    public int At(int x, int y)
    {
        if (x < 0 || x >= W || y < 0 || y >= H) return 0;
        return Density == 1 ? A[y * W + x] : A[2 * y * Mw + 2 * x];
    }

    public void Rect(int x, int y, int w, int h, int v = 1)
    {
        int xa = Math.Max(x, cx0), ya = Math.Max(y, cy0), xb = Math.Min(x + w, cx1), yb = Math.Min(y + h, cy1);
        if (xa >= xb || ya >= yb) return;
        var b = (byte)v;
        int d = Density, mw = Mw;
        for (var yy = ya * d; yy < yb * d; yy++)
        {
            var row = yy * mw;
            for (var xx = xa * d; xx < xb * d; xx++) A[row + xx] = b;
        }
    }

    public void Frame(int x, int y, int w, int h, int v = 1)
    {
        Rect(x, y, w, 1, v);
        Rect(x, y + h - 1, w, 1, v);
        Rect(x, y, 1, h, v);
        Rect(x + w - 1, y, 1, h, v);
    }

    /// <summary>A row of dots; with off &gt; 0, on dots then off dots (a dotted rule: 1 on 1 off).</summary>
    public void HLine(int x, int y, int w, int v = 1, int on = 1, int off = 0)
    {
        for (var i = 0; i < w; i++)
            if (off == 0 || i % (on + off) < on) Dot(x + i, y, v);
    }

    public void VLine(int x, int y, int h, int v = 1, int on = 1, int off = 0)
    {
        for (var i = 0; i < h; i++)
            if (off == 0 || i % (on + off) < on) Dot(x, y + i, v);
    }

    /// <summary>A straight line of dots, both ends included (the reference's line(): rounded steps, halves to even).</summary>
    public void Line(int xa, int ya, int xb, int yb, int v = 1)
    {
        var n = Math.Max(Math.Max(Math.Abs(xb - xa), Math.Abs(yb - ya)), 1);
        for (var i = 0; i <= n; i++)
            Dot(PyRound(xa + (double)(xb - xa) * i / n), PyRound(ya + (double)(yb - ya) * i / n), v);
    }

    /// <summary>A bitmap's set dots at (x, y), its top-left; halo clears a box that many dots larger all round first
    /// (to the other value: 0 under ink, 1 under knocked-out dots).</summary>
    public void Blit(FrontRoomsPhoneBits bits, int x, int y, int v = 1, int halo = 0)
    {
        if (bits == null) return;
        if (halo > 0) Rect(x - halo, y - halo, bits.W + 2 * halo, bits.H + 2 * halo, v == 0 ? 1 : 0);
        for (var yy = 0; yy < bits.H; yy++)
            for (var xx = 0; xx < bits.W; xx++)
                if (bits[xx, yy]) Dot(x + xx, y + yy, v);
    }

    /// <summary>An icon that stands with words: doubled with the type (T x T dots a bit). Returns its drawn width.</summary>
    public int IBlit(FrontRoomsPhoneBits bits, int x, int y, int v = 1)
    {
        if (bits == null) return 0;
        if (T == 1)
        {
            Blit(bits, x, y, v);
            return bits.W;
        }
        for (var yy = 0; yy < bits.H; yy++)
            for (var xx = 0; xx < bits.W; xx++)
                if (bits[xx, yy]) Rect(x + xx * T, y + yy * T, T, T, v);
        return bits.W * T;
    }

    /// <summary>Clears rows [y0, y1) edge to edge and drops every text run whose glyph rows touch them (the toast).</summary>
    public void ClearBand(int y0, int y1)
    {
        y0 = Math.Max(0, y0);
        y1 = Math.Min(H, y1);
        if (y0 < y1) Array.Clear(A, y0 * Density * Mw, (y1 - y0) * Density * Mw);
        var gh = GlyphRows * T;
        Runs.RemoveAll(r => r.Y < y1 && r.Y + gh > y0);
    }

    /// <summary>One half-dot of a CJK screen (x, y in half-dots), inside the clip's dots; on a Latin screen, its dot.</summary>
    public void HalfDot(int hx, int hy, int v = 1)
    {
        if (Density == 1)
        {
            Dot(hx, hy, v);
            return;
        }
        if (hx < 0 || hy < 0 || hx >= Mw || hy >= Mh) return;
        A[hy * Mw + hx] = (byte)v;
    }

    /// <summary>Draws what waits for the end (CJK runs, as the reference's draw_cjk_runs). Call once, after the screen.</summary>
    public void Finish()
    {
        FinishText();
    }

    // Defined in FrontRoomsPhoneCanvas.Type.cs: clear the type state on a reset; draw the CJK runs at the end.
    partial void ResetText();
    partial void FinishText();

    // ------------------------------------------------------------------ out
    /// <summary>Copies the mask into an R8 texture of Mw x Mh in Unity's orientation (the glass's bottom row first) and
    /// applies it (keeps it readable: the cradle copies the docked one on the CPU). False when the texture does not fit.</summary>
    public bool Upload(Texture2D tex) => Upload(tex, null);

    /// <summary>The mask into <paramref name="tex"/>, with the interference over it while <paramref name="noise"/> shows
    /// (W7, FrontRoomsPhoneNoise): A itself is never changed, so the page, the deal and the hit tests stay as drawn.</summary>
    internal bool Upload(Texture2D tex, FrontRoomsPhoneNoise noise)
    {
        if (tex == null || tex.width != Mw || tex.height != Mh || tex.format != TextureFormat.R8) return false;
        int mw = Mw, mh = Mh;
        if (upload == null || upload.Length != mw * mh) upload = new byte[mw * mh];
        if (noise != null && noise.Shows)
            for (var y = 0; y < mh; y++) noise.CopyRow(A, y * mw, upload, (mh - 1 - y) * mw, mw, y, Density);
        else
            for (var y = 0; y < mh; y++) Buffer.BlockCopy(A, y * mw, upload, (mh - 1 - y) * mw, mw);
        tex.SetPixelData(upload, 0);
        tex.Apply(false, false);
        return true;
    }

    /// <summary>A mask texture for this canvas's density: R8, linear, point, clamp, no mips, not saved.</summary>
    public static Texture2D NewMaskTexture(int density, string name)
    {
        var d = density == 2 ? 2 : 1;
        var tex = new Texture2D(W * d, H * d, TextureFormat.R8, false, true)
        {
            name = name,
            filterMode = FilterMode.Point,
            wrapMode = TextureWrapMode.Clamp,
            hideFlags = HideFlags.HideAndDontSave,
            anisoLevel = 0,
        };
        return tex;
    }
}

/// <summary>A 1-bit bitmap (an icon or a glyph), W x H, y down: the PhoneIcons atlas's rects and the reference's '#'
/// rows.</summary>
internal sealed class FrontRoomsPhoneBits
{
    public readonly int W, H;
    readonly bool[] bits;

    public FrontRoomsPhoneBits(int w, int h)
    {
        W = Math.Max(0, w);
        H = Math.Max(0, h);
        bits = new bool[W * H];
    }

    public bool this[int x, int y]
    {
        get { return x >= 0 && y >= 0 && x < W && y < H && bits[y * W + x]; }
        set { if (x >= 0 && y >= 0 && x < W && y < H) bits[y * W + x] = value; }
    }

    /// <summary>The reference's form: rows of '#' (ink) and '.', separated by '|'.</summary>
    public static FrontRoomsPhoneBits FromRows(string rows)
    {
        var r = rows.Split('|');
        var b = new FrontRoomsPhoneBits(r.Length > 0 ? r[0].Length : 0, r.Length);
        for (var y = 0; y < b.H; y++)
            for (var x = 0; x < b.W && x < r[y].Length; x++)
                b[x, y] = r[y][x] == '#';
        return b;
    }

    /// <summary>Turned a quarter turn clockwise k times (numpy's rot90(a, -k), the reference's arrows).</summary>
    public FrontRoomsPhoneBits RotatedCw(int k)
    {
        k = ((k % 4) + 4) % 4;
        var b = this;
        for (var n = 0; n < k; n++)
        {
            var r = new FrontRoomsPhoneBits(b.H, b.W);
            for (var y = 0; y < b.H; y++)
                for (var x = 0; x < b.W; x++)
                    r[b.H - 1 - y, x] = b[x, y];
            b = r;
        }
        return b;
    }
}
