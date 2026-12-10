using System.Collections.Generic;
using UnityEngine;
using PadFamily = FrontRoomsInput.PadFamily;

/// <summary>
/// The pad notice's glyph (FrontRoomsPadNotice; A89 piece 2): a generic game controller seen from the front, in the key glyph's
/// 72 x 48 box (FrontRoomsKeyHud's panel glyph, so the card and the key panel are one family), drawn the way the HUD draws a
/// solid glyph over the world: a paper body (#F4F1E8, FrontRoomsHudStyle.TextPaper), ink marks on it (#141414, the HUD chip's ink,
/// FrontRoomsKeyHud.EnsureChip), and the shared 1 unit keyline OUTSIDE the silhouette (FrontRoomsHudStyle, hud_build DECISIONS
/// #22 / #31: the key glyph's own rule). No dark card behind it (RULES 9; Red 10-14, "我不希望有背后的这个黑色底").
/// No real brand's logo or shape: one body for every pad, and the family is told by its button grammar at most (the brief,
/// 2026-12-09), the same grammar the prompt bar already prints for the pad in hand (FrontRoomsPromptBar, D1/D6):
///  - Xbox, Generic (and None): the offset sticks (left stick high, the d-pad low beside it, the right stick low), four face dots;
///    a generic pad draws the Xbox grammar, the layout most pads without a family copy (its words say CONTROLLER);
///  - PlayStation: the d-pad high, both sticks low and level, the face buttons as their x o square triangle marks (the prompt bar
///    draws them the same way, as strokes);
///  - Nintendo: the offset grammar with its - and + between the sticks and the face (the prompt bar's Nintendo MENU is a +).
/// The masks are white with alpha = coverage (as the prompt bar's, FrontRoomsPromptBar.Draw), so the notice tints them: fill paper,
/// marks ink, keyline ink at the keyline's alpha. They are drawn on the CPU from signed distances (no shader, so no new keyword
/// and no new shader variant anywhere), anti-aliased from the distance, at the size the card shows them in screen pixels
/// (texels = pixels at rest: crisp), once per family and size for the run (HideAndDontSave, like the prompt bar's masks).
/// Geometry: design units, the 72 x 48 box with y DOWN from its top-left (as the masks are drawn; the prompt bar's convention).
/// Prototyped and looked at over the reception capture at 1080p and on the iPhone 16 Pro profile before it was written
/// (W/structures_assets/pad_connect_icon/journal.md).
/// </summary>
public static class FrontRoomsPadNoticeGlyph
{
    /// <summary>The glyph's box in design units: the key glyph's (FrontRoomsKeyHud: 72 x 48 at 1080p, x 0.85 on a handheld).</summary>
    public const float Width = 72f, Height = 48f;
    /// <summary>The keyline ring outside the silhouette, in design units: FrontRoomsHudStyle.KeylineDistance, scaled with the
    /// drawing as the key glyph's is (1 px at 1080p; 0.85 pt on a handheld, as the key's).</summary>
    public const float KeylineUnits = FrontRoomsHudStyle.KeylineDistance;

    /// <summary>The three masks of one family at one size (white, alpha = coverage), each the whole box.</summary>
    public struct Masks
    {
        public Texture2D Fill, Keyline, Marks;
        public int Texels, Rows;
        public bool Valid => Fill != null && Keyline != null && Marks != null;
    }

    // ---------------------------------------------------------------- the body (one for every family)
    // A rounded box for the face (centre 36, 16; half 26 x 12; corners 11) and two grips, capsules from the shoulders down and out
    // (17.5, 18.5 to 12, 35, radius 9, and their mirror), joined by a smooth minimum (k 7) so the shoulder runs into the grip in one
    // curve. Silhouette x 3..69, y 4..44, centred in the box; the keyline ring stays inside the box.
    const float FaceCx = 36f, FaceCy = 16f, FaceHx = 26f, FaceHy = 12f, FaceR = 11f;
    const float GripTopX = 17.5f, GripTopY = 18.5f, GripLowX = 12f, GripLowY = 35f, GripR = 9f, Blend = 7f;

