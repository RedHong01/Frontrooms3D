using System;
using System.Collections.Generic;
using Unity.Collections;
using Unity.Profiling;
using UnityEngine;

/// <summary>
/// Stairwell A (game visual line, C22 look A): the engraved two-ply plates of the information-design line's stair set (SPEC v1.2,
/// ~/FrontRoomsVisualWork/info_type/stair_signs), as textures for the plate meshes.
/// - Fixed plates (stair_letter_A, far_door, not_an_exit) come from their art as it is.
/// - Plates with per-floor slots (rt_exit_door: ON LEVEL {to}; rt_id: {floor}, LEVELS {from} TO {to}) are baked here
///   once per stair k (k = the floor - 1 the stair leaves; token(0) = 0, token(k) = Bk), from glyph sprites laid out
///   exactly as CoreText lays the runs out in the information-design line's generator (advances, pair kerning, tracking; the ink box centred
///   on the slot's centre_x; glyph origins on quarter pixels, floored, as CoreGraphics places them). The bake was
///   checked against the information-design line's out_ref plates for stairs 0-10: albedo within 1/255, mask within 1/255, height within 3/255
///   (stairwell/70_production_a.md, 10-22). Letters take the slot's core colour (albedo), the engraved value (height 123,
///   the art's own) blurred 0.75 px, and the mask.
/// - Every plate's normal map (from the height: 255 = 3.2 mm, SPEC section 5) and its mask map (FrontRooms/Surface _MaskMap:
///   R smoothness 0.55 face / 0.25 engraved, G cavity) are made here too, so fixed and baked plates shade alike.
/// Textures are reference counted per plate and k (Acquire / Release); the last Release destroys them. The reduced
/// Plates are composed at the art's 4 px/mm (so the bake still matches the out_ref gate) and uploaded box-filtered:
/// desktop at 2 px/mm (a 12 x 14 in ID sign is 610 x 712 px, about 3.5 times what the screen shows of it at 1.2 m),
/// the reduced tier (phones, WebGL) at 1 px/mm. At 4 px/mm the six plate sets of one stair took ~86 MB of RGBA32
/// with mips (two stairwells live at once on floors 2 and up: ~150 MB); at 2 px/mm ~21 MB a stair, 1 px/mm ~5 MB.
/// World text follows the language (2026-11-03, FrontRoomsWorldText): the plate art and the glyph atlases are read on the CPU,
/// so their copies in the game's language are loaded here (FrontRoomsWorldText.OwnPath / Text: own copies, any size, with
/// the slot's own glyph layout json), and every live plate is baked again when the language changes, into the same material.
///
/// The bake behind the running title (structures_assets/stair_title/design.md, 2026-12-05; the probes' ~213 MB of garbage and
/// ~0.7 s of main thread in four title frames were these six bakes): the same pixel statements as before, run in row slices by
/// FrontRoomsStairWork (a budget a frame), with no managed garbage. The art is read in place (Texture2D.GetPixelData, a row at a time
/// into pooled rows; a format the reader does not know falls back to GetPixels32, warned), loaded asynchronously, kept across the
/// bakes that need it and unloaded once the queue is idle. Two pure per-pixel functions become tables made by their own statements
/// (the mask: 256 entries; the normal: a memo on the integer height differences); the coverage and its blur run only on the text's
/// box, in the same scatter order. Every float expression keeps its text and operand types, so each plate is byte for byte the
/// old one (the old code stays as Reference, for the tools' comparison: BakeReferenceForTools). Outside the title Acquire still
/// returns a complete set (finished at once); behind it (FrontRoomsStairWork.Deferring) it returns at once and the set is Ready later.
/// </summary>
public static class FrontRoomsStairSigns
{
    static FrontRoomsStairSigns() => FrontRoomsWorldText.Applied += Relocalize;

    public const string Folder = "Print/Stair/";
    /// <summary>The art's height scale: 255 = 3.2 mm off the surface (SPEC section 5).</summary>
    public const float HeightRangeMM = 3.2f;
    /// <summary>The engraved floor and the face as the art draws them (measured on out_ref: 123 and 128).</summary>
    const float EngravedValue = 123f, FaceValue = 128f;
    const float HeightBlurPx = .75f;
    public const float SmoothFace = .55f, SmoothEngraved = .25f;

    public static string Token(int k) => k <= 0 ? "0" : "B" + k;

    /// <summary>The plate kinds of the set (SPEC section 0).</summary>
    public enum Plate { ExitDoor, IdSign, IdSignFar, FarDoor, NotAnExit, LetterA }

    public sealed class PlateSet
    {
        public Plate plate;
        public int k;
        public Texture2D albedo, normal, mask;
        /// <summary>The plate's FrontRooms/Surface material (mesh UVs in metres, _TileSize = size), owned by the set.</summary>
        public Material material;
        /// <summary>The plate's size in metres (SPEC section 0).</summary>
        public Vector2 size;
        public int refs;
        public string text;
        public bool Alive => albedo != null && normal != null && mask != null;
        /// <summary>Its textures are made, applied and in its material. A set from Prebake, or one acquired behind the title, is
        /// not ready until its bake ends; one from Acquire outside the title always is.</summary>
        public bool Ready { get; internal set; }
        /// <summary>Its bake ended without textures (art or glyphs missing or unreadable, logged): nothing will draw it.</summary>
        public bool Failed { get; internal set; }
        internal PlateJob job;
        internal bool dead, attached;
    }

    static readonly Dictionary<long, PlateSet> live = new Dictionary<long, PlateSet>();

    /// <summary>Live plate sets and the textures they hold (the leak check reads these).</summary>
    public static int LiveSets => live.Count;
    public static int LiveTextures { get { var n = 0; foreach (var s in live.Values) n += (s.albedo != null ? 1 : 0) + (s.normal != null ? 1 : 0) + (s.mask != null ? 1 : 0); return n; } }
    public static int LiveRefs { get { var n = 0; foreach (var s in live.Values) n += s.refs; return n; } }
    /// <summary>Bakes queued or part way (FrontRoomsStairWork.Pending counts them with the dress pieces).</summary>
    public static int BakesPending => jobs.Count;

    /// <summary>The reduced upload (1 px/mm): phones and WebGL. Tools may force it.</summary>
    public static bool Reduced => FrontRoomsStairwellDresser.ReducedTier;

    static long Key(Plate p, int k) => ((long)p << 32) | (uint)(HasSlots(p) ? Mathf.Max(0, k) : 0);
    static bool HasSlots(Plate p) => p == Plate.ExitDoor || p == Plate.IdSign || p == Plate.IdSignFar;

    /// <summary>The plate hangs inside the stairwell (its material takes only the stair's own lights): all but NOT AN
    /// EXIT (the far door's corridor face) and the STAIR A letter (the EXIT door's maze face).</summary>
    public static bool Inside(Plate p) => p != Plate.NotAnExit && p != Plate.LetterA;

    static string ArtName(Plate p)
    {
        switch (p)
        {
            case Plate.ExitDoor: return "rt_exit_door";
            case Plate.IdSign:
            case Plate.IdSignFar: return "rt_id";
            case Plate.FarDoor: return "far_door";
            case Plate.NotAnExit: return "not_an_exit";
            default: return "stair_letter_A";
        }
    }

    /// <summary>The plate's size in metres (SPEC section 0: 11 x 5 in, 12 x 14 in, 12 x 3 in, 6 x 6 in).</summary>
    public static Vector2 SizeOf(Plate p)
    {
        const float In = .0254f;
        switch (p)
        {
            case Plate.ExitDoor:
            case Plate.FarDoor: return new Vector2(11f * In, 5f * In);
            case Plate.IdSign:
            case Plate.IdSignFar: return new Vector2(12f * In, 14f * In);
            case Plate.NotAnExit: return new Vector2(12f * In, 3f * In);
            default: return new Vector2(6f * In, 6f * In);
        }
    }

    static readonly string[] ExitSlots = { "exit_door_to" }, IdSlots = { "id_floor", "id_terminus" };

    // ---------------------------------------------------------------- acquire, prebake, release

    /// <summary>
    /// The plate's textures for stair k (ignored for fixed plates); Release when done. Outside the title the set is complete when
    /// this returns (baked now if it was not ready). Behind the title (FrontRoomsStairWork.Deferring) it returns at once with its
    /// material and text, and its textures follow (Ready) before the slot is complete (FrontRoomsStairWork.Pending).
    /// </summary>
    public static PlateSet Acquire(Plate p, int k) => Get(p, k, true);

    /// <summary>
    /// The same set, baked over the following frames (FrontRoomsStairWork's budget) and never finished at once in play: for plates
    /// nobody draws yet (a floor's plates ahead of its EXIT, the walkable shell's, hung when Ready). Edit mode bakes at once. The
    /// caller holds the reference (Release when done).
    /// </summary>
    public static PlateSet Prebake(Plate p, int k) => Get(p, k, false);

    /// <summary>Finish a set's bake now if it is not ready (tools; a set about to be drawn).</summary>
    public static void Finish(PlateSet set)
    {
        if (set != null && !set.Ready && set.job != null) PlateJob.FinishJob(set.job);
    }

