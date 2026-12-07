using System;
using System.Collections.Generic;
using UnityEngine;

/// <summary>
/// The phone screen's baked dot assets (平面视觉 · 信息设计's package in Resources/Phone, PHONE_SCREEN_SPEC.md section 10;
/// 交互设计, 12-04): the VISITOR face (VisitorFace.json/png), the 16-dot CJK faces (Faces/&lt;code&gt;.json/png) and the
/// icons (PhoneIcons.json/png). The screen draws type and icons from these bits only, never from a font: the atlases were
/// baked from what the reference renderer draws with (lcd_face.py's glyphs and its CJK bitmap fonts; checked 12-04:
/// VisitorFace.png equals lcd_face.G cell for cell, PhoneIcons.png equals lcd_render.ICONS and its arrow turns).
/// Each atlas is read once into managed bits (GetPixels32, red &gt; 127 = ink, rows bottom-up: index (h - 1 - y) x w + x),
/// its size and readability checked as FrontRoomsTerminalFace checks its own, and its assets unloaded at once, so no
/// readable CPU + GPU copy stays (FrontRoomsStairSigns' rule). The VISITOR face and the icons are loaded once; only the
/// current language's CJK face is kept. EnsureLanguage's reads may also run a bounded step a frame during the title
/// (LanguageRead, for FrontRoomsPhoneView.WarmStatics: 关卡设计's ask, 2026-12-05 13:0x); a face is then set in one go, as here.
/// </summary>
internal static class FrontRoomsPhoneAssets
{
    const string VisitorPath = "Phone/VisitorFace", IconsPath = "Phone/PhoneIcons", FacesFolder = "Phone/Faces/",
        HyphensPath = "Phone/PhoneHyphens";

    /// <summary>VISITOR's 6 x 12 cell (lcd_face.py ADV and LINE; VisitorFace.json advance and line) and what of it draws:
    /// rows 0-10 (11 is the line gap) and columns 0-5 (column 5 is inked only by the em dash, so dashes join; lcd_render
    /// Canvas.text draws it from column 4, the bake put it in the atlas).</summary>
    public const int VisitorAdvance = 6, VisitorLine = 12, VisitorRows = 11, VisitorCols = 6;
    /// <summary>A CJK face's slot in half-dots (Faces/*.json slotW, slotH): a half glyph is one slot, a wide one two.</summary>
    public const int SlotW = 8, SlotH = 16;
    // PhoneIcons.png as baked (12-03 23:41): it has no size of its own in the JSON, so a rebake that resizes it updates
    // these. An exact size is what catches an import that resampled it (Non-Power of 2 not None).
    const int IconsW = 64, IconsH = 31;
    // U+00A0 is in no face (D38): it draws as the space (decision 14).
    const char NoBreakSpace = (char)0x00A0;

    // VISITOR: per slot 11 rows, bit c = column c.
    static bool visitorTried;
    static byte[] visitorBits;
    static readonly Dictionary<char, int> visitorSlots = new Dictionary<char, int>(256);
    static int visitorFallback = -1;

    // The current CJK face: per slot 16 rows, bit c = column c (a wide glyph is slots k, k + 1).
    static string cjkCode;
    static byte[] cjkBits;
    static readonly Dictionary<char, int> cjkHalf = new Dictionary<char, int>(128);
    static readonly Dictionary<char, int> cjkWide = new Dictionary<char, int>(1024);
    static int cjkFallback = -1;

    static bool iconsTried;
    static readonly Dictionary<string, FrontRoomsPhoneBits> icons = new Dictionary<string, FrontRoomsPhoneBits>(32);

    static bool lastOk;
    // Counts the changes of the faces loaded (EnsureLanguage's, a face set), so a stepped read (LanguageRead) that another
    // EnsureLanguage overtook between its steps (the settings preview's, Begin's) sets nothing.
    static int languageEpoch;
    // LanguageRead's face read under way: LoadCjk of the same code finishes it instead of reading the files again (a read
    // stopped part way had unloaded them: land_warmstatics' check, 2026-12-05). Commit, another language and ResetStatics clear it.
    static FaceRead stepping;
    static readonly HashSet<string> warned = new HashSet<string>();
#if UNITY_EDITOR
    static readonly HashSet<string> logged = new HashSet<string>();
#endif