    /// <summary>The signed distance (design units) to the body: negative inside.</summary>
    public static float Body(float x, float y)
    {
        var face = Box(x - FaceCx, y - FaceCy, FaceHx - FaceR, FaceHy - FaceR) - FaceR;
        var left = Segment(x, y, GripTopX, GripTopY, GripLowX, GripLowY) - GripR;
        var right = Segment(x, y, Width - GripTopX, GripTopY, Width - GripLowX, GripLowY) - GripR;
        return SmoothMin(SmoothMin(face, left, Blend), right, Blend);
    }

    // ---------------------------------------------------------------- the marks (by family)
    // Two rows: the upper at y 12.5, the lower at 21. Sticks are ink rings (radius 3.7, 1.9 wide, as the key's hole is an ink ring
    // in paper), the d-pad an ink plus, the face buttons four ink dots (radius 1.5, 3.5 from their centre) or PlayStation's marks
    // (1.2 wide strokes). At 1080p (a unit a pixel) the dots and rings read; on a phone (2.55 px a unit) the marks read as shapes.
    const float RowUp = 12.5f, RowLow = 21f, StickR = 3.7f, StickHalf = .95f, FaceX = 51f;

    enum Kind { Ring, Disc, Plus, Bar, Segment, SquareRing }

    struct Prim
    {
        public Kind kind;
        public float ax, ay, bx, by, r, w;      // a centre (or a segment's ends a and b); r a radius, arm or half size; w a half stroke
        public float x0, y0, x1, y1;            // bounds, grown by a unit (a texel past the edge is still drawn)
    }

    static Prim P(Kind kind, float ax, float ay, float r, float w, float reach)
    {
        return new Prim { kind = kind, ax = ax, ay = ay, r = r, w = w, x0 = ax - reach - 1f, y0 = ay - reach - 1f, x1 = ax + reach + 1f, y1 = ay + reach + 1f };
    }

    static Prim Seg(float ax, float ay, float bx, float by, float w)
    {
        return new Prim
        {
            kind = Kind.Segment, ax = ax, ay = ay, bx = bx, by = by, w = w,
            x0 = Mathf.Min(ax, bx) - w - 1f, y0 = Mathf.Min(ay, by) - w - 1f, x1 = Mathf.Max(ax, bx) + w + 1f, y1 = Mathf.Max(ay, by) + w + 1f
        };
    }

    static Prim[] offsetMarks, playStationMarks, nintendoMarks;

    static Prim[] MarksOf(PadFamily family)
    {
        if (family == PadFamily.PlayStation) return playStationMarks ?? (playStationMarks = PlayStationMarks());
        if (family == PadFamily.Nintendo) return nintendoMarks ?? (nintendoMarks = NintendoMarks());
        return offsetMarks ?? (offsetMarks = OffsetMarks(false));
    }

    // Xbox's grammar (and a generic pad's): left stick high, d-pad low inside it, right stick low, the four face dots high right.
    static Prim[] OffsetMarks(bool nintendo)
    {
        var list = new List<Prim>
        {
            P(Kind.Ring, 21f, RowUp, StickR, StickHalf, StickR + StickHalf),
            P(Kind.Plus, 28.5f, RowLow, 3.5f, 1.25f, 3.5f),
            P(Kind.Ring, 43.5f, RowLow, StickR, StickHalf, StickR + StickHalf),
            P(Kind.Disc, FaceX, RowUp - 3.5f, 1.5f, 0f, 1.5f),
            P(Kind.Disc, FaceX + 3.5f, RowUp, 1.5f, 0f, 1.5f),
            P(Kind.Disc, FaceX, RowUp + 3.5f, 1.5f, 0f, 1.5f),
            P(Kind.Disc, FaceX - 3.5f, RowUp, 1.5f, 0f, 1.5f),
        };
        if (nintendo)
        {
            // its - and + (the prompt bar prints a Nintendo pad's MENU as a +), between the left stick and the face dots
            list.Add(P(Kind.Bar, 32f, 9.5f, 1.5f, .45f, 1.5f));
            list.Add(P(Kind.Plus, 40f, 9.5f, 1.5f, .45f, 1.5f));
        }
        return list.ToArray();
    }