    static PlateSet Get(Plate p, int k, bool attach)
    {
        var key = Key(p, k);
        var now = !Application.isPlaying || (attach && !FrontRoomsStairWork.Deferring);
        if (live.TryGetValue(key, out var set) && Usable(set))
        {
            if (now && !set.Ready)
            {
                Finish(set);
                if (!set.Ready) return null;
            }
            set.refs++;
            if (attach) set.attached = true;
            return set;
        }
        set = new PlateSet { plate = p, k = HasSlots(p) ? Mathf.Max(0, k) : 0, size = SizeOf(p) };
        var job = new PlateJob(set);
        if (!job.Layout()) return null;
        set.text = job.text;
        set.material = FrontRoomsStairKit.PlateMaterial(set, Inside(p));
        set.job = job;
        set.refs = 1;
        set.attached = attach;
        live[key] = set;
        job.Start(!now);
        if (now)
        {
            Finish(set);
            if (!set.Ready)
            {
                Drop(set);
                return null;
            }
        }
        else FrontRoomsStairWork.Enqueue(job);
        return set;
    }

    static bool Usable(PlateSet s) => !s.dead && !s.Failed && (s.Ready ? s.Alive : s.job != null);

    public static void Release(PlateSet set)
    {
        if (set == null) return;
        set.refs--;
        if (set.refs > 0) return;
        var key = Key(set.plate, set.k);
        if (live.TryGetValue(key, out var s) && s == set) live.Remove(key);
        // a bake part way stops here; what it made goes with it
        if (set.job != null) set.job.Cancel();
        Kill(set.albedo);
        Kill(set.normal);
        Kill(set.mask);
        Kill(set.material);
        set.albedo = set.normal = set.mask = null;
        set.material = null;
    }

    // A set whose bake failed while its caller waited: the old Acquire returned no set then (nothing was kept).
    static void Drop(PlateSet set)
    {
        var key = Key(set.plate, set.k);
        if (live.TryGetValue(key, out var s) && s == set) live.Remove(key);
        if (set.job != null) set.job.Cancel();
        set.dead = true;
        set.refs = 0;
        Kill(set.albedo);
        Kill(set.normal);
        Kill(set.mask);
        Kill(set.material);
        set.albedo = set.normal = set.mask = null;
        set.material = null;
    }

    static void Kill(UnityEngine.Object o)
    {
        if (o == null) return;
        if (Application.isPlaying) UnityEngine.Object.Destroy(o); else UnityEngine.Object.DestroyImmediate(o);
    }

    // ---------------------------------------------------------------- the layouts (glyph slots)

    [Serializable] sealed class GlyphFace { public string face; public float em_mm, track_mm; public string chars; public float[] advance_mm, ink_mm, kern_mm; public string[] kern_pairs; }
    [Serializable] sealed class GlyphSprite { public string face, ch; public int phase, x, y, w, h, left, bottom; }
    [Serializable] sealed class GlyphSlot
    {
        public string slot, plate, template, colour;
        public float cap_mm, tracking_em, baseline_mm_from_bottom, centre_x_mm, measure_mm, px_per_mm_x, px_per_mm_y, y_phase_px;
        public int phases, atlas_w, atlas_h;
        public GlyphFace[] faces;
        public GlyphSprite[] sprites;
    }

    // One slot's layout in the applied language; the atlas bytes once copied (kept for the session, as before: the bytes are kept,
    // the texture is not). Sprites are found by (face, char, phase) as an integer key: one-to-one with the old "face|ch|phase"
    // string key for every layout (each sprite's ch is one char, no face name holds a '|').
    sealed class SlotData
    {
        public string name;
        public GlyphSlot j;
        public byte[] atlas;
        public readonly Dictionary<string, int> faces = new Dictionary<string, int>(StringComparer.Ordinal);
        public readonly Dictionary<long, GlyphSprite> sprites = new Dictionary<long, GlyphSprite>();

        public static long SpriteKey(int face, char ch, int phase) => ((long)face << 48) | ((long)ch << 32) | (uint)phase;
    }

    static readonly Dictionary<string, SlotData> slotCache = new Dictionary<string, SlotData>(StringComparer.Ordinal);

    // The layout only (a small text asset, loaded at the first Acquire of a slot plate: behind the title that is inside MapPrebuilt,
    // before the async preloads start). The atlas texture is a source of the bakes that need it (PlateJob, phase Atlas).
    static SlotData LoadSlotLayout(string name)
    {
        if (slotCache.TryGetValue(name, out var d)) return d;
        var json = FrontRoomsWorldText.Text(Folder + name + "_glyphs");
        if (json == null) { Debug.LogWarning("[StairSigns] glyphs for slot " + name + " are missing"); return null; }
        d = new SlotData { name = name, j = JsonUtility.FromJson<GlyphSlot>(json.text) };
        if (d.j == null || d.j.faces == null || d.j.sprites == null) { Debug.LogWarning("[StairSigns] glyphs for slot " + name + " are missing"); return null; }
        foreach (var f in d.j.faces)
            if (f != null && f.face != null && !d.faces.ContainsKey(f.face)) d.faces[f.face] = d.faces.Count;
        foreach (var s in d.j.sprites)
        {
            if (s == null || s.ch == null || s.ch.Length != 1 || s.face == null || !d.faces.TryGetValue(s.face, out var face)) continue;
            d.sprites[SlotData.SpriteKey(face, s.ch[0], s.phase)] = s;
        }
        slotCache[name] = d;
        return d;
    }

    // {floor} is the landing's token: the upper one (k) on the exit landing, the lower one (k + 1) on the far landing.
    static string Fill(string template, int k, bool far) => template.Replace("{to}", Token(k + 1)).Replace("{from}", Token(k)).Replace("{floor}", Token(far ? k + 1 : k));

    // One run laid out in a face: the pens (mm), the width without the trailing tracking, and the ink box (mm). The kerning pair is
    // tested char by char (equal exactly when the old two-char Substring was).
    static bool Layout(GlyphFace f, string text, float[] pens, out float width, out float x0, out float x1)
    {
        width = 0f; x0 = float.PositiveInfinity; x1 = float.NegativeInfinity;
        var pen = 0f;
        for (var i = 0; i < text.Length; i++)
        {
            var c = f.chars.IndexOf(text[i]);
            if (c < 0) return false;
            pens[i] = pen;
            var kern = 0f;
            if (i + 1 < text.Length)
            {
                for (var p = 0; p < f.kern_pairs.Length; p++)
                {
                    var pair = f.kern_pairs[p];
                    if (pair != null && pair.Length == 2 && pair[0] == text[i] && pair[1] == text[i + 1]) { kern = f.kern_mm[p]; break; }
                }
            }
            var bx0 = f.ink_mm[c * 4];
            var bx1 = f.ink_mm[c * 4 + 2];
            if (bx1 > bx0)
            {
                x0 = Mathf.Min(x0, pen + bx0);
                x1 = Mathf.Max(x1, pen + bx1);
            }
            pen += f.advance_mm[c] + f.track_mm + kern;
        }
        width = pen - f.track_mm;
        return true;
    }

    static float[] pensScratch = new float[64];
    static readonly List<string> runsScratch = new List<string>();

    // A glyph of a slot's run placed on the plate: its sprite in the slot's atlas, its bottom-left pixel (y up).
    struct Glyph
    {
        public SlotData s;
        public GlyphSprite sp;
        public int bx, by;
    }

    /// <summary>The slot's run for stair k laid out into glyphs (the old AddSlot's statements up to its blit); the run, or null.</summary>
    static string AddSlotLayout(SlotData s, int k, bool far, List<Glyph> glyphs)
    {
        var j = s.j;
        var text = Fill(j.template, k, far);
        if (pensScratch.Length < text.Length) pensScratch = new float[Mathf.Max(text.Length, pensScratch.Length * 2)];
        var pens = pensScratch;
        GlyphFace face = null;
        float width = 0f, x0 = 0f, x1 = 0f;
        foreach (var f in j.faces)
        {
            if (!Layout(f, text, pens, out width, out x0, out x1)) continue;
            face = f;
            // Bold first; the condensed fallback when the run is wider than the measure (SPEC v1.2 section 6).
            if (width <= j.measure_mm) break;
        }
        if (face == null) { Debug.LogWarning("[StairSigns] no face sets '" + text + "'"); return null; }
        var xl = j.centre_x_mm - (x0 + (x1 - x0) * .5f);
        var iy = Mathf.FloorToInt(j.baseline_mm_from_bottom * j.px_per_mm_y);
        var faceId = 0;
        var known = face.face != null && s.faces.TryGetValue(face.face, out faceId);
        for (var i = 0; i < text.Length; i++)
        {
            if (text[i] == ' ') continue;
            var X = (double)(xl + pens[i]) * j.px_per_mm_x;
            var ix = (int)Math.Floor(X);
            var q = (int)Math.Floor((X - ix) * j.phases);
            if (q >= j.phases) { ix++; q = 0; }
            if (!known || !s.sprites.TryGetValue(SlotData.SpriteKey(faceId, text[i], q), out var sp)) continue;
            var bx = ix + sp.left;
            var by = iy + sp.bottom;
            glyphs.Add(new Glyph { s = s, sp = sp, bx = bx, by = by });
        }
        return text;
    }

