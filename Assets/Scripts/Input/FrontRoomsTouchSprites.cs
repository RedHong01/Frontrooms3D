using System.Collections.Generic;
using UnityEngine;

/// <summary>
/// Anti-aliased sprites for the touch layer, drawn at the device's pixel
/// density (points × FrontRoomsHandheld.PointScale) so a 2 pt ring is a crisp
/// 6 px ring on a @3x iPhone. The shapes are the desktop HUD kit's: discs,
/// rings (the keycap outline and the hold ring), arcs (the stick's run line),
/// a rounded keycap and the pause card's legend glyphs. Cached by size.
/// </summary>
public static class FrontRoomsTouchSprites
{
    public enum Glyph { Move, Drag, Run, Use, Hold, SprintButton, Slow }

    static readonly Dictionary<string, Sprite> cache = new Dictionary<string, Sprite>();

    static float Density => Mathf.Clamp(FrontRoomsHandheld.PointScale, 1f, 4f);

    /// <summary>A filled disc <paramref name="diameter"/> points across.</summary>
    public static Sprite Disc(float diameter) => Ring(diameter, 0f);

    /// <summary>A ring whose stroke sits inside the diameter (Figma's inside stroke). A stroke of 0 fills it.</summary>
    public static Sprite Ring(float diameter, float stroke)
    {
        var px = Mathf.Clamp(Mathf.CeilToInt(diameter * Density) + 2, 8, 1024);
        var strokePx = stroke * Density;
        var key = "ring:" + px + ":" + Mathf.RoundToInt(strokePx * 10f);
        if (cache.TryGetValue(key, out var cached) && cached != null) return cached;
        var tex = NewTexture(px, px, key);
        var pixels = new Color32[px * px];
        var c = (px - 1) * .5f;
        var outer = diameter * Density * .5f;
        var inner = stroke > 0f ? outer - strokePx : -1f;
        for (var y = 0; y < px; y++)
        for (var x = 0; x < px; x++)
        {
            var d = Mathf.Sqrt((x - c) * (x - c) + (y - c) * (y - c));
            var a = Mathf.Clamp01(outer - d + .5f);
            if (inner >= 0f) a *= Mathf.Clamp01(d - inner + .5f);
            pixels[y * px + x] = new Color32(255, 255, 255, (byte)Mathf.RoundToInt(a * 255f));
        }
        return Finish(tex, pixels, key);
    }

    /// <summary>
    /// Part of a ring (inside stroke at <paramref name="diameter"/>) centred on straight up, ±<paramref name="halfAngle"/>
    /// degrees, solid or dashed: <paramref name="dash"/> on and <paramref name="gap"/> off, in points along the stroke's
    /// middle, with a dash on the top. 180 draws the whole ring, its dashes evened out round it. The texture holds only
    /// the arc's bounds; place it with <see cref="PointSize"/> and <see cref="PivotOf"/> (the pivot is the ring's centre).
    /// </summary>
    public static Sprite Arc(float diameter, float stroke, float halfAngle, float dash, float gap)
    {
        var density = Density;
        var outer = diameter * density * .5f;
        var inner = outer - stroke * density;
        var mid = (outer + inner) * .5f;
        var half = Mathf.Clamp(halfAngle, 1f, 180f) * Mathf.Deg2Rad;
        var full = half >= Mathf.PI - 1e-4f;
        var key = "arc:" + Mathf.RoundToInt(outer * 20f) + ":" + Mathf.RoundToInt(stroke * density * 10f) + ":" + Mathf.RoundToInt(halfAngle * 10f) + ":" + dash + ":" + gap;
        if (cache.TryGetValue(key, out var cached) && cached != null) return cached;
        // Bounds in pixels round the centre, y up, one pixel of margin.
        var reachX = half >= Mathf.PI * .5f ? outer : outer * Mathf.Sin(half);
        var lowY = full ? -outer : Mathf.Min(inner * Mathf.Cos(half), outer * Mathf.Cos(half));
        var minX = -reachX - 1f;
        var minY = lowY - 1f;
        var w = Mathf.Clamp(Mathf.CeilToInt(reachX * 2f + 2f), 4, 1024);
        var h = Mathf.Clamp(Mathf.CeilToInt(outer - lowY + 2f), 4, 1024);
        var period = (dash + gap) * density;
        var on = dash * density;
        if (dash > 0f && full)
        {
            var count = Mathf.Max(1, Mathf.RoundToInt(Mathf.PI * 2f * mid / period));
            on *= Mathf.PI * 2f * mid / count / period;
            period = Mathf.PI * 2f * mid / count;
        }
        var tex = NewTexture(w, h, key);
        var pixels = new Color32[w * h];
        for (var y = 0; y < h; y++)
        for (var x = 0; x < w; x++)
        {
            var px = minX + x + .5f;
            var py = minY + y + .5f;
            var d = Mathf.Sqrt(px * px + py * py);
            var a = Mathf.Clamp01(outer - d + .5f) * Mathf.Clamp01(d - inner + .5f);
            if (a > 0f)
            {
                var theta = Mathf.Atan2(px, py);
                if (!full) a *= Mathf.Clamp01((half - Mathf.Abs(theta)) * mid + .5f);
                if (dash > 0f)
                {
                    var u = theta * mid + on * .5f;
                    u -= Mathf.Floor(u / period) * period;
                    a *= Mathf.Clamp01(Mathf.Min(u, on - u) + .5f);
                }
            }
            pixels[y * w + x] = new Color32(255, 255, 255, (byte)Mathf.RoundToInt(a * 255f));
        }
        tex.SetPixels32(pixels);
        tex.Apply(false, true);
        var sprite = Sprite.Create(tex, new Rect(0, 0, w, h), new Vector2(-minX / w, -minY / h), 100f * density, 0, SpriteMeshType.FullRect);
        sprite.name = key;
        sprite.hideFlags = HideFlags.DontSave;
        cache[key] = sprite;
        return sprite;
    }