    static Prim[] NintendoMarks() => OffsetMarks(true);

    // PlayStation's grammar: the d-pad high left, both sticks low and level, the face buttons as their marks: the triangle above,
    // the circle right, the cross below, the square left (FrontRoomsInput.PadName's places; the prompt bar's MarkMask shapes).
    static Prim[] PlayStationMarks()
    {
        const float o = 3.8f, s = .6f;
        var ty = RowUp - o;
        return new[]
        {
            P(Kind.Plus, 21f, RowUp, 3.9f, 1.3f, 3.9f),
            P(Kind.Ring, 28.5f, RowLow, StickR, StickHalf, StickR + StickHalf),
            P(Kind.Ring, 43.5f, RowLow, StickR, StickHalf, StickR + StickHalf),
            Seg(FaceX, ty - 1.5f, FaceX + 1.55f, ty + 1.1f, s),
            Seg(FaceX + 1.55f, ty + 1.1f, FaceX - 1.55f, ty + 1.1f, s),
            Seg(FaceX - 1.55f, ty + 1.1f, FaceX, ty - 1.5f, s),
            P(Kind.Ring, FaceX + o, RowUp, 1.4f, s, 1.4f + s),
            Seg(FaceX - 1.2f, RowUp + o - 1.2f, FaceX + 1.2f, RowUp + o + 1.2f, s),
            Seg(FaceX + 1.2f, RowUp + o - 1.2f, FaceX - 1.2f, RowUp + o + 1.2f, s),
            P(Kind.SquareRing, FaceX - o, RowUp, 1.2f, s, 1.2f + s),
        };
    }

    /// <summary>The signed distance (design units) to the marks of a family: negative inside; a large number far from all.</summary>
    public static float Marks(PadFamily family, float x, float y) => MarksDistance(MarksOf(family), x, y);

    static float MarksDistance(Prim[] marks, float x, float y)
    {
        var d = 1e6f;
        for (var i = 0; i < marks.Length; i++)
        {
            var m = marks[i];
            if (x < m.x0 || x > m.x1 || y < m.y0 || y > m.y1) continue;
            float e;
            switch (m.kind)
            {
                case Kind.Ring: e = Mathf.Abs(Length(x - m.ax, y - m.ay) - m.r) - m.w; break;
                case Kind.Disc: e = Length(x - m.ax, y - m.ay) - m.r; break;
                case Kind.Plus: e = Mathf.Min(Box(x - m.ax, y - m.ay, m.r, m.w), Box(x - m.ax, y - m.ay, m.w, m.r)); break;
                case Kind.Bar: e = Box(x - m.ax, y - m.ay, m.r, m.w); break;
                case Kind.Segment: e = Segment(x, y, m.ax, m.ay, m.bx, m.by) - m.w; break;
                default: e = Mathf.Abs(Box(x - m.ax, y - m.ay, m.r, m.r)) - m.w; break;
            }
            if (e < d) d = e;
        }
        return d;
    }

    // ---------------------------------------------------------------- distance helpers (y down; any consistent axis works)
    static float Length(float x, float y) => Mathf.Sqrt(x * x + y * y);

    // The signed distance to a box of half size (hx, hy) about the origin (the prompt bar's Box).
    static float Box(float qx, float qy, float hx, float hy)
    {
        var dx = Mathf.Abs(qx) - hx;
        var dy = Mathf.Abs(qy) - hy;
        var ox = Mathf.Max(dx, 0f);
        var oy = Mathf.Max(dy, 0f);
        return Mathf.Sqrt(ox * ox + oy * oy) + Mathf.Min(Mathf.Max(dx, dy), 0f);
    }

