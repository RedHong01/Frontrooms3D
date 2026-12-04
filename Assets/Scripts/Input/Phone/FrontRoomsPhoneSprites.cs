using System.Collections.Generic;
using UnityEngine;

/// <summary>
/// The phone view's procedural sprites (交互设计, 2026-12-03): rounded plates for the placeholder body, a triangle for the
/// floor arrows and the facing arrow, the pointer, the glare and the scanlines. Made once per size and kept. All white, so
/// an Image's colour tints them; 100 pixels per unit, so one texel is one canvas pixel at the phone canvas's scale 1.
/// </summary>
static class FrontRoomsPhoneSprites
{
    static readonly Dictionary<string, Sprite> cache = new Dictionary<string, Sprite>();

    const float PixelsPerUnit = 100f;

    static Texture2D NewTexture(int w, int h, bool repeat, bool point)
    {
        var t = new Texture2D(w, h, TextureFormat.RGBA32, false);
        t.wrapMode = repeat ? TextureWrapMode.Repeat : TextureWrapMode.Clamp;
        t.filterMode = point ? FilterMode.Point : FilterMode.Bilinear;
        t.hideFlags = HideFlags.HideAndDontSave;
        return t;
    }

    static Sprite Make(string key, Texture2D t, Vector4 border, Vector2 pivot)
    {
        t.Apply(false, true);
        var s = Sprite.Create(t, new Rect(0f, 0f, t.width, t.height), pivot, PixelsPerUnit, 0, SpriteMeshType.FullRect, border);
        s.hideFlags = HideFlags.HideAndDontSave;
        s.name = "Phone " + key;
        cache[key] = s;
        return s;
    }

    /// <summary>A white square (a plain Image).</summary>
    public static Sprite Solid
    {
        get
        {
            Sprite s;
            if (cache.TryGetValue("solid", out s) && s != null) return s;
            var t = NewTexture(4, 4, false, true);
            var px = new Color32[16];
            for (var i = 0; i < px.Length; i++) px[i] = new Color32(255, 255, 255, 255);
            t.SetPixels32(px);
            return Make("solid", t, Vector4.zero, new Vector2(.5f, .5f));
        }
    }

    /// <summary>A white rounded plate, nine-sliced, with corners of <paramref name="radius"/> texels; an Image sets
    /// pixelsPerUnitMultiplier = radius / the corner it wants in pixels.</summary>
    public static Sprite Rounded(int radius)
    {
        radius = Mathf.Clamp(radius, 2, 64);
        var key = "round" + radius;
        Sprite s;
        if (cache.TryGetValue(key, out s) && s != null) return s;
        var size = radius * 2 + 2;
        var t = NewTexture(size, size, false, false);
        var px = new Color32[size * size];
        for (var y = 0; y < size; y++)
            for (var x = 0; x < size; x++)
            {
                var cx = Mathf.Clamp(x + .5f, radius, size - radius);
                var cy = Mathf.Clamp(y + .5f, radius, size - radius);
                var d = Vector2.Distance(new Vector2(x + .5f, y + .5f), new Vector2(cx, cy));
                var a = Mathf.Clamp01(radius + .5f - d);
                px[x + y * size] = new Color32(255, 255, 255, (byte)Mathf.RoundToInt(a * 255f));
            }
        t.SetPixels32(px);
        return Make(key, t, new Vector4(radius, radius, radius, radius), new Vector2(.5f, .5f));
    }

    /// <summary>A triangle pointing right (+x), centred.</summary>
    public static Sprite Triangle
    {
        get
        {
            Sprite s;
            if (cache.TryGetValue("tri", out s) && s != null) return s;
            const int n = 64;
            var t = NewTexture(n, n, false, false);
            var px = new Color32[n * n];
            var a = new Vector2(10f, 6f);
            var b = new Vector2(58f, 32f);
            var c = new Vector2(10f, 58f);
            for (var y = 0; y < n; y++)
                for (var x = 0; x < n; x++)
                {
                    var hits = 0;
                    for (var sy = 0; sy < 4; sy++)
                        for (var sx = 0; sx < 4; sx++)
                            if (InTriangle(new Vector2(x + (sx + .5f) / 4f, y + (sy + .5f) / 4f), a, b, c)) hits++;
                    px[x + y * n] = new Color32(255, 255, 255, (byte)(hits * 255 / 16));
                }
            t.SetPixels32(px);
            return Make("tri", t, Vector4.zero, new Vector2(.5f, .5f));
        }
    }

    static bool InTriangle(Vector2 p, Vector2 a, Vector2 b, Vector2 c)
    {
        var d1 = Cross(p, a, b);
        var d2 = Cross(p, b, c);
        var d3 = Cross(p, c, a);
        var neg = d1 < 0f || d2 < 0f || d3 < 0f;
        var pos = d1 > 0f || d2 > 0f || d3 > 0f;
        return !(neg && pos);
    }

