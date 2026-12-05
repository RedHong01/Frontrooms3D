using System;
using System.Collections.Generic;
using UnityEngine;

/// <summary>
/// The annunciator strip (交互设计, 12-04): rows 0-11 of the phone's glass, printed glass outside the dot matrix
/// (平面视觉 · 信息设计's PHONE_SCREEN_SPEC.md section 4.1): the battery's outline and nub with its 8 bars, the
/// 7-segment date MM-DD-YY and the market's printed NO SVC. It is composed into one texture at 12 px a dot (1728 x 144),
/// R lit and G ghost, which 游戏视觉's FrontRooms/PhoneDots lays over the strip's rows of the held phone's glass (ghost at
/// 0.075 of the dot colour, then lit at full, no off-dot tint: spec 2.1 and 10.2) and their 3D panel over the docked
/// phone's (FrontRoomsPhoneView.StripTexture).
/// The shapes are 信息设计's bake (Resources/Phone, spec 10.1), drawn by their reference renderer's strip_layers()
/// (lcd_render.py at 7c477998) at 16 samples a px and kept as coverage (red / 255, top-down): PhoneStrip.png holds the
/// battery (outline and nub as one part, then bars 1-8) and the seven segments of one digit, PhoneLegends.png each
/// market's legend as it is printed (one line, set narrower or stacked). PhoneStrip.json places them per language: where
/// the 8 digits start (y 0) and where the legend sits. So the layout strip_layers() works out (the date centred on the
/// glass, or between the battery and the legend; the legend's three forms; spec 4.1) arrives solved and is not redone
/// here, and the baked parts stand in for strip_layers()'s rounded battery and seg_polys()'s polygons. Composing is the
/// bake's own compose() (its note in PhoneStrip.json): each channel is the max of the parts it takes, at the positions
/// given, clipped to the strip.
/// The bake is read once and shared by every strip (the held phone's and the preview's); each instance owns its texture
/// and recomposes only when what it shows changes, so calling <see cref="Compose"/> every frame costs a few compares.
/// </summary>
internal sealed class FrontRoomsPhoneStrip
{
    /// <summary>The strip's texture size: 144 x 12 dots at 12 px a dot (PhoneStrip.json pxPerDot).</summary>
    public const int PxPerDot = 12, Width = 144 * PxPerDot, Height = 12 * PxPerDot;

    const string StripPath = "Phone/PhoneStrip", LegendsPath = "Phone/PhoneLegends";
    /// <summary>The date's places (MM-DD-YY, spec 4.1) and the battery's bars.</summary>
    const int Places = 8, BarCount = 8;
    /// <summary>A digit's segments, bit k of a character's lit mask = SegmentNames[k] (the reference's SEGS).</summary>
    const string SegmentNames = "abcdefg";
    /// <summary>The texture's channels: R lit, G ghost (what PhoneDots and the 3D panel read).</summary>
    const int Lit = 0, Ghost = 1;

    /// <summary>R lit, G ghost; Width x Height, mipmapped, linear, trilinear, clamp. Null until the first Compose.</summary>
    public Texture2D Texture { get; private set; }

    // ------------------------------------------------------------------ what this strip shows
    byte[] texels;              // level 0 of the texture, Unity's row order (the strip's bottom row first), reused
    int texelBytes;             // 2 (RG16) or 4 (RGBA32)
    bool composed;
    string askedLang;           // the last code asked for and the layout it resolved to (resolved only on a change of
    Market askedMarket;         // the code, or of the bake: askedBake against bakeVersion)
    int askedBake;
    int shownBake;
    Market shownMarket;
    bool shownBattery;
    int shownBars;
    bool shownLit;
    readonly byte[] shownLights = new byte[Places];
    readonly byte[] wantLights = new byte[Places];