    /// <summary>The language whose faces are loaded ("" before the first EnsureLanguage).</summary>
    public static string LoadedLanguage { get; private set; } = "";

    /// <summary>Loads, once, what a language draws with (the VISITOR face always; Faces/&lt;code&gt; for ja, ko,
    /// zh-Hans, zh-Hant; the icons). False, with one warning, when a file is missing or unreadable.</summary>
    public static bool EnsureLanguage(string code)
    {
        if (string.IsNullOrEmpty(code)) code = "en";
        if (code == LoadedLanguage) return lastOk;
        if (stepping != null && stepping.Code != code) stepping = null;   // another face's read under way is not wanted now
        var ok = LoadVisitor();
        ok &= LoadIcons();
        if (FrontRoomsPhoneCanvas.IsCjk(code)) ok &= LoadCjk(code);
        else DropCjk();   // keep only the current language's CJK face (grid brief, A1)
        LoadedLanguage = code;
        lastOk = ok;
        languageEpoch++;
        return ok;
    }

    /// <summary>A PhoneIcons bitmap by its name in PhoneIcons.json (k_map, tri_l, m_stair, s_key, arrow_ne, unread,
    /// bullet, here ...); null when there is none. The same instance every call: treat it as read-only.</summary>
    public static FrontRoomsPhoneBits Icon(string name)
    {
        if (string.IsNullOrEmpty(name)) return null;
        LoadIcons();
        FrontRoomsPhoneBits bits;
        return icons.TryGetValue(name, out bits) ? bits : null;
    }

    // ------------------------------------------------------------------ the title's warm (FrontRoomsPhoneView.WarmStatics)
    /// <summary>The files EnsureLanguage(code) and the first wrap would still read, asked for with Resources.LoadAsync, so the
    /// stepped reads find them in memory (关卡设计's ask, 2026-12-05 13:0x; their title preloads ask for the same files, and both
    /// requests end together): the VISITOR face and the icons until read, the soft hyphens until read, and code's 16-dot face
    /// for ja, ko, zh-Hans and zh-Hant until it is the one loaded.</summary>
    internal static void RequestFiles(string code, List<ResourceRequest> into)
    {
        if (string.IsNullOrEmpty(code)) code = "en";
        if (!visitorTried) RequestPair(VisitorPath, into);
        if (!iconsTried) RequestPair(IconsPath, into);
        if (FrontRoomsPhoneCanvas.IsCjk(code) && cjkCode != code) RequestPair(FacesFolder + code, into);
        if (!FrontRoomsPhoneCanvas.HyphensRead) into.Add(Resources.LoadAsync<TextAsset>(HyphensPath));
    }

    // A JSON and its PNG share a path: both typed requests (J13).
    static void RequestPair(string path, List<ResourceRequest> into)
    {
        into.Add(Resources.LoadAsync<TextAsset>(path));
        into.Add(Resources.LoadAsync<Texture2D>(path));
    }

    /// <summary>
    /// EnsureLanguage in bounded steps for FrontRoomsPhoneView.WarmStatics (关卡设计's ask, 2026-12-05 13:0x: the Space frame's
    /// last phone costs into the title, a step a frame under its 3 ms): the VISITOR face; the icons; for ja, ko, zh-Hans and
    /// zh-Hant the face's three steps (FaceRead: its files' pixels, then the slots' bits in two bands); then EnsureLanguage(code),
    /// which finds them read and records the language. The face is set in one go with its last step, and only while no other
    /// EnsureLanguage changed the faces since this read began (languageEpoch): an overtaken read stops and sets nothing, and a
    /// read dropped part way (WarmStatics disposed) has set nothing either. The face read it began is kept (stepping): the next
    /// LoadCjk of that code finishes it instead of reading the files again (land_warmstatics' check, 2026-12-05).
    /// </summary>
    internal sealed class LanguageRead
    {
        readonly string code;
        readonly int epoch;
        int step;
        bool finished;
        FaceRead face;

        public LanguageRead(string code)
        {
            this.code = string.IsNullOrEmpty(code) ? "en" : code;
            epoch = languageEpoch;
        }