    static float Cross(Vector2 p, Vector2 a, Vector2 b) => (p.x - b.x) * (a.y - b.y) - (a.x - b.x) * (p.y - b.y);

    // The pointer: an arrow with its tip at the top-left (pivot), in unit coordinates, y up.
    static readonly Vector2[] Arrow =
    {
        new Vector2(0f, 1f), new Vector2(0f, .26f), new Vector2(.2f, .43f), new Vector2(.36f, .08f),
        new Vector2(.5f, .14f), new Vector2(.35f, .49f), new Vector2(.62f, .49f)
    };

    /// <summary>The pointer's body (<paramref name="edge"/> false) or its outline, 48 texels, pivot at the tip.</summary>
    public static Sprite Pointer(bool edge)
    {
        var key = edge ? "ptr-edge" : "ptr-fill";
        Sprite s;
        if (cache.TryGetValue(key, out s) && s != null) return s;
        const int n = 48;
        const float inset = 3f;
        var t = NewTexture(n, n, false, false);
        var px = new Color32[n * n];
        for (var y = 0; y < n; y++)
            for (var x = 0; x < n; x++)
            {
                var hits = 0;
                for (var sy = 0; sy < 4; sy++)
                    for (var sx = 0; sx < 4; sx++)
                    {
                        var p = new Vector2(x + (sx + .5f) / 4f, y + (sy + .5f) / 4f);
                        if (edge ? NearArrow(p, n, inset, 2.2f) : InArrow(p, n, inset)) hits++;
                    }
                px[x + y * n] = new Color32(255, 255, 255, (byte)(hits * 255 / 16));
            }
        t.SetPixels32(px);
        return Make(key, t, Vector4.zero, new Vector2(inset / n, 1f - inset / n));
    }

    static Vector2 ArrowPoint(int i, int n, float inset) => new Vector2(inset + Arrow[i].x * (n - 2f * inset), inset + Arrow[i].y * (n - 2f * inset));

    static bool InArrow(Vector2 p, int n, float inset)
    {
        var inside = false;
        for (int i = 0, j = Arrow.Length - 1; i < Arrow.Length; j = i++)
        {
            var a = ArrowPoint(i, n, inset);
            var b = ArrowPoint(j, n, inset);
            if ((a.y > p.y) != (b.y > p.y) && p.x < (b.x - a.x) * (p.y - a.y) / (b.y - a.y) + a.x) inside = !inside;
        }
        return inside;
    }

    static bool NearArrow(Vector2 p, int n, float inset, float width)
    {
        if (InArrow(p, n, inset)) return true;
        for (int i = 0, j = Arrow.Length - 1; i < Arrow.Length; j = i++)
        {
            var a = ArrowPoint(i, n, inset);
            var b = ArrowPoint(j, n, inset);
            var ab = b - a;
            var u = Mathf.Clamp01(Vector2.Dot(p - a, ab) / Mathf.Max(.0001f, ab.sqrMagnitude));
            if ((a + ab * u - p).magnitude <= width) return true;
        }
        return false;
    }

    /// <summary>A soft white falloff from the top-left corner (the screen's glare).</summary>
    public static Sprite Glare
    {
        get
        {
            Sprite s;
            if (cache.TryGetValue("glare", out s) && s != null) return s;
            const int n = 64;
            var t = NewTexture(n, n, false, false);
            var px = new Color32[n * n];
            for (var y = 0; y < n; y++)
                for (var x = 0; x < n; x++)
                {
                    var u = (x + .5f) / n;
                    var v = 1f - (y + .5f) / n;
                    var k = Mathf.Clamp01(1f - (u * .8f + v * 1.1f) * .75f);
                    px[x + y * n] = new Color32(255, 255, 255, (byte)Mathf.RoundToInt(k * k * 255f));
                }
            t.SetPixels32(px);
            return Make("glare", t, Vector4.zero, new Vector2(.5f, .5f));
        }
    }

    /// <summary>Horizontal scanlines: a <paramref name="pitch"/>-texel tile whose first <paramref name="thick"/> rows are
    /// white, for a Tiled Image.</summary>
    public static Sprite Scanlines(int pitch, int thick)
    {
        pitch = Mathf.Clamp(pitch, 2, 16);
        thick = Mathf.Clamp(thick, 1, pitch - 1);
        var key = "scan" + pitch + "x" + thick;
        Sprite s;
        if (cache.TryGetValue(key, out s) && s != null) return s;
        var t = NewTexture(4, pitch, true, true);
        var px = new Color32[4 * pitch];
        for (var y = 0; y < pitch; y++)
            for (var x = 0; x < 4; x++)
                px[x + y * 4] = new Color32(255, 255, 255, (byte)(y < thick ? 255 : 0));
        t.SetPixels32(px);
        return Make(key, t, Vector4.zero, new Vector2(.5f, .5f));
    }
}