    /// <summary>Recomposes when anything differs from the last call: the language's legend and digit places, the battery
    /// (false: no frame and no bars, the dead phone), the lit bars (0..8; the rest ghosted), the 7-segment date (8 places
    /// of 0-9, '-' or ' ', anything else unlit). True when the texture changed. A78: <paramref name="lit"/> false is the off
    /// state (交互设计, GESTURE_SPEC 5.4's content rule: the held strip while the rules say away and the phone moves in hand):
    /// nothing lit, no battery outline, no lit bar, no date, no legend, the ghosts only (the bars' while there is a battery,
    /// every segment's).</summary>
    public bool Compose(string lang, bool battery, int litBars, string date8, bool lit = true)
    {
        Load();
        if (!composed || askedBake != bakeVersion || !string.Equals(lang, askedLang, StringComparison.Ordinal))
        {
            askedLang = lang;
            askedMarket = MarketFor(lang);
            askedBake = bakeVersion;
        }
        // Dead (no battery): no outline and no bars at all, lit or ghosted (the bake's note: "battery null draws neither
        // frame nor bars"), so the count no longer matters. Otherwise the 8 printed bars, 1..litBars lit (none when off).
        var bars = battery && lit ? Mathf.Clamp(litBars, 0, BarCount) : 0;
        var same = composed && Texture != null && shownBake == bakeVersion && askedMarket == shownMarket
            && battery == shownBattery && bars == shownBars && lit == shownLit;
        // The glass always has its 8 places: a missing place reads as a space (all seven segments ghosted), and so does
        // a character the segments cannot show (the bake's compose(): SEGS.get(ch, '')). A time never fits (spec 8,
        // DateWrong; REQUIREMENTS C38): the view sends 8 characters. Off, every place reads as a space.
        for (var i = 0; i < Places; i++)
        {
            var ch = date8 != null && i < date8.Length ? date8[i] : ' ';
            var on = lit && ch < lights.Length ? lights[ch] : (byte)0;
            wantLights[i] = on;
            same &= on == shownLights[i];
        }
        if (same) return false;

        var tex = Texture;
        if (tex == null)
        {
            // Two 8-bit channels are all coverage needs (the parts have 18 levels, the legends 256). Linear: the values
            // are coverage, not colour. Mipmapped and trilinear: the glass shows the strip at P px a dot, 12 / P times
            // smaller than it is composed (信息设计's Q1). A texture made in script keeps its full size under the
            // quality's mipmap limit (only a MipmapLimitDescriptor opts one in).
            var rg = SystemInfo.SupportsTextureFormat(TextureFormat.RG16);
            texelBytes = rg ? 2 : 4;
            tex = new Texture2D(Width, Height, rg ? TextureFormat.RG16 : TextureFormat.RGBA32, true, true)
            {
                name = "FrontRoomsPhoneStrip",
                filterMode = FilterMode.Trilinear,
                wrapMode = TextureWrapMode.Clamp,
                anisoLevel = 0,
                hideFlags = HideFlags.HideAndDontSave,
            };
            Texture = tex;
        }
        var n = Width * Height * texelBytes;
        if (texels == null || texels.Length != n) texels = new byte[n];
        else Array.Clear(texels, 0, n);

        // The bake's compose(): lit = max(frame, legend, bars 1..n, the segments the character lights); ghost = max(the
        // other bars, the other segments).
        if (battery)
        {
            if (lit && frame != null) Put(frame, frame.X, frame.Y, Lit);
            for (var i = 0; i < BarCount; i++)
            {
                var bar = barParts[i];
                if (bar != null) Put(bar, bar.X, bar.Y, i < bars ? Lit : Ghost);
            }
        }
        var market = askedMarket;
        if (market != null)
        {
            var places = Math.Min(Places, market.Digits.Length);
            for (var i = 0; i < places; i++)
                for (var k = 0; k < SegmentNames.Length; k++)
                {
                    var seg = segmentParts[k];
                    if (seg != null) Put(seg, market.Digits[i] + seg.X, seg.Y, ((wantLights[i] >> k) & 1) != 0 ? Lit : Ghost);
                }
            // NO SVC: printed glass, always lit, dead or not (spec 4.1; REQUIREMENTS C28); not in the off state (A78).
            if (lit && market.Legend != null) Put(market.Legend, market.Legend.X, market.Legend.Y, Lit);
        }
        tex.SetPixelData(texels, 0);
        tex.Apply(true, false);     // the mips from level 0; kept readable for the next change

        composed = true;
        shownBake = bakeVersion;
        shownMarket = market;
        shownBattery = battery;
        shownBars = bars;
        shownLit = lit;
        Array.Copy(wantLights, shownLights, Places);
        return true;
    }