    /// <summary>A sprite's size in points (canvas units).</summary>
    public static Vector2 PointSize(Sprite sprite) => sprite == null ? Vector2.zero : sprite.rect.size * (100f / sprite.pixelsPerUnit);

    /// <summary>A sprite's pivot as a RectTransform pivot (0..1 of its rect, may lie outside).</summary>
    public static Vector2 PivotOf(Sprite sprite) => sprite == null ? new Vector2(.5f, .5f) : new Vector2(sprite.pivot.x / sprite.rect.width, sprite.pivot.y / sprite.rect.height);

    /// <summary>A rounded rectangle, filled or (stroke &gt; 0) outlined, as a 9-slice sprite.</summary>
    public static Sprite RoundRect(float radius, float stroke)
    {
        var r = Mathf.Max(1f, radius * Density);
        var s = stroke * Density;
        var px = Mathf.CeilToInt(r * 2f + 4f);
        var key = "rrect:" + px + ":" + Mathf.RoundToInt(r * 10f) + ":" + Mathf.RoundToInt(s * 10f);
        if (cache.TryGetValue(key, out var cached) && cached != null) return cached;
        var tex = NewTexture(px, px, key);
        var pixels = new Color32[px * px];
        var half = px * .5f;
        for (var y = 0; y < px; y++)
        for (var x = 0; x < px; x++)
        {
            var dx = Mathf.Max(Mathf.Abs(x + .5f - half) - (half - r), 0f);
            var dy = Mathf.Max(Mathf.Abs(y + .5f - half) - (half - r), 0f);
            var d = Mathf.Sqrt(dx * dx + dy * dy);
            var a = Mathf.Clamp01(r - d + .5f);
            if (s > 0f) a *= Mathf.Clamp01(d - (r - s) + .5f);
            pixels[y * px + x] = new Color32(255, 255, 255, (byte)Mathf.RoundToInt(a * 255f));
        }
        tex.SetPixels32(pixels);
        tex.Apply(false, true);
        var border = Mathf.Floor(half - 1f);
        // 100 × density pixels per unit: a sliced border of n px is n / density points on a canvas at the default 100 reference.
        var sprite = Sprite.Create(tex, new Rect(0, 0, px, px), new Vector2(.5f, .5f), 100f * Density, 0, SpriteMeshType.FullRect, new Vector4(border, border, border, border));
        sprite.name = key;
        cache[key] = sprite;
        return sprite;
    }

    /// <summary>A <see cref="Stroke"/>'s clear screen pixels round its shape: past its 1 px feather, so the quad's own edge always lies
    /// on alpha 0 and the edge the eye sees is the texture's.</summary>
    public const float StrokeMarginPx = 2f;

    /// <summary>A <see cref="Stroke"/>'s texels per screen pixel. Its 1 px feather is then drawn over 4 texels, and the bilinear filter
    /// adds a quarter pixel to it: the edge reads as crisp as the screen's 4 samples made it (at one texel a pixel the filter doubles
    /// the feather to about 2 px, a visibly softer line: the first comparison, 12-11). No mipmaps, so the screen reads the finest.</summary>
    const int StrokeTexelsPerPixel = 4;