    static Color32 Hex(string h)
    {
        ColorUtility.TryParseHtmlString(h, out var c);
        return c;
    }

    // ---------------------------------------------------------------- sources (the art and the glyph atlases)

    // One texture the bakes read, by its resolved Resources path (the language's own copy when listed): loaded asynchronously for a
    // spread bake (synchronously when a bake must finish now), counted by the bakes that need it, unloaded once the queue is idle.
    sealed class Src
    {
        public string path, basePath, current;
        public ResourceRequest request;
        public Texture2D tex;
        public int users;
        public bool failed, moded;
        // how rows are read: bytes per pixel and the red byte (stride 0: the GetPixels32 copy below, for a format the reader does not know)
        public int stride, offset;
        public Color32[] pixels;
    }

    static readonly Dictionary<string, Src> sources = new Dictionary<string, Src>(StringComparer.Ordinal);
    static readonly List<string> pathScratch = new List<string>();
    static readonly HashSet<string> warned = new HashSet<string>(StringComparer.Ordinal);
    static readonly List<int> formatsLogged = new List<int>();

    static Src Use(string basePath, bool async)
    {
        var path = FrontRoomsWorldText.OwnPath(basePath);
        if (!sources.TryGetValue(path, out var s))
        {
            s = new Src { path = path, basePath = basePath, current = path };
            sources[path] = s;
        }
        s.users++;
        if (async && s.tex == null && s.request == null && !s.failed) Request(s);
        return s;
    }

    static void Unuse(Src s)
    {
        if (s != null && s.users > 0) s.users--;
    }

    static void Request(Src s)
    {
        s.request = Resources.LoadAsync<Texture2D>(s.current);
        if (s.request != null) s.request.priority = 1;
        else s.failed = true;
    }

    // Loaded or failed (an own copy listed but missing falls back to the base, as FrontRoomsWorldText.Texture does).
    static bool Poll(Src s)
    {
        if (s == null || s.tex != null || s.failed) return true;
        if (s.request == null) return false;
        if (!s.request.isDone) return false;
        var t = s.request.asset as Texture2D;
        s.request = null;
        return Took(s, t, true);
    }

    static void LoadNow(Src s)
    {
        if (s == null || s.tex != null || s.failed) return;
        Texture2D t;
        if (s.request != null)
        {
            // the request finishes now (the asset is waited for)
            t = s.request.asset as Texture2D;
            s.request = null;
        }
        else t = Resources.Load<Texture2D>(s.current);
        Took(s, t, false);
    }

    static bool Took(Src s, Texture2D t, bool async)
    {
        if (t != null)
        {
            s.tex = t;
            return true;
        }
        if (s.current != s.basePath)
        {
            var w = "[WorldText] " + s.basePath + " (" + FrontRoomsWorldText.AppliedCode + ") is listed but missing";
            if (warned.Add(w)) Debug.LogWarning(w);
            s.current = s.basePath;
            if (async)
            {
                Request(s);
                return s.failed;
            }
            return Took(s, Resources.Load<Texture2D>(s.current), false);
        }
        s.failed = true;
        return true;
    }

    static bool Usable(Src s) => s != null && s.tex != null && s.tex.isReadable;

    /// <summary>The queue is idle (no bake left): every source nobody needs is unloaded, once (FrontRoomsWorldText.Unload: own copies
    /// and readable bases are never held by a swap). A load nobody waits for any more is unloaded once it lands.</summary>
    internal static void SourcesIdle()
    {
        if (sources.Count == 0 || jobs.Count > 0) return;
        pathScratch.Clear();
        foreach (var pair in sources)
        {
            var s = pair.Value;
            if (s.users > 0 || (s.request != null && !s.request.isDone)) continue;
            pathScratch.Add(pair.Key);
        }
        foreach (var key in pathScratch)
        {
            var s = sources[key];
            sources.Remove(key);
            var t = s.tex != null ? s.tex : s.request != null ? s.request.asset as Texture2D : null;
            s.pixels = null;
            if (t != null) FrontRoomsWorldText.Unload(t);
        }
        pathScratch.Clear();
    }

    // How a source's rows are read: in place for the 8-bit formats whose GetPixels32 is the stored bytes; any other format through
    // the old GetPixels32 call (allocates; warned once per path). Each format met is logged once.
    static void Mode(Src s, bool colour)
    {
        if (s.moded) return;
        s.moded = true;
        var t = s.tex;
        var f = t.format;
        s.stride = 0;
        s.offset = 0;
        if (colour)
        {
            if (f == TextureFormat.RGBA32 || f == TextureFormat.ARGB32 || f == TextureFormat.BGRA32) s.stride = 4;
            else if (f == TextureFormat.RGB24) s.stride = 3;
        }
        else
        {
            switch (f)
            {
                case TextureFormat.R8: s.stride = 1; s.offset = 0; break;
                case TextureFormat.RGB24: s.stride = 3; s.offset = 0; break;
                case TextureFormat.RGBA32: s.stride = 4; s.offset = 0; break;
                case TextureFormat.ARGB32: s.stride = 4; s.offset = 1; break;
                case TextureFormat.BGRA32: s.stride = 4; s.offset = 2; break;
                case TextureFormat.RG16: s.stride = 2; s.offset = 0; break;
            }
        }
        if (s.stride == 0)
        {
            s.pixels = t.GetPixels32();
            var w = "[StairSigns] " + s.current + " is " + f + ": read with GetPixels32 (allocates)";
            if (warned.Add(w)) Debug.LogWarning(w);
        }
        else if (!formatsLogged.Contains((int)f))
        {
            formatsLogged.Add((int)f);
            Debug.Log("[StairSigns] plate sources in " + f + " are read in place (first: " + s.current + ", " + t.width + "x" + t.height + ")");
        }
    }

    // Row y (y up) of a source's red channel into dst[at .. at + W): the bytes GetPixels32()[y * W + x].r gives.
    static void ReadRed(Src s, int y, int W, byte[] dst, int at)
    {
        if (s.stride == 0)
        {
            var px = s.pixels;
            var o = y * W;
            for (var x = 0; x < W; x++) dst[at + x] = px[o + x].r;
            return;
        }
        var data = s.tex.GetPixelData<byte>(0);
        if (s.stride == 1)
        {
            NativeArray<byte>.Copy(data, y * W, dst, at, W);
            return;
        }
        var n = W * s.stride;
        var raw = rawRow;
        NativeArray<byte>.Copy(data, y * n, raw, 0, n);
        for (int x = 0, i = s.offset; x < W; x++, i += s.stride) dst[at + x] = raw[i];
    }

    // Row y of a colour source: the Color32 values GetPixels32 gives.
    static void ReadColour(Src s, int y, int W, Color32[] dst)
    {
        if (s.stride == 0)
        {
            Array.Copy(s.pixels, y * W, dst, 0, W);
            return;
        }
        var f = s.tex.format;
        if (f == TextureFormat.RGBA32)
        {
            NativeArray<Color32>.Copy(s.tex.GetPixelData<Color32>(0), y * W, dst, 0, W);
            return;
        }
        var n = W * s.stride;
        var raw = rawRow;
        NativeArray<byte>.Copy(s.tex.GetPixelData<byte>(0), y * n, raw, 0, n);
        if (f == TextureFormat.ARGB32) for (int x = 0, i = 0; x < W; x++, i += 4) dst[x] = new Color32(raw[i + 1], raw[i + 2], raw[i + 3], raw[i]);
        else if (f == TextureFormat.BGRA32) for (int x = 0, i = 0; x < W; x++, i += 4) dst[x] = new Color32(raw[i + 2], raw[i + 1], raw[i], raw[i + 3]);
        else for (int x = 0, i = 0; x < W; x++, i += 3) dst[x] = new Color32(raw[i], raw[i + 1], raw[i + 2], 255);
    }

    /// <summary>The Resources paths the bakes of floor 1's six plates read, resolved for the applied language, in bake order
    /// (LetterA, ExitDoor, IdSign, IdSignFar, FarDoor, NotAnExit): each plate's art, then its slots' atlases and layouts.</summary>
    internal static IEnumerable<(string path, Type type)> SourcePreloads()
    {
        foreach (var p in PreloadOrder)
        {
            var name = ArtName(p);
            yield return (FrontRoomsWorldText.OwnPath(Folder + name + "_albedo"), typeof(Texture2D));
            yield return (FrontRoomsWorldText.OwnPath(Folder + name + "_height"), typeof(Texture2D));
            yield return (FrontRoomsWorldText.OwnPath(Folder + name + "_mask"), typeof(Texture2D));
            if (!HasSlots(p)) continue;
            foreach (var sn in p == Plate.ExitDoor ? ExitSlots : IdSlots)
            {
                yield return (FrontRoomsWorldText.OwnPath(Folder + sn + "_glyphs"), typeof(Texture2D));
                yield return (FrontRoomsWorldText.TextPath(Folder + sn + "_glyphs"), typeof(TextAsset));
            }
        }
    }

    // rt_id serves IdSign and IdSignFar: listed once.
    static readonly Plate[] PreloadOrder = { Plate.LetterA, Plate.ExitDoor, Plate.IdSign, Plate.FarDoor, Plate.NotAnExit };