        /// <summary>One bounded step; false when none is left (the language loaded, by this read or by another, or this read
        /// overtaken).</summary>
        public bool Step()
        {
            if (finished) return false;
            if (code == LoadedLanguage || languageEpoch != epoch)
            {
                finished = true;
                return false;
            }
            switch (step++)
            {
                case 0:
                    LoadVisitor();
                    return true;
                case 1:
                    LoadIcons();
                    if (FrontRoomsPhoneCanvas.IsCjk(code) && cjkCode != code)
                    {
                        face = stepping = new FaceRead(code);
                        return true;
                    }
                    break;
                default:
                    bool more;
                    try
                    {
                        more = face.Step();
                    }
                    catch
                    {
                        face.Commit();   // as LoadCjk: a face whose read throws is remembered, the language not recorded
                        finished = true;
                        throw;
                    }
                    if (more) return true;
                    face.Commit();
                    break;
            }
            EnsureLanguage(code);   // the faces are read: it records the language (Latin: drops a CJK face)
            finished = true;
            return true;
        }
    }

    // ------------------------------------------------------------------ the type's reads (FrontRoomsPhoneCanvas.Type.cs)
    /// <summary>The VISITOR face is loaded (on first use; false when its files are missing or unreadable: Latin text
    /// then keeps its widths and draws no ink).</summary>
    internal static bool VisitorReady()
    {
        return LoadVisitor();
    }

    /// <summary>The phone-only soft hyphens (PHONE_SCREEN_SPEC 3.4 "Long words"; Resources/Phone/PhoneHyphens.txt, 叙事设计's
    /// list from 97 section 3.5): the file's text for FrontRoomsPhoneCanvas.LoadHyphens, which asks once, at the first
    /// wrap. Null, with one warning, when the file is missing: no word is marked then, and a long word breaks before its
    /// line's last column as before. The asset is unloaded at once.</summary>
    internal static string HyphensText()
    {
        var asset = Resources.Load<TextAsset>(HyphensPath);
        if (asset == null)
        {
            Warn(HyphensPath, ".txt is missing: no long word takes a soft hyphen.");
            return null;
        }
        var text = asset.text;
        Resources.UnloadAsset(asset);
        return text;
    }

    /// <summary>The VISITOR slot that draws c: its own; U+00A0's is the space's (decision 14: no face has U+00A0, D38); a
    /// character the face lacks draws the fallback '?' (lcd_render Canvas.text: F.glyph(ch) or F.glyph('?')). -1 when the
    /// face is not loaded.</summary>
    internal static int VisitorSlot(char c)
    {
        if (visitorBits == null) return -1;
        if (c == NoBreakSpace) c = ' ';
        int slot;
        return visitorSlots.TryGetValue(c, out slot) ? slot : visitorFallback;
    }

    /// <summary>One drawn row (0-10) of a VISITOR slot: bit c = column c (0-5).</summary>
    internal static int VisitorRow(int slot, int row)
    {
        if (visitorBits == null || slot < 0 || row < 0 || row >= VisitorRows) return 0;
        var i = slot * VisitorRows + row;
        return i < visitorBits.Length ? visitorBits[i] : 0;
    }

    /// <summary>This language's CJK face is the one loaded and usable (EnsureLanguage(code) loads it).</summary>
    internal static bool CjkReady(string code)
    {
        return cjkBits != null && cjkCode == code;
    }

    /// <summary>The slot that draws c in the loaded CJK face (a wide glyph's left slot: its right half is slot + 1) and
    /// whether it is wide. Widths come from the face's half and wide lists, never from Unicode ranges (spec section 10.2,
    /// D35), so a Latin character on a CJK screen is the face's half one. U+00A0 draws as the space (decision 14); a
    /// character the face lacks draws the half list's '?' (decision 14, N18; the reference fell back to Unifont). -1 when
    /// nothing can draw it.</summary>
    internal static int CjkSlot(char c, out bool wide)
    {
        wide = false;
        if (cjkBits == null) return -1;
        if (c == NoBreakSpace) c = ' ';
        int slot;
        if (cjkWide.TryGetValue(c, out slot))
        {
            wide = true;
            return slot;
        }
        return cjkHalf.TryGetValue(c, out slot) ? slot : cjkFallback;
    }