    /// <summary>
    /// A stroke <paramref name="thickness"/> points thick whose edges are its texture's, not its quad's (H8, 技术美术 2026-12-11: on
    /// iOS's 1-sample screen a turned quad's own edge, smoothed today only by the screen's 4 or 2 samples, shows 1 px stairs; a
    /// texture's edge filters the same at any sample count). Its sides and ends are feathered over 1 screen pixel (a pixel's
    /// coverage at the edge, as the rings' here), with <see cref="StrokeMarginPx"/> clear beyond; its ends are half round (a
    /// capsule, <paramref name="round"/>) or square. Drawn at StrokeTexelsPerPixel texels a pixel. A 9-slice: a longer stroke
    /// stretches two uniform middle columns, never its ends or its thickness. Draw it on the quad <see cref="StrokeQuad"/> gives,
    /// centred where the stroke is.
    /// </summary>
    public static Sprite Stroke(float thickness, bool round)
    {
        var density = Density;
        const int k = StrokeTexelsPerPixel;
        var perPoint = density * k;
        // In texels: half the thickness, the clear margin, the 1 px feather.
        var r = Mathf.Max(.25f * k, thickness * perPoint * .5f);
        const float m = StrokeMarginPx * k;
        var key = "stroke:" + (round ? "round:" : "square:") + Mathf.RoundToInt(r * 100f) + ":" + Mathf.RoundToInt(density * 100f);
        if (cache.TryGetValue(key, out var cached) && cached != null) return cached;
        // The ends (columns) and the sides (rows) in whole texels, with two uniform middle columns and rows between them.
        var endTexels = Mathf.CeilToInt(m + (round ? r : k));
        var sideTexels = Mathf.CeilToInt(m + r);
        var w = endTexels * 2 + 2;
        var h = sideTexels * 2 + 2;
        var tex = NewTexture(w, h, key);
        var pixels = new Color32[w * h];
        var capX = m + r;
        for (var y = 0; y < h; y++)
        for (var x = 0; x < w; x++)
        {
            // Texels across from the stroke's middle line, and along from the nearer end of the texture.
            var v = y + .5f - h * .5f;
            var u = Mathf.Min(x + .5f, w - (x + .5f));
            float d;
            if (round) d = u < capX ? Mathf.Sqrt((capX - u) * (capX - u) + v * v) - r : Mathf.Abs(v) - r;
            else
            {
                var ox = m - u;
                var oy = Mathf.Abs(v) - r;
                var qx = Mathf.Max(ox, 0f);
                var qy = Mathf.Max(oy, 0f);
                d = Mathf.Sqrt(qx * qx + qy * qy) + Mathf.Min(Mathf.Max(ox, oy), 0f);
            }
            pixels[y * w + x] = new Color32(255, 255, 255, (byte)Mathf.RoundToInt(Mathf.Clamp01(.5f - d / k) * 255f));
        }
        tex.SetPixels32(pixels);
        tex.Apply(false, true);
        var sprite = Sprite.Create(tex, new Rect(0, 0, w, h), new Vector2(.5f, .5f), 100f * perPoint, 0, SpriteMeshType.FullRect,
            new Vector4(endTexels, sideTexels, endTexels, sideTexels));
        sprite.name = key;
        sprite.hideFlags = HideFlags.DontSave;
        cache[key] = sprite;
        return sprite;
    }

    /// <summary>A <see cref="Stroke"/> sprite's clear margin at each end, in points (0 for null).</summary>
    public static float StrokeMargin(Sprite stroke) => stroke == null ? 0f : StrokeMarginPx * StrokeTexelsPerPixel * 100f / stroke.pixelsPerUnit;

    /// <summary>The quad, in points, that draws a <paramref name="length"/> point stroke (tip to tip when round) with a
    /// <see cref="Stroke"/> sprite: the length and the clear margin at each end, by the sprite's own height.</summary>
    public static Vector2 StrokeQuad(Sprite stroke, float length) => new Vector2(length + 2f * StrokeMargin(stroke), PointSize(stroke).y);

    /// <summary>A white square for washes, rules and dividers.</summary>
    public static Sprite Solid()
    {
        const string key = "solid";
        if (cache.TryGetValue(key, out var cached) && cached != null) return cached;
        var tex = NewTexture(4, 4, key);
        var pixels = new Color32[16];
        for (var i = 0; i < 16; i++) pixels[i] = new Color32(255, 255, 255, 255);
        return Finish(tex, pixels, key);
    }

    /// <summary>A vertical fade (opaque at the bottom) for the scroll edge of the settings column.</summary>
    public static Sprite FadeUp()
    {
        const string key = "fadeup";
        if (cache.TryGetValue(key, out var cached) && cached != null) return cached;
        var tex = NewTexture(4, 64, key);
        var pixels = new Color32[4 * 64];
        for (var y = 0; y < 64; y++)
        {
            var a = (byte)Mathf.RoundToInt((1f - y / 63f) * 255f);
            for (var x = 0; x < 4; x++) pixels[y * 4 + x] = new Color32(255, 255, 255, a);
        }
        return Finish(tex, pixels, key);
    }