    // ---------------------------------------------------------------- the engine's tables and scratch (made once, kept)

    // The blur's kernel: the old statements, once (a pure function of sigma).
    static float[] kernel;
    static int kernelR;
    // FrontRooms/Surface _MaskMap per mask byte: the old statements, once (256 entries, packed r | g << 8 | b << 16 | a << 24).
    static int[] maskLut;
    // The normal per (dxi, dyi), dxi and dyi the integer height differences in -255..255, for the plate's scale: made by the old
    // statements the first time a pair occurs; 0 = not made yet (a packed texel always has a = 255). Cleared when the scale changes.
    static readonly int[] memo = new int[511 * 511];
    static float memoScale = float.NaN;
    // Coverage, the blur's horizontal pass and its result over the text's box (box-local rows), sized once for the largest box.
    static float[] covBuf, tmpBuf, dstBuf;
    // Rows: the art's albedo and mask, a raw source row, the height ring (f + 2 engraved rows), the box filter's sums and the outputs.
    static Color32[] rowA = new Color32[2048], outA = new Color32[1024], outN = new Color32[1024], outM = new Color32[1024];
    static byte[] rowM = new byte[2048], rawRow = new byte[2048 * 4];
    static byte[][] ring;
    static readonly int[] ringTag = new int[6];
    static int[] sumA = new int[1024 * 4], sumN = new int[1024 * 4], sumM = new int[1024 * 4];

    static PlateJob active;
    static readonly List<PlateJob> jobs = new List<PlateJob>();

    static void BlurKernel(float sigma)
    {
        if (kernel != null) return;
        var r = Mathf.CeilToInt(sigma * 3f);
        var k = new float[2 * r + 1];
        var sum = 0f;
        for (var i = -r; i <= r; i++) { k[i + r] = Mathf.Exp(-i * i / (2f * sigma * sigma)); sum += k[i + r]; }
        for (var i = 0; i < k.Length; i++) k[i] /= sum;
        kernelR = r;
        kernel = k;
    }

    static int[] MaskLut()
    {
        if (maskLut != null) return maskLut;
        var lut = new int[256];
        var engraved = SmoothEngraved / SmoothFace;
        for (var i = 0; i < lut.Length; i++)
        {
            var m = (byte)i;
            var e = m / 255f;
            var r = Mathf.Lerp(1f, engraved, e);
            var g = Mathf.Lerp(1f, .82f, e);
            var px = new Color32((byte)Mathf.RoundToInt(r * 255f), (byte)Mathf.RoundToInt(g * 255f), 255, 255);
            lut[i] = px.r | (px.g << 8) | (px.b << 16) | (px.a << 24);
        }
        maskLut = lut;
        return lut;
    }

    // ---------------------------------------------------------------- the bake

    /// <summary>
    /// One plate's bake, in phases cut into units (FrontRoomsStairWork runs units until the frame's budget is spent): Wait (its sources
    /// load), Atlas (a slot's glyph atlas copied once per language, rows), Prepare (sizes, the three textures, the text's box), Clear
    /// (the box's scratch, rows), Glyphs (one glyph's blit into the coverage), BlurH and BlurV (one box row each), Dense (one output row:
    /// the albedo and mask blends, the engraving, the normal and the mask, box-filtered into the three textures' first mip), Apply (one
    /// texture), Finish (the set's textures and material). One bake holds the engine (the shared scratch) from Atlas to Finish.
    /// </summary>
    internal sealed class PlateJob : FrontRoomsStairWork.Item
    {
        enum Phase { Wait, Atlas, Prepare, Clear, Glyphs, BlurH, BlurV, Dense, Apply, Finish, Done }

        static readonly ProfilerMarker[] Markers =
        {
            new ProfilerMarker("FrontRooms.StairSigns.Wait"), new ProfilerMarker("FrontRooms.StairSigns.Atlas"),
            new ProfilerMarker("FrontRooms.StairSigns.Prepare"), new ProfilerMarker("FrontRooms.StairSigns.Clear"),
            new ProfilerMarker("FrontRooms.StairSigns.Glyphs"), new ProfilerMarker("FrontRooms.StairSigns.BlurH"),
            new ProfilerMarker("FrontRooms.StairSigns.BlurV"), new ProfilerMarker("FrontRooms.StairSigns.Dense"),
            new ProfilerMarker("FrontRooms.StairSigns.Apply"), new ProfilerMarker("FrontRooms.StairSigns.Finish"),
        };
        // the next unit's expected time per phase (ms), measured as they run
        static readonly double[] estimate = { .05d, .3d, 1d, .1d, .05d, .05d, .05d, .1d, 2d, .2d, 0d };
        const int AtlasBytesPerUnit = 1 << 18, ClearFloatsPerUnit = 1 << 16;

        readonly PlateSet set;
        readonly Plate plate;
        readonly int k;
        readonly bool far, slots;
        internal bool rebake, sync;
        internal string name, text;
        // the layout
        readonly List<Glyph> glyphs = new List<Glyph>();
        readonly SlotData[] slotData = new SlotData[2];
        int slotCount;
        float slotPx;
        Color32 colour;
        long bound;
        // sources
        Src albedo, height, mask;
        readonly Src[] atlasHeld = new Src[2];
        // the bake
        Phase phase, lastPhase;
        int cursor, atlasSlot, atlasRow;
        byte[] atlasBytes;
        int W, H, w, h, f;
        float pxPerMm, scale;
        bool boxed;
        int bx0, by0, bx1, by1, bw, bh;
        Texture2D ta, tn, tm;

        internal PlateJob(PlateSet set)
        {
            this.set = set;
            plate = set.plate;
            k = set.k;
            far = plate == Plate.IdSignFar;
            slots = HasSlots(plate);
        }

        public override int Remaining => phase == Phase.Done ? 0 : 1;
        public override bool Attached => set != null && set.attached;
        public override double NextUnitMs => estimate[(int)phase];

        public override bool Runnable
        {
            get
            {
                if (phase != Phase.Wait) return true;
                if (active != null && active != this) return false;
                var ready = Poll(albedo) & Poll(height) & Poll(mask);
                for (var i = 0; i < slotCount; i++) ready &= Poll(atlasHeld[i]);
                return ready;
            }
        }

        internal override void Measured(double ms)
        {
            var i = (int)lastPhase;
            estimate[i] = estimate[i] * .8d + ms * .2d;
        }

        public override void Finish() => FinishJob(this);

        public override void Cancel() => End(!rebake && set != null && set.refs > 0 && !set.dead);

        /// <summary>Ended without a result and without marking the set failed (a language change starts it again).</summary>
        internal void Abandon() => End(false);

        internal static void FinishJob(PlateJob job)
        {
            if (job == null || job.phase == Phase.Done) return;
            if (active != null && active != job) RunToEnd(active);
            RunToEnd(job);
        }

        static void RunToEnd(PlateJob job)
        {
            job.sync = true;
            try
            {
                var guard = 0;
                while (!job.Step() && guard++ < 10000000) { }
            }
            catch
            {
                job.Cancel();
                throw;
            }
        }

        /// <summary>The plate's text and its glyphs for stair k (no art read); false when a slot's layout is missing (the old Compose
        /// failed then too). The last slot gives the plate's px/mm and colour, as before.</summary>
        internal bool Layout()
        {
            name = ArtName(plate);
            text = name;
            glyphs.Clear();
            slotCount = 0;
            bound = 0;
            if (!slots) return true;
            runsScratch.Clear();
            foreach (var sn in plate == Plate.ExitDoor ? ExitSlots : IdSlots)
            {
                var s = LoadSlotLayout(sn);
                if (s == null) return false;
                slotData[slotCount++] = s;
                slotPx = s.j.px_per_mm_x;
                colour = Hex(s.j.colour);
                var run = AddSlotLayout(s, k, far, glyphs);
                if (run != null) runsScratch.Add(run);
            }
            text = name + " k" + k + ": " + string.Join(" / ", runsScratch);
            runsScratch.Clear();
            // the box before it is clipped to the plate (the scratch is sized once for the largest of the queued bakes)
            BlurKernel(HeightBlurPx);
            int gx0 = int.MaxValue, gy0 = int.MaxValue, gx1 = int.MinValue, gy1 = int.MinValue;
            foreach (var g in glyphs)
            {
                if (g.sp.w <= 0 || g.sp.h <= 0) continue;
                gx0 = Math.Min(gx0, g.bx);
                gy0 = Math.Min(gy0, g.by);
                gx1 = Math.Max(gx1, g.bx + g.sp.w);
                gy1 = Math.Max(gy1, g.by + g.sp.h);
            }
            if (gx0 < gx1 && gy0 < gy1) bound = (long)(gx1 - gx0 + 2 * kernelR) * (gy1 - gy0 + 2 * kernelR);
            return true;
        }

        /// <summary>Its sources asked for (asynchronously for a spread bake), its users counted; a slot's atlas only while its bytes are
        /// not in the slot cache yet.</summary>
        internal void Start(bool async)
        {
            phase = Phase.Wait;
            sync = !async;
            albedo = Use(Folder + name + "_albedo", async);
            height = Use(Folder + name + "_height", async);
            mask = Use(Folder + name + "_mask", async);
            for (var i = 0; i < slotCount; i++)
                atlasHeld[i] = slotData[i].atlas == null ? Use(Folder + slotData[i].name + "_glyphs", async) : null;
            jobs.Add(this);
        }