    static float Segment(float px, float py, float ax, float ay, float bx, float by)
    {
        var abx = bx - ax;
        var aby = by - ay;
        var t = Mathf.Clamp01(((px - ax) * abx + (py - ay) * aby) / (abx * abx + aby * aby));
        return Length(px - (ax + abx * t), py - (ay + aby * t));
    }

    // The polynomial smooth minimum: a and b joined by a fillet about k wide.
    static float SmoothMin(float a, float b, float k)
    {
        var h = Mathf.Clamp01(.5f + .5f * (b - a) / k);
        return b + (a - b) * h - k * h * (1f - h);
    }

    // ---------------------------------------------------------------- the masks
    static readonly Dictionary<long, Masks> cache = new Dictionary<long, Masks>();

    /// <summary>The masks of a family drawn into <paramref name="texels"/> x <paramref name="rows"/> (the box's size on screen in
    /// whole pixels, so a texel is a pixel at rest). Drawn once per family and size for the run; later calls are a lookup.</summary>
    public static Masks For(PadFamily family, int texels, int rows)
    {
        texels = Mathf.Clamp(texels, 8, 1024);
        rows = Mathf.Clamp(rows, 6, 1024);
        var key = ((long)GrammarOf(family) << 32) | ((long)texels << 16) | (long)rows;
        Masks masks;
        if (cache.TryGetValue(key, out masks) && masks.Valid) return masks;
        masks = Draw(family, texels, rows);
        cache[key] = masks;
        return masks;
    }

    // Families that draw the same glyph share one set of masks.
    static int GrammarOf(PadFamily family) => family == PadFamily.PlayStation ? 1 : family == PadFamily.Nintendo ? 2 : 0;

    static Masks Draw(PadFamily family, int tw, int th)
    {
        var marks = MarksOf(family);
        var n = tw * th;
        var fill = new Color32[n];
        var ring = new Color32[n];
        var ink = new Color32[n];
        var ux = Width / tw;      // design units a texel
        var uy = Height / th;
        var tpu = tw / Width;     // texels a unit: the anti-aliasing scale (th / Height is within a texel of it)
        for (var j = 0; j < th; j++)
        {
            // texture rows run up from the bottom; the drawing's y runs down from the top (FrontRoomsPromptBar.Draw)
            var y = (th - j - .5f) * uy;
            for (var i = 0; i < tw; i++)
            {
                var x = (i + .5f) * ux;
                var d = Body(x, y);
                var f = Mathf.Clamp01(.5f - d * tpu);
                var k = Mathf.Clamp01(.5f - (d - KeylineUnits) * tpu) - f;
                var m = f > 0f ? Mathf.Clamp01(.5f - MarksDistance(marks, x, y) * tpu) * f : 0f;
                var o = j * tw + i;
                fill[o] = White(f);
                ring[o] = White(k);
                ink[o] = White(m);
            }
        }
        var name = "pad notice " + GrammarOf(family) + " " + tw + "x" + th;
        return new Masks { Fill = Tex(name + " fill", tw, th, fill), Keyline = Tex(name + " keyline", tw, th, ring), Marks = Tex(name + " marks", tw, th, ink), Texels = tw, Rows = th };
    }

    static Color32 White(float a) => new Color32(255, 255, 255, (byte)Mathf.RoundToInt(Mathf.Clamp01(a) * 255f));

    static Texture2D Tex(string name, int w, int h, Color32[] pixels)
    {
        var tex = new Texture2D(w, h, TextureFormat.RGBA32, false) { name = name, wrapMode = TextureWrapMode.Clamp, filterMode = FilterMode.Bilinear, hideFlags = HideFlags.HideAndDontSave };
        tex.SetPixels32(pixels);
        tex.Apply(false, true);
        return tex;
    }
}