    /// <summary>Destroys the texture: at the end of the frame while playing, or at once with <paramref name="now"/> (the
    /// application quitting, when no later frame may come).</summary>
    public void Release(bool now = false)
    {
        var tex = Texture;
        Texture = null;
        texels = null;
        composed = false;
        askedLang = null;
        askedMarket = null;
        shownMarket = null;
        Array.Clear(shownLights, 0, Places);
        if (tex == null) return;
        if (Application.isPlaying && !now) UnityEngine.Object.Destroy(tex);
        else UnityEngine.Object.DestroyImmediate(tex);
    }

    // One part's coverage into one channel, its top-left at (x0, y0) strip px (y down from the strip's top), as the
    // bake's put(): the max of what is there and the part, clipped to the strip. The texture's rows run bottom-up
    // (PhoneDots samples the strip upright: v 1 at its top), so strip row y is texture row Height - 1 - y.
    void Put(Part p, int x0, int y0, int channel)
    {
        int xa = Math.Max(0, x0), xb = Math.Min(Width, x0 + p.W);
        int ya = Math.Max(0, y0), yb = Math.Min(Height, y0 + p.H);
        if (xa >= xb || ya >= yb) return;
        var step = texelBytes;
        var cov = p.Cov;
        for (var y = ya; y < yb; y++)
        {
            var src = (y - y0) * p.W + (xa - x0);
            var dst = ((Height - 1 - y) * Width + xa) * step + channel;
            for (var x = xa; x < xb; x++, src++, dst += step)
            {
                var v = cov[src];
                if (v > texels[dst]) texels[dst] = v;
            }
        }
    }

    // ------------------------------------------------------------------ the bake (read once, shared by every strip)
    /// <summary>A baked part: its coverage (0..255, W x H, row-major from the top) and where its top-left goes in the
    /// strip (px, y down; for a segment, from its digit's origin).</summary>
    sealed class Part
    {
        public int X, Y, W, H;
        public byte[] Cov;
    }

    /// <summary>A market's layout (PhoneStrip.json languages.&lt;code&gt;): the 8 date places' origins (x in strip px,
    /// y 0) and its printed legend (null when the bake has none for it).</summary>
    sealed class Market
    {
        public int[] Digits;
        public Part Legend;
    }

    static bool loaded;
    static int bakeVersion;                                     // counts the reads, so a strip notices a re-read
    static Part frame;                                          // the battery's outline and nub: one part
    static readonly Part[] barParts = new Part[BarCount];       // bar1..bar8, left to right
    static readonly Part[] segmentParts = new Part[7];          // a..g (SegmentNames order)
    static readonly byte[] lights = new byte[128];              // a character's lit segments; 0 for any other
    static readonly Dictionary<string, Market> markets = new Dictionary<string, Market>();
    static readonly HashSet<string> unknownLangs = new HashSet<string>();