        public override bool Step()
        {
            if (phase == Phase.Done) return true;
            lastPhase = phase;
            var marker = Markers[(int)phase];
            marker.Begin();
            try
            {
                switch (phase)
                {
                    case Phase.Wait: StepWait(); break;
                    case Phase.Atlas: StepAtlas(); break;
                    case Phase.Prepare: StepPrepare(); break;
                    case Phase.Clear: StepClear(); break;
                    case Phase.Glyphs: StepGlyph(); break;
                    case Phase.BlurH: StepBlurH(); break;
                    case Phase.BlurV: StepBlurV(); break;
                    case Phase.Dense: StepDense(); break;
                    case Phase.Apply: StepApply(); break;
                    case Phase.Finish: StepFinish(); break;
                }
            }
            finally { marker.End(); }
            return phase == Phase.Done;
        }

        void StepWait()
        {
            if (sync)
            {
                LoadNow(albedo);
                LoadNow(height);
                LoadNow(mask);
                for (var i = 0; i < slotCount; i++) LoadNow(atlasHeld[i]);
            }
            else
            {
                var ready = Poll(albedo) & Poll(height) & Poll(mask);
                for (var i = 0; i < slotCount; i++) ready &= Poll(atlasHeld[i]);
                if (!ready) return;
            }
            if (!Usable(albedo) || !Usable(height) || !Usable(mask))
            {
                Debug.LogWarning("[StairSigns] plate art " + name + " is missing or not readable");
                End(!rebake);
                return;
            }
            if (active != null && active != this) return;
            active = this;
            atlasSlot = 0;
            atlasRow = 0;
            atlasBytes = null;
            phase = slots ? Phase.Atlas : Phase.Prepare;
        }

        // The slots' glyph atlases, copied once per language into the slot cache (the old d.atlas, without the GetPixels32 copy).
        void StepAtlas()
        {
            while (atlasSlot < slotCount && atlasBytes == null && (slotData[atlasSlot].atlas != null || atlasHeld[atlasSlot] == null))
            {
                ReleaseAtlas(atlasSlot);
                atlasSlot++;
            }
            if (atlasSlot >= slotCount)
            {
                phase = Phase.Prepare;
                return;
            }
            var s = slotData[atlasSlot];
            var src = atlasHeld[atlasSlot];
            var t = src.tex;
            if (atlasBytes == null)
            {
                if (t == null) { Debug.LogWarning("[StairSigns] glyphs for slot " + s.name + " are missing"); End(!rebake); return; }
                if (!t.isReadable || t.width != s.j.atlas_w || t.height != s.j.atlas_h) { Debug.LogWarning("[StairSigns] glyph atlas " + s.name + " is not readable or has the wrong size"); End(!rebake); return; }
                Mode(src, false);
                if (rawRow.Length < t.width * 4) rawRow = new byte[t.width * 4];
                atlasBytes = new byte[t.width * t.height];
                atlasRow = 0;
            }
            var rows = Mathf.Max(1, AtlasBytesPerUnit / t.width);
            var end = Mathf.Min(t.height, atlasRow + rows);
            for (var y = atlasRow; y < end; y++) ReadRed(src, y, t.width, atlasBytes, y * t.width);
            atlasRow = end;
            if (atlasRow < t.height) return;
            s.atlas = atlasBytes;
            atlasBytes = null;
            atlasRow = 0;
            ReleaseAtlas(atlasSlot);
            atlasSlot++;
        }

        void ReleaseAtlas(int i)
        {
            if (atlasHeld[i] == null) return;
            Unuse(atlasHeld[i]);
            atlasHeld[i] = null;
        }

        void StepPrepare()
        {
            W = albedo.tex.width;
            H = albedo.tex.height;
            if (height.tex.width != W || height.tex.height != H || mask.tex.width != W || mask.tex.height != H)
            {
                Debug.LogWarning("[StairSigns] plate art " + name + " has maps of different sizes");
                End(!rebake);
                return;
            }
            Mode(albedo, true);
            Mode(height, false);
            Mode(mask, false);
            pxPerMm = W / (SizeOf(plate).x * 1000f);
            if (slots) pxPerMm = slotPx;
            f = Reduced ? 4 : 2;
            w = W / f;
            h = H / f;
            var mmPerPx = 1f / Mathf.Max(.1f, pxPerMm);
            scale = HeightRangeMM / 255f / (2f * mmPerPx);
            var tag = "StairSign " + ArtName(plate) + (plate == Plate.IdSignFar ? " far" : "") + " k" + set.k;
            ta = NewTexture(w, h, tag + " albedo", false);
            tn = NewTexture(w, h, tag + " normal", true);
            tm = NewTexture(w, h, tag + " mask", true);
            Box();
            Scratch();
            MaskLut();
            if (!(scale == memoScale))
            {
                Array.Clear(memo, 0, memo.Length);
                memoScale = scale;
            }
            for (var i = 0; i < ringTag.Length; i++) ringTag[i] = -1;
            cursor = 0;
            phase = boxed ? Phase.Clear : Phase.Dense;
        }

        static Texture2D NewTexture(int w, int h, string name, bool linear) =>
            new Texture2D(w, h, TextureFormat.RGBA32, true, linear) { name = name, wrapMode = TextureWrapMode.Clamp, filterMode = FilterMode.Trilinear, anisoLevel = 4 };

        // The text's box: the glyph rects clipped to the plate, grown by the blur's radius and clipped again. Every pixel the old
        // full-plate coverage, blur, blend and engraving touched lies in it; outside it they all stay 0.
        void Box()
        {
            boxed = false;
            if (!slots) return;
            int gx0 = int.MaxValue, gy0 = int.MaxValue, gx1 = int.MinValue, gy1 = int.MinValue;
            foreach (var g in glyphs)
            {
                int x0 = Math.Max(0, g.bx), x1 = Math.Min(W, g.bx + g.sp.w), y0 = Math.Max(0, g.by), y1 = Math.Min(H, g.by + g.sp.h);
                if (x0 >= x1 || y0 >= y1) continue;
                gx0 = Math.Min(gx0, x0);
                gy0 = Math.Min(gy0, y0);
                gx1 = Math.Max(gx1, x1);
                gy1 = Math.Max(gy1, y1);
            }
            if (gx0 >= gx1 || gy0 >= gy1) return;
            bx0 = Math.Max(0, gx0 - kernelR);
            bx1 = Math.Min(W, gx1 + kernelR);
            by0 = Math.Max(0, gy0 - kernelR);
            by1 = Math.Min(H, gy1 + kernelR);
            bw = bx1 - bx0;
            bh = by1 - by0;
            boxed = true;
        }

        // The shared scratch, grown (rarely: the first bakes of a session) to the largest need of the bakes now queued.
        void Scratch()
        {
            if (boxed)
            {
                var need = (long)bw * bh;
                if (covBuf == null || covBuf.Length < need)
                {
                    var cap = need;
                    foreach (var j in jobs) if (j.bound > cap) cap = j.bound;
                    covBuf = new float[cap];
                    tmpBuf = new float[cap];
                    dstBuf = new float[cap];
                }
            }
            if (rowA.Length < W)
            {
                rowA = new Color32[W];
                rowM = new byte[W];
            }
            if (rawRow.Length < W * 4) rawRow = new byte[W * 4];
            if (ring == null || ring[0].Length < W)
            {
                ring = new byte[ringTag.Length][];
                for (var i = 0; i < ring.Length; i++) ring[i] = new byte[Math.Max(W, 2048)];
            }
            if (sumA.Length < w * 4)
            {
                sumA = new int[w * 4];
                sumN = new int[w * 4];
                sumM = new int[w * 4];
                outA = new Color32[w];
                outN = new Color32[w];
                outM = new Color32[w];
            }
        }

        void StepClear()
        {
            var rows = Math.Max(1, ClearFloatsPerUnit / bw);
            var a = cursor;
            var b = Math.Min(bh, a + rows);
            Array.Clear(covBuf, a * bw, (b - a) * bw);
            Array.Clear(tmpBuf, a * bw, (b - a) * bw);
            Array.Clear(dstBuf, a * bw, (b - a) * bw);
            cursor = b;
            if (cursor < bh) return;
            cursor = 0;
            phase = Phase.Glyphs;
        }

        // One glyph into the coverage: the old AddSlot's blit, in its order (slots, glyphs, rows, columns), on the box's rows.
        void StepGlyph()
        {
            if (cursor < glyphs.Count)
            {
                var g = glyphs[cursor++];
                var j = g.s.j;
                var atlas = g.s.atlas;
                var sp = g.sp;
                var bx = g.bx;
                var by = g.by;
                var cov = covBuf;
                for (var y = 0; y < sp.h; y++)
                {
                    var ty = by + y;
                    if (ty < 0 || ty >= H) continue;
                    var src = (sp.y + y) * j.atlas_w + sp.x;
                    var dst = (ty - by0) * bw - bx0;
                    for (var x = 0; x < sp.w; x++)
                    {
                        var tx = bx + x;
                        if (tx < 0 || tx >= W) continue;
                        var v = atlas[src + x];
                        if (v == 0) continue;
                        cov[dst + tx] = Mathf.Min(1f, cov[dst + tx] + v / 255f);
                    }
                }
            }
            if (cursor < glyphs.Count) return;
            cursor = 0;
            phase = Phase.BlurH;
        }