    /// <summary>One row (0-15) of a CJK slot: bit c = column c (0-7).</summary>
    internal static int CjkRow(int slot, int row)
    {
        if (cjkBits == null || slot < 0 || row < 0 || row >= SlotH) return 0;
        var i = slot * SlotH + row;
        return i < cjkBits.Length ? cjkBits[i] : 0;
    }

    // ------------------------------------------------------------------ loading
    static bool LoadVisitor()
    {
        if (visitorTried) return visitorBits != null;
        visitorTried = true;
        var json = Resources.Load<TextAsset>(VisitorPath);   // typed: the JSON and its PNG share one path (J13)
        var tex = Resources.Load<Texture2D>(VisitorPath);
        try
        {
            if (json == null || tex == null)
            {
                Warn(VisitorPath, " is missing (.json and .png from the phone screen package): Latin text keeps its widths and draws no ink.");
                return false;
            }
            var root = FrontRoomsPhoneJson.Parse(json.text);
            var chars = FrontRoomsPhoneJson.Str(root, "chars", "");
            var advance = (int)FrontRoomsPhoneJson.Num(root, "advance", -1);
            var line = (int)FrontRoomsPhoneJson.Num(root, "line", -1);
            var perRow = (int)FrontRoomsPhoneJson.Num(root, "columns", -1);
            if (root == null || chars.Length == 0 || advance != VisitorAdvance || line != VisitorLine || perRow <= 0)
            {
                Warn(VisitorPath, ".json is not the 6 x 12 VISITOR face (advance " + advance + ", line " + line + ", columns "
                    + perRow + ", " + chars.Length + " chars): Latin text draws no ink.");
                return false;
            }
            var w = perRow * advance;
            var h = (chars.Length + perRow - 1) / perRow * line;
            Color32[] px;
            bool alpha;
            if (!Pixels(tex, w, h, VisitorPath, out px, out alpha)) return false;
            var bits = new byte[chars.Length * VisitorRows];
            for (var k = 0; k < chars.Length; k++)
            {
                var cx = k % perRow * advance;
                var cy = k / perRow * line;
                for (var r = 0; r < VisitorRows; r++)
                {
                    var b = 0;
                    for (var c = 0; c < VisitorCols; c++)
                        if (Ink(px, w, h, cx + c, cy + r, alpha)) b |= 1 << c;
                    bits[k * VisitorRows + r] = (byte)b;
                }
            }
            visitorSlots.Clear();
            for (var k = 0; k < chars.Length; k++)
                if (!visitorSlots.ContainsKey(chars[k])) visitorSlots.Add(chars[k], k);
            var fallback = FrontRoomsPhoneJson.Str(root, "fallback", "?");
            int slot;
            if (!(fallback.Length > 0 && visitorSlots.TryGetValue(fallback[0], out slot)) && !visitorSlots.TryGetValue('?', out slot))
                slot = -1;
            visitorFallback = slot;
            visitorBits = bits;
            return true;
        }
        finally
        {
            if (json != null) Resources.UnloadAsset(json);
            if (tex != null) Resources.UnloadAsset(tex);
        }
    }

    static bool LoadCjk(string code)
    {
        if (cjkCode == code) return cjkBits != null;
        // FaceRead's three steps at once (LanguageRead takes them a frame apart, so the face is the same either way); a read of
        // this code that LanguageRead stepped part way is finished, not begun again.
        var face = stepping != null && stepping.Code == code ? stepping : new FaceRead(code);
        stepping = null;
        try
        {
            while (face.Step()) { }
        }
        catch
        {
            face.Commit();   // as before: a face whose read throws is remembered and not looked for again
            throw;
        }
        return face.Commit();
    }

    // A 16-dot face's read in three bounded steps (LoadCjk runs them at once, LanguageRead a frame apart): its JSON and its
    // atlas's pixels, both assets unloaded in that step; then the slots' bits in two bands. Commit sets the face, or its
    // failure (remembered: a missing face is not looked for again until the language changes), in one go.
    sealed class FaceRead
    {
        readonly string code, path;
        string half, wide;
        int firstWide, slots, w, h, perRow, done, step;
        Color32[] px;
        bool alpha, ok;
        byte[] bits;

        internal string Code => code;

        public FaceRead(string code)
        {
            this.code = code;
            path = FacesFolder + code;
        }