    /// <summary>The pause card's legend glyphs (22 pt, drawn in white, tinted ink by the view).</summary>
    public static Sprite GlyphSprite(Glyph glyph)
    {
        const float size = 22f;
        var px = Mathf.CeilToInt(size * Density);
        var key = "glyph:" + glyph + ":" + px;
        if (cache.TryGetValue(key, out var cached) && cached != null) return cached;
        var tex = NewTexture(px, px, key);
        var pixels = new Color32[px * px];
        var k = px / size;
        for (var y = 0; y < px; y++)
        for (var x = 0; x < px; x++)
        {
            // Points with y up from the glyph's bottom.
            var p = new Vector2((x + .5f) / k, (y + .5f) / k);
            var a = GlyphCoverage(glyph, p, 1f / k);
            pixels[y * px + x] = new Color32(255, 255, 255, (byte)Mathf.RoundToInt(Mathf.Clamp01(a) * 255f));
        }
        return Finish(tex, pixels, key);
    }

    static float RingCov(Vector2 p, Vector2 c, float radius, float stroke, float aa)
    {
        var d = (p - c).magnitude;
        return Mathf.Clamp01((radius - d) / aa + .5f) * Mathf.Clamp01((d - (radius - stroke)) / aa + .5f);
    }

    static float DiscCov(Vector2 p, Vector2 c, float radius, float aa) => Mathf.Clamp01((radius - (p - c).magnitude) / aa + .5f);

    static float GlyphCoverage(Glyph glyph, Vector2 p, float aa)
    {
        var c = new Vector2(11f, 11f);
        switch (glyph)
        {
            case Glyph.Move:
                return Mathf.Max(RingCov(p, c, 10f, 2f, aa), DiscCov(p, c + new Vector2(3f, 3f), 4f, aa));
            case Glyph.Drag:
            {
                var line = Mathf.Clamp01((1f - Mathf.Abs(p.y - 11f)) / aa + .5f) * (p.x > 3f && p.x < 19f ? 1f : 0f);
                return Mathf.Max(line, Mathf.Max(DiscCov(p, new Vector2(4f, 11f), 3.5f, aa), DiscCov(p, new Vector2(19f, 11f), 2.5f, aa) * .45f));
            }
            case Glyph.Run:
            {
                // The stick (faint), its run line ahead (±60°) and the thumb just past it (Figma glyph · run).
                var o = new Vector2(11f, 7f);
                var ang = Mathf.Abs(Mathf.Atan2(p.x - o.x, p.y - o.y));
                var line = RingCov(p, o, 10.75f, 1.5f, aa) * Mathf.Clamp01((Mathf.PI / 3f - ang) * 10f / aa + .5f);
                return Mathf.Max(RingCov(p, o, 6.75f, 1.5f, aa) * .35f, Mathf.Max(line, DiscCov(p, new Vector2(11f, 19.4f), 2.25f, aa)));
            }
            case Glyph.Use:
                return Mathf.Max(RingCov(p, c, 10f, 2f, aa), DiscCov(p, c, 3f, aa));
            case Glyph.Hold:
            {
                var track = RingCov(p, c, 9f, 2.5f, aa) * .22f;
                // The progress arc: clockwise from the top over 60 % of the turn.
                var ang = Mathf.Atan2(p.x - c.x, p.y - c.y);
                if (ang < 0f) ang += Mathf.PI * 2f;
                var arc = ang <= .6f * Mathf.PI * 2f ? RingCov(p, c, 9f, 2.5f, aa) : 0f;
                return Mathf.Max(track, arc);
            }
            case Glyph.SprintButton:
                return RingCov(p, c, 10f, 2f, aa);
            case Glyph.Slow:
                // The stick ring faint, the slow ring 0.43 x r solid and the knob at the centre: creep near the
                // middle (Figma 3503:7311, signed by 平面视觉 10-22; 1.5 strokes).
                return Mathf.Max(RingCov(p, c, 10.5f, 1.5f, aa) * .35f, Mathf.Max(RingCov(p, c, 5.05f, 1.5f, aa), DiscCov(p, c, 2.25f, aa)));
        }
        return 0f;
    }

    static Texture2D NewTexture(int w, int h, string name)
    {
        return new Texture2D(w, h, TextureFormat.RGBA32, false)
        {
            name = "FrontRooms touch " + name,
            filterMode = FilterMode.Bilinear,
            wrapMode = TextureWrapMode.Clamp,
            hideFlags = HideFlags.DontSave
        };
    }

    static Sprite Finish(Texture2D tex, Color32[] pixels, string key)
    {
        tex.SetPixels32(pixels);
        tex.Apply(false, true);
        var sprite = Sprite.Create(tex, new Rect(0, 0, tex.width, tex.height), new Vector2(.5f, .5f), 100f * Density, 0, SpriteMeshType.FullRect);
        sprite.name = key;
        sprite.hideFlags = HideFlags.DontSave;
        cache[key] = sprite;
        return sprite;
    }
}