        // One box row of the old Blur's horizontal scatter (x ascending, d ascending: each tmp element sums in the old order).
        void StepBlurH()
        {
            var cov = covBuf;
            var tmp = tmpBuf;
            var k = kernel;
            var r = kernelR;
            var row = cursor * bw - bx0;
            for (var x = bx0; x < bx1; x++)
            {
                var v = cov[row + x];
                if (v <= 0f) continue;
                for (var d = -r; d <= r; d++)
                {
                    var xx = x + d;
                    if (xx >= 0 && xx < W) tmp[row + xx] += v * k[d + r];
                }
            }
            if (++cursor < bh) return;
            cursor = 0;
            phase = Phase.BlurV;
        }

        // One box row of the vertical scatter (rows ascending across units: each dst element sums in the old order).
        void StepBlurV()
        {
            var tmp = tmpBuf;
            var dst = dstBuf;
            var k = kernel;
            var r = kernelR;
            var y = by0 + cursor;
            var row = cursor * bw - bx0;
            for (var x = bx0; x < bx1; x++)
            {
                var v = tmp[row + x];
                if (v <= 0f) continue;
                for (var d = -r; d <= r; d++)
                {
                    var yy = y + d;
                    if (yy >= 0 && yy < H) dst[(yy - by0) * bw - bx0 + x] += v * k[d + r];
                }
            }
            if (++cursor < bh) return;
            cursor = 0;
            phase = Phase.Dense;
        }

        // Height row y (y up) as the old bake had it after the engraving, from the ring of f + 2 rows (an output row reads input rows
        // y f - 1 .. y f + f: distinct slots).
        byte[] HeightRow(int y)
        {
            var slot = y % (f + 2);
            var row = ring[slot];
            if (ringTag[slot] == y) return row;
            ReadRed(height, y, W, row, 0);
            if (boxed && y >= by0 && y < by1)
            {
                var dst = dstBuf;
                var off = (y - by0) * bw - bx0;
                for (var x = bx0; x < bx1; x++)
                {
                    var blurred = dst[off + x];
                    if (blurred > 0f) row[x] = (byte)Mathf.Clamp(Mathf.RoundToInt(row[x] + (EngravedValue - FaceValue) * blurred), 0, 255);
                }
            }
            ringTag[slot] = y;
            return row;
        }

        // One output row: for each of its f input rows the old per-pixel statements (the albedo and mask blends where the coverage is
        // above 0, the normal from the engraved heights, the mask map), summed and divided as the old Down did, into mip 0 of the three
        // textures.
        void StepDense()
        {
            var y = cursor;
            var W = this.W;
            var f = this.f;
            var w = this.w;
            var cols = w * f;
            var nf = f * f;
            var albedoRow = rowA;
            var maskRow = rowM;
            var cov = covBuf;
            var lut = maskLut;
            var memo = FrontRoomsStairSigns.memo;
            var scale = this.scale;
            var colour = this.colour;
            var sa = sumA;
            var sn = sumN;
            var sm = sumM;
            Array.Clear(sa, 0, w * 4);
            Array.Clear(sn, 0, w * 4);
            Array.Clear(sm, 0, w * 4);
            for (var sub = 0; sub < f; sub++)
            {
                var r = y * f + sub;
                ReadColour(albedo, r, W, albedoRow);
                ReadRed(mask, r, W, maskRow, 0);
                if (boxed && r >= by0 && r < by1)
                {
                    var row = (r - by0) * bw - bx0;
                    for (var x = bx0; x < bx1; x++)
                    {
                        var c = cov[row + x];
                        if (c <= 0f) continue;
                        var a = albedoRow[x];
                        albedoRow[x] = new Color32((byte)Mathf.RoundToInt(a.r + (colour.r - a.r) * c), (byte)Mathf.RoundToInt(a.g + (colour.g - a.g) * c),
                            (byte)Mathf.RoundToInt(a.b + (colour.b - a.b) * c), a.a);
                        maskRow[x] = (byte)Mathf.Max(maskRow[x], Mathf.RoundToInt(c * 255f));
                    }
                }
                var hc = HeightRow(r);
                var hd = HeightRow(Mathf.Max(0, r - 1));
                var hu = HeightRow(Mathf.Min(H - 1, r + 1));
                for (var x = 0; x < cols; x++)
                {
                    var o = x / f * 4;
                    var ca = albedoRow[x];
                    sa[o] += ca.r; sa[o + 1] += ca.g; sa[o + 2] += ca.b; sa[o + 3] += ca.a;
                    int xl = Mathf.Max(0, x - 1), xr = Mathf.Min(W - 1, x + 1);
                    var dxi = hc[xr] - hc[xl];
                    var dyi = hu[x] - hd[x];
                    var at = (dxi + 255) * 511 + dyi + 255;
                    var nv = memo[at];
                    if (nv == 0)
                    {
                        var dx = dxi * scale;
                        var dy = dyi * scale;
                        var n = new Vector3(-dx, -dy, 1f).normalized;
                        var px = new Color32((byte)Mathf.RoundToInt((n.x * .5f + .5f) * 255f), (byte)Mathf.RoundToInt((n.y * .5f + .5f) * 255f),
                            (byte)Mathf.RoundToInt((n.z * .5f + .5f) * 255f), 255);
                        nv = px.r | (px.g << 8) | (px.b << 16) | (px.a << 24);
                        memo[at] = nv;
                    }
                    sn[o] += nv & 0xFF; sn[o + 1] += (nv >> 8) & 0xFF; sn[o + 2] += (nv >> 16) & 0xFF; sn[o + 3] += (nv >> 24) & 0xFF;
                    var mv = lut[maskRow[x]];
                    sm[o] += mv & 0xFF; sm[o + 1] += (mv >> 8) & 0xFF; sm[o + 2] += (mv >> 16) & 0xFF; sm[o + 3] += (mv >> 24) & 0xFF;
                }
            }
            var oa = outA;
            var on = outN;
            var om = outM;
            for (var x = 0; x < w; x++)
            {
                var o = x * 4;
                oa[x] = new Color32((byte)(sa[o] / nf), (byte)(sa[o + 1] / nf), (byte)(sa[o + 2] / nf), (byte)(sa[o + 3] / nf));
                on[x] = new Color32((byte)(sn[o] / nf), (byte)(sn[o + 1] / nf), (byte)(sn[o + 2] / nf), (byte)(sn[o + 3] / nf));
                om[x] = new Color32((byte)(sm[o] / nf), (byte)(sm[o + 1] / nf), (byte)(sm[o + 2] / nf), (byte)(sm[o + 3] / nf));
            }
            NativeArray<Color32>.Copy(oa, 0, ta.GetPixelData<Color32>(0), y * w, w);
            NativeArray<Color32>.Copy(on, 0, tn.GetPixelData<Color32>(0), y * w, w);
            NativeArray<Color32>.Copy(om, 0, tm.GetPixelData<Color32>(0), y * w, w);
            if (++cursor < h) return;
            cursor = 0;
            phase = Phase.Apply;
        }

        // The old Make's Apply, one texture a unit (its mips made on the CPU from mip 0, uploaded, no longer readable).
        void StepApply()
        {
            var t = cursor == 0 ? ta : cursor == 1 ? tn : tm;
            t.Apply(true, !KeepReadableForTools);
            if (++cursor < 3) return;
            cursor = 0;
            phase = Phase.Finish;
        }

        // The set takes its textures (a language change's bake swaps them into the same material and drops the old ones).
        void StepFinish()
        {
            var s = set;
            Texture2D oldA = s.albedo, oldN = s.normal, oldM = s.mask;
            s.albedo = ta;
            s.normal = tn;
            s.mask = tm;
            ta = tn = tm = null;
            s.text = text;
            if (s.material != null)
            {
                s.material.SetTexture("_BaseMap", s.albedo);
                s.material.SetTexture("_BumpMap", s.normal);
                s.material.SetTexture("_MaskMap", s.mask);
            }
            if (rebake)
            {
                Kill(oldA);
                Kill(oldN);
                Kill(oldM);
            }
            s.Ready = true;
            s.Failed = false;
            End(false);
        }

        void End(bool failed)
        {
            if (phase == Phase.Done) return;
            phase = Phase.Done;
            Kill(ta);
            Kill(tn);
            Kill(tm);
            ta = tn = tm = null;
            if (failed && set != null) set.Failed = true;
            if (active == this) active = null;
            Unuse(albedo);
            Unuse(height);
            Unuse(mask);
            albedo = height = mask = null;
            for (var i = 0; i < atlasHeld.Length; i++) ReleaseAtlas(i);
            atlasBytes = null;
            if (set != null && set.job == this) set.job = null;
            jobs.Remove(this);
            FrontRoomsStairWork.Remove(this);
            if (jobs.Count == 0) SourcesIdle();
        }
    }