    // Without a domain reload (Enter Play Mode options) the statics would outlive a rebake applied between two plays.
    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.SubsystemRegistration)]
    static void ResetBake()
    {
        loaded = false;
        frame = null;
        Array.Clear(barParts, 0, barParts.Length);
        Array.Clear(segmentParts, 0, segmentParts.Length);
        Array.Clear(lights, 0, lights.Length);
        markets.Clear();
        unknownLangs.Clear();
    }

    /// <summary>The language's layout; a code the bake does not know shows en's (warned once).</summary>
    static Market MarketFor(string lang)
    {
        Market m;
        if (lang != null && markets.TryGetValue(lang, out m)) return m;
        if (markets.Count > 0 && unknownLangs.Add(lang ?? ""))
            Warn("PhoneStrip.json has no layout for the language '" + lang + "'; the strip shows en's date places and legend.");
        return markets.TryGetValue("en", out m) ? m : null;
    }

    static void Warn(string message) => Debug.LogWarning("[FrontRoomsPhoneStrip] " + message);

    /// <summary>Reads PhoneStrip.json, PhoneStrip.png and PhoneLegends.png once (the typed loads: a JSON and its PNG share
    /// a path), copies the parts' coverage out and unloads the assets (REQUIREMENTS J12-J16, J22-J26). What is missing
    /// or wrong is warned once and left off; the strip draws the rest.</summary>
    static void Load()
    {
        if (loaded) return;
        loaded = true;
        bakeVersion++;

        var json = Resources.Load<TextAsset>(StripPath);
        var root = json != null ? FrontRoomsPhoneJson.Parse(json.text) as Dictionary<string, object> : null;
        if (json != null) Resources.UnloadAsset(json);
        if (root == null)
        {
            Warn("needs Resources/" + StripPath + ".json (" + (json == null ? "missing" : "not JSON")
                + "); the strip stays blank: no battery, date or NO SVC.");
            return;
        }
        if (FrontRoomsPhoneJson.Num(root, "pxPerDot") != PxPerDot || FrontRoomsPhoneJson.Num(root, "w") != 144
            || FrontRoomsPhoneJson.Num(root, "h") != 12)
        {
            Warn("Resources/" + StripPath + ".json is not a 144 x 12-dot strip at " + PxPerDot
                + " px a dot (pxPerDot, w, h); the strip stays blank.");
            return;
        }

        // The segments each character lights ("segments": {"0": "abcdef", ..., "-": "g", " ": ""}).
        var segs = FrontRoomsPhoneJson.Obj(root, "segments");
        if (segs == null) Warn("PhoneStrip.json has no \"segments\"; every date segment shows ghosted.");
        else
            foreach (var kv in segs)
            {
                var on = kv.Value as string;
                if (kv.Key.Length != 1 || kv.Key[0] >= lights.Length || on == null) continue;
                var bits = 0;
                foreach (var s in on)
                {
                    var k = SegmentNames.IndexOf(s);
                    if (k >= 0) bits |= 1 << k;
                }
                lights[kv.Key[0]] = (byte)bits;
            }

        // The parts: the battery (outline and nub) and bars 1-8 at absolute strip px, the segments from a digit's origin.
        var parts = FrontRoomsPhoneJson.Obj(root, "parts");
        var names = new string[1 + BarCount + 7];
        names[0] = "frame";
        for (var i = 0; i < BarCount; i++) names[1 + i] = "bar" + (i + 1);
        for (var k = 0; k < 7; k++) names[1 + BarCount + k] = SegmentNames[k].ToString();
        var rects = new int[names.Length][];
        var ats = new int[names.Length][];
        int boxW = 0, boxH = 0;
        var missing = "";
        for (var i = 0; i < names.Length; i++)
            if (Placement(FrontRoomsPhoneJson.Obj(parts, names[i]), out rects[i], out ats[i])) Grow(rects[i], ref boxW, ref boxH);
            else missing += " " + names[i];
        if (missing.Length > 0) Warn("PhoneStrip.json lacks the parts" + missing + "; they are left off.");
        if (boxW > 0)
        {
            var px = ReadAtlas(StripPath, boxW, boxH, "the battery and the date's segments are left off");
            if (px != null)
            {
                frame = Cut(px, boxW, boxH, rects[0], ats[0]);
                for (var i = 0; i < BarCount; i++) barParts[i] = Cut(px, boxW, boxH, rects[1 + i], ats[1 + i]);
                for (var k = 0; k < 7; k++) segmentParts[k] = Cut(px, boxW, boxH, rects[1 + BarCount + k], ats[1 + BarCount + k]);
            }
        }

        // The markets: each language's 8 digit origins and its legend's place in PhoneLegends.png and in the strip.
        var languages = FrontRoomsPhoneJson.Obj(root, "languages");
        if (languages == null)
        {
            Warn("PhoneStrip.json has no \"languages\"; the strip shows the battery alone.");
            return;
        }
        var codes = new List<string>(languages.Count);
        var legendRects = new List<int[]>(languages.Count);
        var legendAts = new List<int[]>(languages.Count);
        int lw = 0, lh = 0;
        foreach (var kv in languages)
        {
            var node = kv.Value as Dictionary<string, object>;
            var digits = FrontRoomsPhoneJson.Ints(FrontRoomsPhoneJson.Arr(node, "digits"));
            if (digits == null || digits.Length != Places)
            {
                Warn("PhoneStrip.json: " + kv.Key + " has no " + Places + " digit places; its date is left off.");
                digits = new int[0];
            }
            int[] rect, at;
            if (Placement(FrontRoomsPhoneJson.Obj(node, "legend"), out rect, out at)) Grow(rect, ref lw, ref lh);
            else
            {
                Warn("PhoneStrip.json: " + kv.Key + " has no legend; its NO SVC is left off.");
                rect = null;
            }
            markets[kv.Key] = new Market { Digits = digits };
            codes.Add(kv.Key);
            legendRects.Add(rect);
            legendAts.Add(at);
        }
        if (lw == 0) return;
        var lpx = ReadAtlas(LegendsPath, lw, lh, "NO SVC is left off");
        if (lpx == null) return;
        for (var i = 0; i < codes.Count; i++)
            if (legendRects[i] != null) markets[codes[i]].Legend = Cut(lpx, lw, lh, legendRects[i], legendAts[i]);
    }

    /// <summary>A part's "rect" [x, y, w, h] in its atlas and "at" [x, y] in the strip; false when either is not there.</summary>
    static bool Placement(Dictionary<string, object> node, out int[] rect, out int[] at)
    {
        rect = FrontRoomsPhoneJson.Ints(FrontRoomsPhoneJson.Arr(node, "rect"));
        at = FrontRoomsPhoneJson.Ints(FrontRoomsPhoneJson.Arr(node, "at"));
        return rect != null && rect.Length == 4 && rect[0] >= 0 && rect[1] >= 0 && rect[2] > 0 && rect[3] > 0
            && at != null && at.Length == 2;
    }

    static void Grow(int[] rect, ref int w, ref int h)
    {
        w = Math.Max(w, rect[0] + rect[2]);
        h = Math.Max(h, rect[1] + rect[3]);
    }

    /// <summary>An atlas's pixels (GetPixels32: the bottom row first), or null with one warning when it is missing,
    /// unreadable, not the size its rects were packed into (the bake's atlas is exactly their box: a resize on import,
    /// such as Non-Power of 2 scaling, would move every part) or not coverage (an import that reads it as Alpha8 gives
    /// red 255 everywhere: REQUIREMENTS J22-J25).</summary>
    static Color32[] ReadAtlas(string path, int w, int h, string loss)
    {
        var tex = Resources.Load<Texture2D>(path);
        if (tex == null)
        {
            Warn("needs Resources/" + path + ".png; " + loss + ".");
            return null;
        }
        Color32[] px = null;
        if (!tex.isReadable || tex.width != w || tex.height != h)
            Warn("needs a readable " + w + " x " + h + " Resources/" + path + ".png (got " + tex.width + " x " + tex.height
                + (tex.isReadable ? "" : ", not readable") + "); " + loss
                + ". Its import must stay Read/Write, uncompressed, Non-Power of 2 None (the payload's .meta).");
        else
        {
            px = tex.GetPixels32();
            byte lo = 255, hi = 0;
            for (var i = 0; i < px.Length; i++)
            {
                var r = px[i].r;
                if (r < lo) lo = r;
                if (r > hi) hi = r;
            }
            if (lo != 0 || hi == 0)
            {
                Warn("Resources/" + path + ".png does not read as coverage (red " + lo + " to " + hi + ", format "
                    + tex.format + "); " + loss + ". Its import must keep the grey in red (no Alpha8, no alpha from grey).");
                px = null;
            }
        }
        Resources.UnloadAsset(tex);
        return px;
    }

    /// <summary>Copies a rect (top-down, as the JSON gives it) out of an atlas read bottom-up.</summary>
    static Part Cut(Color32[] px, int aw, int ah, int[] rect, int[] at)
    {
        if (rect == null || at == null) return null;
        int rx = rect[0], ry = rect[1], rw = rect[2], rh = rect[3];
        if (rx + rw > aw || ry + rh > ah) return null;
        var p = new Part { X = at[0], Y = at[1], W = rw, H = rh, Cov = new byte[rw * rh] };
        for (var y = 0; y < rh; y++)
        {
            var src = (ah - 1 - (ry + y)) * aw + rx;
            var dst = y * rw;
            for (var x = 0; x < rw; x++) p.Cov[dst + x] = px[src + x].r;
        }
        return p;
    }
}