        /// <summary>One step; true while more remain.</summary>
        public bool Step()
        {
            if (step++ == 0) return Read();
            ReadSlots(step == 2 ? slots / 2 : slots);
            if (done < slots) return true;
            ok = true;
            px = null;
            return false;
        }

        /// <summary>The face read, or its failure, becomes the loaded one. True when it can draw.</summary>
        public bool Commit()
        {
            if (stepping != null && stepping.Code == code) stepping = null;   // this read, or another of the same face, is done
            DropCjk();
            cjkCode = code;   // remembered on failure too: a missing face is not looked for again until the language changes
            languageEpoch++;
            if (!ok) return false;
            for (var i = 0; i < half.Length; i++)
                if (!cjkHalf.ContainsKey(half[i])) cjkHalf.Add(half[i], i);
            for (var i = 0; i < wide.Length; i++)
                if (!cjkWide.ContainsKey(wide[i])) cjkWide.Add(wide[i], firstWide + 2 * i);
            int slot;
            cjkFallback = cjkHalf.TryGetValue('?', out slot) ? slot : -1;
            cjkBits = bits;
            return true;
        }

        bool Read()
        {
            var json = Resources.Load<TextAsset>(path);
            var tex = Resources.Load<Texture2D>(path);
            try
            {
                if (json == null || tex == null)
                {
                    Warn(path, " is missing (.json and .png from the phone screen package): " + code
                        + " text keeps its widths and draws no ink.");
                    return false;
                }
                var root = FrontRoomsPhoneJson.Parse(json.text);
                half = FrontRoomsPhoneJson.Str(root, "half");
                wide = FrontRoomsPhoneJson.Str(root, "wide");
                var slotW = (int)FrontRoomsPhoneJson.Num(root, "slotW", -1);
                var slotH = (int)FrontRoomsPhoneJson.Num(root, "slotH", -1);
                perRow = (int)FrontRoomsPhoneJson.Num(root, "perRow", -1);
                if (root == null || half == null || wide == null || slotW != SlotW || slotH != SlotH || perRow <= 0)
                {
                    Warn(path, ".json is not a 16-dot face (slots " + slotW + " x " + slotH + ", perRow " + perRow
                        + (half == null || wide == null ? ", no half or wide list" : "") + "): " + code + " text draws no ink.");
                    return false;
                }
                // Faces/*.json note (and FrontRoomsTerminalFace's scheme, spec 10.2): the half list takes slots 0, 1, 2 ...;
                // the wide list starts at the next even slot, two slots each, the left half on the even one.
                firstWide = half.Length + (half.Length & 1);
                slots = firstWide + 2 * wide.Length;
                w = perRow * SlotW;
                h = (slots + perRow - 1) / perRow * SlotH;
                if (!Pixels(tex, w, h, path, out px, out alpha)) return false;
                bits = new byte[slots * SlotH];
                return true;
            }
            finally
            {
                if (json != null) Resources.UnloadAsset(json);
                if (tex != null) Resources.UnloadAsset(tex);
            }
        }

        // The slots from the last band's end up to (not including) slot `to`: per slot 16 rows, bit c = column c. Locals in the
        // loop, as LoadCjk's were (fields read again at every byte stored cost several times the loop).
        void ReadSlots(int to)
        {
            Color32[] p = px;
            byte[] into = bits;
            int aw = w, ah = h, row = perRow;
            var a = alpha;
            for (var k = done; k < to; k++)
            {
                var cx = k % row * SlotW;
                var cy = k / row * SlotH;
                for (var r = 0; r < SlotH; r++)
                {
                    var b = 0;
                    for (var c = 0; c < SlotW; c++)
                        if (Ink(p, aw, ah, cx + c, cy + r, a)) b |= 1 << c;
                    into[k * SlotH + r] = (byte)b;
                }
            }
            if (to > done) done = to;
        }
    }

    static void DropCjk()
    {
        cjkCode = null;
        cjkBits = null;
        cjkHalf.Clear();
        cjkWide.Clear();
        cjkFallback = -1;
    }