    // ---------------------------------------------------------------- a language change, a discarded slot

    static readonly List<PlateSet> setScratch = new List<PlateSet>();
    static readonly List<long> keyScratch = new List<long>();

    /// <summary>The language changed: the glyph layouts are read again and every live plate is baked again into its own
    /// material, so the plates on the walls change with it (ready sets at once, as before; a bake part way starts again from the
    /// new language's art).</summary>
    static void Relocalize()
    {
        slotCache.Clear();
        Reference.Clear();
        setScratch.Clear();
        foreach (var set in live.Values) setScratch.Add(set);
        foreach (var set in setScratch)
        {
            if (set.dead || set.refs <= 0) continue;
            if (set.job != null)
            {
                var queued = set.job.queued;
                set.job.Abandon();
                var job = new PlateJob(set);
                if (!job.Layout())
                {
                    set.Failed = true;
                    continue;
                }
                set.text = job.text;
                set.job = job;
                var spread = queued && Application.isPlaying;
                job.Start(spread);
                if (spread) FrontRoomsStairWork.Enqueue(job);
                else Finish(set);
            }
            else if (set.Ready && set.Alive && set.material != null)
            {
                var job = new PlateJob(set) { rebake = true };
                if (!job.Layout()) continue;
                set.job = job;
                job.Start(false);
                Finish(set);
            }
        }
        setScratch.Clear();
    }

    /// <summary>The slot went (FrontRoomsStairWork, MapPrebuiltDiscarded): sets left part way leave the live table, so a new map
    /// bakes fresh ones; their holders release them as they go.</summary>
    internal static void DropUnready()
    {
        keyScratch.Clear();
        foreach (var pair in live)
            if (!pair.Value.Ready) keyScratch.Add(pair.Key);
        foreach (var key in keyScratch)
        {
            var s = live[key];
            s.dead = true;
            if (s.job != null) s.job.Abandon();
            live.Remove(key);
        }
        keyScratch.Clear();
    }

    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.SubsystemRegistration)]
    static void ResetStatics()
    {
        // Play mode without a domain reload keeps statics: the last session's bakes and sources are gone with its objects.
        live.Clear();
        jobs.Clear();
        active = null;
        sources.Clear();
        slotCache.Clear();
        Reference.Clear();
        warned.Clear();
    }

    // ---------------------------------------------------------------- tools

    /// <summary>Tools (the combined test's byte comparison): the plate textures stay readable after their Apply, on both paths.</summary>
    public static bool KeepReadableForTools;

    /// <summary>Tools: stair k's plate as baked (albedo, height, mask; y up), for the gate against the information-design line's out_ref.</summary>
    public static bool BakeRawForTools(Plate p, int k, out Color32[] albedo, out byte[] height, out byte[] mask, out int W, out int H, out string text)
        => Reference.Compose(p, k, out albedo, out height, out mask, out W, out H, out _, out text);

    /// <summary>Tools: the plate made by the old bake (Reference: Compose, then the old BakeInto's three textures and the material), outside
    /// the live table. DestroyForTools when done. Edit mode, with no bake queued.</summary>
    public static PlateSet BakeReferenceForTools(Plate p, int k) => Reference.Bake(p, k);

    /// <summary>Tools: the same plate made by the engine at once (every unit in order), outside the live table. DestroyForTools when done.</summary>
    public static PlateSet BakeEngineForTools(Plate p, int k)
    {
        var set = new PlateSet { plate = p, k = HasSlots(p) ? Mathf.Max(0, k) : 0, size = SizeOf(p) };
        var job = new PlateJob(set);
        if (!job.Layout()) return null;
        set.text = job.text;
        set.material = FrontRoomsStairKit.PlateMaterial(set, Inside(p));
        set.job = job;
        set.refs = 1;
        job.Start(false);
        Finish(set);
        if (set.Ready) return set;
        DestroyForTools(set);
        return null;
    }

    public static void DestroyForTools(PlateSet set)
    {
        if (set == null) return;
        if (set.job != null) set.job.Abandon();
        Kill(set.albedo);
        Kill(set.normal);
        Kill(set.mask);
        Kill(set.material);
        set.albedo = set.normal = set.mask = null;
        set.material = null;
    }

    // ---------------------------------------------------------------- the old bake (tools only)

    /// <summary>The bake as it was before 2026-12-05 (whole plates, GetPixels32, Color32 arrays), kept unchanged for the tools: the
    /// out_ref gate (BakeRawForTools) and the comparison with the engine (BakeReferenceForTools). The game never calls it.</summary>
    static class Reference
    {
        sealed class SlotData
        {
            public GlyphSlot j;
            public byte[] atlas;
            public readonly Dictionary<string, GlyphSprite> sprites = new Dictionary<string, GlyphSprite>();
        }

        static readonly Dictionary<string, SlotData> slotCache = new Dictionary<string, SlotData>();

        public static void Clear() => slotCache.Clear();

        static SlotData LoadSlot(string name)
        {
            if (slotCache.TryGetValue(name, out var d)) return d;
            var json = FrontRoomsWorldText.Text(Folder + name + "_glyphs");
            var tex = FrontRoomsWorldText.Texture(Folder + name + "_glyphs");
            if (json == null || tex == null) { Debug.LogWarning("[StairSigns] glyphs for slot " + name + " are missing"); return null; }
            d = new SlotData { j = JsonUtility.FromJson<GlyphSlot>(json.text) };
            d.atlas = Red(tex);
            if (d.atlas == null || tex.width != d.j.atlas_w || tex.height != d.j.atlas_h) { Debug.LogWarning("[StairSigns] glyph atlas " + name + " is not readable or has the wrong size"); return null; }
            foreach (var s in d.j.sprites) d.sprites[s.face + "|" + s.ch + "|" + s.phase] = s;
            slotCache[name] = d;
            // The source assets are not kept: the bytes are.
            Resources.UnloadAsset(tex);
            return d;
        }

        static byte[] Red(Texture2D t)
        {
            if (t == null || !t.isReadable) return null;
            var px = t.GetPixels32();
            var r = new byte[px.Length];
            for (var i = 0; i < px.Length; i++) r[i] = px[i].r;
            return r;
        }

        // One run laid out in a face: the pens (mm), the width without the trailing tracking, and the ink box (mm).
        static bool Layout(GlyphFace f, string text, float[] pens, out float width, out float x0, out float x1)
        {
            width = 0f; x0 = float.PositiveInfinity; x1 = float.NegativeInfinity;
            var pen = 0f;
            for (var i = 0; i < text.Length; i++)
            {
                var c = f.chars.IndexOf(text[i]);
                if (c < 0) return false;
                pens[i] = pen;
                var kern = 0f;
                if (i + 1 < text.Length)
                {
                    var pair = text.Substring(i, 2);
                    for (var p = 0; p < f.kern_pairs.Length; p++)
                        if (f.kern_pairs[p] == pair) { kern = f.kern_mm[p]; break; }
                }
                var bx0 = f.ink_mm[c * 4];
                var bx1 = f.ink_mm[c * 4 + 2];
                if (bx1 > bx0)
                {
                    x0 = Mathf.Min(x0, pen + bx0);
                    x1 = Mathf.Max(x1, pen + bx1);
                }
                pen += f.advance_mm[c] + f.track_mm + kern;
            }
            width = pen - f.track_mm;
            return true;
        }

        /// <summary>Adds the slot's run for stair k into cov (W x H, y up, 0..1); returns the run, or null.</summary>
        static string AddSlot(SlotData s, int k, bool far, float[] cov, int W, int H)
        {
            var j = s.j;
            var text = Fill(j.template, k, far);
            var pens = new float[text.Length];
            GlyphFace face = null;
            float width = 0f, x0 = 0f, x1 = 0f;
            foreach (var f in j.faces)
            {
                if (!Layout(f, text, pens, out width, out x0, out x1)) continue;
                face = f;
                // Bold first; the condensed fallback when the run is wider than the measure (SPEC v1.2 section 6).
                if (width <= j.measure_mm) break;
            }
            if (face == null) { Debug.LogWarning("[StairSigns] no face sets '" + text + "'"); return null; }
            var xl = j.centre_x_mm - (x0 + (x1 - x0) * .5f);
            var iy = Mathf.FloorToInt(j.baseline_mm_from_bottom * j.px_per_mm_y);
            for (var i = 0; i < text.Length; i++)
            {
                if (text[i] == ' ') continue;
                var X = (double)(xl + pens[i]) * j.px_per_mm_x;
                var ix = (int)Math.Floor(X);
                var q = (int)Math.Floor((X - ix) * j.phases);
                if (q >= j.phases) { ix++; q = 0; }
                if (!s.sprites.TryGetValue(face.face + "|" + text[i] + "|" + q, out var sp)) continue;
                var bx = ix + sp.left;
                var by = iy + sp.bottom;
                for (var y = 0; y < sp.h; y++)
                {
                    var ty = by + y;
                    if (ty < 0 || ty >= H) continue;
                    var src = (sp.y + y) * j.atlas_w + sp.x;
                    var dst = ty * W;
                    for (var x = 0; x < sp.w; x++)
                    {
                        var tx = bx + x;
                        if (tx < 0 || tx >= W) continue;
                        var v = s.atlas[src + x];
                        if (v == 0) continue;
                        cov[dst + tx] = Mathf.Min(1f, cov[dst + tx] + v / 255f);
                    }
                }
            }
            return text;
        }

        /// <summary>The plate's art with stair k's slot runs baked in (y up, the art's resolution).</summary>
        public static bool Compose(Plate p, int k, out Color32[] albedo, out byte[] height, out byte[] mask, out int W, out int H, out float pxPerMm, out string text)
        {
            albedo = null; height = mask = null; W = H = 0; pxPerMm = 4f;
            var name = ArtName(p);
            text = name;
            var albedoSrc = FrontRoomsWorldText.Texture(Folder + name + "_albedo");
            var heightSrc = FrontRoomsWorldText.Texture(Folder + name + "_height");
            var maskSrc = FrontRoomsWorldText.Texture(Folder + name + "_mask");
            if (albedoSrc == null || heightSrc == null || maskSrc == null || !albedoSrc.isReadable || !heightSrc.isReadable || !maskSrc.isReadable)
            {
                Debug.LogWarning("[StairSigns] plate art " + name + " is missing or not readable");
                return false;
            }
            W = albedoSrc.width; H = albedoSrc.height;
            albedo = albedoSrc.GetPixels32();
            height = Red(heightSrc);
            mask = Red(maskSrc);
            Resources.UnloadAsset(albedoSrc);
            Resources.UnloadAsset(heightSrc);
            Resources.UnloadAsset(maskSrc);
            pxPerMm = W / (SizeOf(p).x * 1000f);
            if (!HasSlots(p)) return true;
            var cov = new float[W * H];
            var slots = p == Plate.ExitDoor ? new[] { "exit_door_to" } : new[] { "id_floor", "id_terminus" };
            var runs = new List<string>();
            Color32 colour = default;
            foreach (var sn in slots)
            {
                var s = LoadSlot(sn);
                if (s == null) return false;
                pxPerMm = s.j.px_per_mm_x;
                colour = Hex(s.j.colour);
                var run = AddSlot(s, k, p == Plate.IdSignFar, cov, W, H);
                if (run != null) runs.Add(run);
            }
            text = name + " k" + k + ": " + string.Join(" / ", runs);
            // Albedo: the core colour over the cap by coverage (sRGB values, as the art is drawn); mask: max.
            for (var i = 0; i < cov.Length; i++)
            {
                var c = cov[i];
                if (c <= 0f) continue;
                var a = albedo[i];
                albedo[i] = new Color32((byte)Mathf.RoundToInt(a.r + (colour.r - a.r) * c), (byte)Mathf.RoundToInt(a.g + (colour.g - a.g) * c),
                    (byte)Mathf.RoundToInt(a.b + (colour.b - a.b) * c), a.a);
                mask[i] = (byte)Mathf.Max(mask[i], Mathf.RoundToInt(c * 255f));
            }
            // Height: the engraved value under the letters, blurred as the art's height is.
            var blurred = Blur(cov, W, H, HeightBlurPx);
            for (var i = 0; i < blurred.Length; i++)
                if (blurred[i] > 0f) height[i] = (byte)Mathf.Clamp(Mathf.RoundToInt(height[i] + (EngravedValue - FaceValue) * blurred[i]), 0, 255);
            return true;
        }

        public static PlateSet Bake(Plate p, int k)
        {
            var set = new PlateSet { plate = p, k = HasSlots(p) ? Mathf.Max(0, k) : 0, size = SizeOf(p) };
            if (!BakeInto(set)) return null;
            set.material = FrontRoomsStairKit.PlateMaterial(set, Inside(p));
            set.Ready = true;
            return set;
        }

        /// <summary>The set's textures made from the art in the game's language; false leaves the set as it was.</summary>
        static bool BakeInto(PlateSet set)
        {
            var p = set.plate;
            if (!Compose(p, set.k, out var albedo, out var height, out var mask, out var W, out var H, out var pxPerMm, out var text)) return false;
            var reduce = Reduced ? 4 : 2;
            var tag = "StairSign " + ArtName(p) + (p == Plate.IdSignFar ? " far" : "") + " k" + set.k;
            set.text = text;
            set.albedo = Make(albedo, W, H, reduce, false, tag + " albedo");
            set.normal = MakeNormal(height, W, H, pxPerMm, reduce, tag + " normal");
            set.mask = MakeMask(mask, W, H, reduce, tag + " mask");
            return true;
        }

        // A separable Gaussian over the coverage (0 outside), radius 3 sigma.
        static float[] Blur(float[] src, int W, int H, float sigma)
        {
            var r = Mathf.CeilToInt(sigma * 3f);
            var k = new float[2 * r + 1];
            var sum = 0f;
            for (var i = -r; i <= r; i++) { k[i + r] = Mathf.Exp(-i * i / (2f * sigma * sigma)); sum += k[i + r]; }
            for (var i = 0; i < k.Length; i++) k[i] /= sum;
            var tmp = new float[src.Length];
            var dst = new float[src.Length];
            for (var y = 0; y < H; y++)
            for (var x = 0; x < W; x++)
            {
                var v = src[y * W + x];
                if (v <= 0f) continue;
                for (var d = -r; d <= r; d++)
                {
                    var xx = x + d;
                    if (xx >= 0 && xx < W) tmp[y * W + xx] += v * k[d + r];
                }
            }
            for (var y = 0; y < H; y++)
            for (var x = 0; x < W; x++)
            {
                var v = tmp[y * W + x];
                if (v <= 0f) continue;
                for (var d = -r; d <= r; d++)
                {
                    var yy = y + d;
                    if (yy >= 0 && yy < H) dst[yy * W + x] += v * k[d + r];
                }
            }
            return dst;
        }

        static Texture2D Make(Color32[] px, int W, int H, int reduce, bool linear, string name)
        {
            int w = W / reduce, h = H / reduce;
            var outPx = reduce == 1 ? px : Down(px, W, H, reduce);
            var t = new Texture2D(w, h, TextureFormat.RGBA32, true, linear) { name = name, wrapMode = TextureWrapMode.Clamp, filterMode = FilterMode.Trilinear, anisoLevel = 4 };
            t.SetPixels32(outPx);
            t.Apply(true, !KeepReadableForTools);
            return t;
        }

        static Color32[] Down(Color32[] px, int W, int H, int f)
        {
            int w = W / f, h = H / f;
            var o = new Color32[w * h];
            for (var y = 0; y < h; y++)
            for (var x = 0; x < w; x++)
            {
                int r = 0, g = 0, b = 0, a = 0;
                for (var dy = 0; dy < f; dy++)
                for (var dx = 0; dx < f; dx++)
                {
                    var c = px[(y * f + dy) * W + x * f + dx];
                    r += c.r; g += c.g; b += c.b; a += c.a;
                }
                var n = f * f;
                o[y * w + x] = new Color32((byte)(r / n), (byte)(g / n), (byte)(b / n), (byte)(a / n));
            }
            return o;
        }

        // Tangent-space normal from the height (255 = 3.2 mm), central differences. Packed R = x, G = y, B = z, A = 1:
        // URP's UnpackNormalScale reads it on desktop (RG or AG: x * a) and on phones (RGB) alike.
        static Texture2D MakeNormal(byte[] h, int W, int H, float pxPerMm, int reduce, string name)
        {
            var px = new Color32[W * H];
            var mmPerPx = 1f / Mathf.Max(.1f, pxPerMm);
            var scale = HeightRangeMM / 255f / (2f * mmPerPx);
            for (var y = 0; y < H; y++)
            for (var x = 0; x < W; x++)
            {
                int xl = Mathf.Max(0, x - 1), xr = Mathf.Min(W - 1, x + 1), yd = Mathf.Max(0, y - 1), yu = Mathf.Min(H - 1, y + 1);
                var dx = (h[y * W + xr] - h[y * W + xl]) * scale;
                var dy = (h[yu * W + x] - h[yd * W + x]) * scale;
                var n = new Vector3(-dx, -dy, 1f).normalized;
                px[y * W + x] = new Color32((byte)Mathf.RoundToInt((n.x * .5f + .5f) * 255f), (byte)Mathf.RoundToInt((n.y * .5f + .5f) * 255f),
                    (byte)Mathf.RoundToInt((n.z * .5f + .5f) * 255f), 255);
            }
            return Make(px, W, H, reduce, true, name);
        }

        // FrontRooms/Surface _MaskMap: R smoothness (x the material's _Smoothness = SmoothFace), G cavity (1 = none).
        static Texture2D MakeMask(byte[] m, int W, int H, int reduce, string name)
        {
            var px = new Color32[W * H];
            var engraved = SmoothEngraved / SmoothFace;
            for (var i = 0; i < px.Length; i++)
            {
                var e = m[i] / 255f;
                var r = Mathf.Lerp(1f, engraved, e);
                var g = Mathf.Lerp(1f, .82f, e);
                px[i] = new Color32((byte)Mathf.RoundToInt(r * 255f), (byte)Mathf.RoundToInt(g * 255f), 255, 255);
            }
            return Make(px, W, H, reduce, true, name);
        }
    }
}