    static bool LoadIcons()
    {
        if (iconsTried) return icons.Count > 0;
        iconsTried = true;
        var json = Resources.Load<TextAsset>(IconsPath);
        var tex = Resources.Load<Texture2D>(IconsPath);
        try
        {
            if (json == null || tex == null)
            {
                Warn(IconsPath, " is missing (.json and .png from the phone screen package): the screen draws no icons.");
                return false;
            }
            var map = FrontRoomsPhoneJson.Obj(FrontRoomsPhoneJson.Parse(json.text), "icons");
            if (map == null)
            {
                Warn(IconsPath, ".json has no \"icons\" map: the screen draws no icons.");
                return false;
            }
            Color32[] px;
            bool alpha;
            if (!Pixels(tex, IconsW, IconsH, IconsPath, out px, out alpha)) return false;
            foreach (var kv in map)
            {
                var r = FrontRoomsPhoneJson.Ints(kv.Value);   // [x, y, w, h] in atlas px = dots, top-down
                if (r == null || r.Length != 4 || r[0] < 0 || r[1] < 0 || r[2] <= 0 || r[3] <= 0
                    || r[0] + r[2] > IconsW || r[1] + r[3] > IconsH)
                {
                    Warn(IconsPath + "#" + kv.Key, ": its rect is not [x, y, w, h] inside the atlas; the icon is not drawn.");
                    continue;
                }
                var b = new FrontRoomsPhoneBits(r[2], r[3]);
                for (var y = 0; y < r[3]; y++)
                    for (var x = 0; x < r[2]; x++)
                        b[x, y] = Ink(px, IconsW, IconsH, r[0] + x, r[1] + y, alpha);
                icons[kv.Key] = b;
            }
            return icons.Count > 0;
        }
        finally
        {
            if (json != null) Resources.UnloadAsset(json);
            if (tex != null) Resources.UnloadAsset(tex);
        }
    }

    // The atlas's pixels, bottom row first, once its size and readability are right (TerminalFace's check: a resampled,
    // compressed or unreadable import would draw wrong dots, so it draws none and says so).
    static bool Pixels(Texture2D tex, int w, int h, string path, out Color32[] px, out bool alpha)
    {
        px = null;
        alpha = false;
        if (tex.width != w || tex.height != h || !tex.isReadable)
        {
            Warn(path, ".png needs a readable " + w + " x " + h + " atlas (got " + tex.width + " x " + tex.height
                + (tex.isReadable ? "" : ", not readable") + "; import it as the package's meta does: Read/Write on, Non-Power of 2"
                + " None, uncompressed, no mips): it is not drawn.");
            return false;
        }
        try
        {
            px = tex.GetPixels32();
        }
        catch (Exception e)
        {
            Warn(path, ".png cannot be read (" + tex.format + ": " + e.Message + "): it is not drawn.");
            return false;
        }
        if (px == null || px.Length != w * h)
        {
            Warn(path, ".png gave " + (px == null ? 0 : px.Length) + " pixels for " + w + " x " + h + ": it is not drawn.");
            return false;
        }
        // An Alpha8 import (Single Channel, Alpha) carries the grey in alpha and reads 255 in red (J25).
        alpha = tex.format == TextureFormat.Alpha8;
#if UNITY_EDITOR
        // N76: which format Unity gives these 8-bit grey PNGs (RGB24 expected, R8 possible), once a file per session.
        if (logged.Add(path)) Debug.Log("[FrontRoomsPhoneAssets] Resources/" + path + ": " + w + " x " + h + ", " + tex.format + ".");
#endif
        return true;
    }

    static bool Ink(Color32[] px, int w, int h, int x, int yTop, bool alpha)
    {
        var p = px[(h - 1 - yTop) * w + x];
        return (alpha ? p.a : p.r) > 127;
    }

    static void Warn(string path, string what)
    {
        if (!warned.Add(path)) return;
        Debug.LogWarning("[FrontRoomsPhoneAssets] Resources/" + path + what);
    }

    // Enter Play Mode without a domain reload keeps statics: start each run from nothing, as FrontRoomsTerminalFace does.
    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.SubsystemRegistration)]
    static void ResetStatics()
    {
        LoadedLanguage = "";
        lastOk = false;
        languageEpoch++;
        stepping = null;
        visitorTried = false;
        visitorBits = null;
        visitorSlots.Clear();
        visitorFallback = -1;
        DropCjk();
        iconsTried = false;
        icons.Clear();
        FrontRoomsPhoneCanvas.ForgetHyphens();
        warned.Clear();
#if UNITY_EDITOR
        logged.Clear();
#endif
    }
}
