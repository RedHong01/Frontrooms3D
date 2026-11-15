using System.Collections.Generic;
using UnityEngine;

/// <summary>
/// LW8, the pool deck gets wet (research/light_design/10_research.md, row LW8 and the check row "LW8 wet deck"; Red 2026-11-06
/// "全部按推荐" on the plan): scene 4's pool districts (SP1, SP2's F0, SP6; NEW only) publish a wet map of their dry tiled decks
/// that 游戏视觉's FrontRooms/Surface reads (the header agreed with them 2026-11-11, frozen):
///
/// - _FR_DeckWet (RGHalf, bilinear, clamp): R = the time the texel was last soaked minus the drive's base, in seconds (-600 =
///   never: age 600 s or more, dry); G = puddle depth 0..1 (static: round the deck drains and in a few inside corners).
/// - _FR_DeckWetLevel (RGHalf, point, clamp): R = the deck's height minus _FR_DeckWetY.x (-1000 = no deck); G = standing damp 0..1
///   (the band where the pool edge lets water onto the deck, by Red's ask-1 edge).
/// - _FR_DeckWetRect (xmin, zmin, 1/width, 1/depth), world; _FR_DeckWetTime (now, base, on, 0); _FR_DeckWetY (yBase, 0.03, 0, 0).
///
/// One texel per 150 mm deck tile, world-aligned from 0 (texel centres on the tile centres). Surface: age = (now - base) - R;
/// wetness = max(its splash curve on age (gloss first, then darkening, about a minute), standing damp) on porous kinds only (grout,
/// the abrasive deck), puddles on every up-facing deck face, only where |y - (yBase + Level.R)| < 0.03 and n.y > 0.7.
///
/// The drive (this file): the walker leaving the water soaks the deck round the exit (0.9 m) and drips for the next 6 m walked;
/// wading within 1.5 m of an edge splashes the deck beyond the nearest edge point (0.6 m, by speed); entering the water fast (the
/// slide's catch pool) throws a 1 m splash on the nearest deck. A splash's rim is broken per tile and starts a few seconds older,
/// so the outer tiles dry first. Splash() and SoakAll() are public (the Relay later; the clone's check-row render).
/// Only the district the walker is in publishes; every other state, TODAY and the game have on = 0 (0 px). Shift + , cycles
/// (FrontRoomsStructures.Keys): full, static only, off, full + the whole deck soaked now (to watch it dry). Nothing flashes:
/// drying is monotone; the puddles' lamp glints are Surface's.
/// The keyword (the game visual line, surface_detail 60_build.md 7.11): Surface compiles LW8's terms only into its _FR_DECKWET
/// variants (a global shader_feature the editor compiles on demand; with the terms in every variant the pool tile's desktop variants
/// took about 10x as long to compile everywhere). The drive turns it on with the globals when a district publishes and off with them
/// (GlobalsOff: leaving the district, Shift + , off, OnDisable, OnDestroy, ResetScene), and off whenever no drive publishes, so the
/// Editor never keeps it after Play. Scene 4 is in no build list: players strip the keyword's variants (on, they would draw the dry
/// deck).
/// Never touches Water.cs, a collider, a light or a water. District-local scan (FrontRoomsStructurePoolFinish.Scan): the kit's
/// root has no rotation, so world = local + the root's position.
/// </summary>
public sealed class FrontRoomsStructuresDeckWet : MonoBehaviour
{
    public const float Texel = FrontRoomsStructurePoolFinish.Tile;
    public const float Never = -600f, RebaseEvery = 240f, UploadEvery = .25f, HeightTolerance = .03f;
    const float NoDeck = -1000f, NoWater = -1000f, SprintSpeed = 5f, DeepBasin = 6f;

    static readonly int WetId = Shader.PropertyToID("_FR_DeckWet");
    static readonly int LevelId = Shader.PropertyToID("_FR_DeckWetLevel");
    static readonly int RectId = Shader.PropertyToID("_FR_DeckWetRect");
    static readonly int TimeId = Shader.PropertyToID("_FR_DeckWetTime");
    static readonly int YId = Shader.PropertyToID("_FR_DeckWetY");
    /// <summary>Surface's keyword for LW8's terms (60_build 7.11): on only while a district publishes.</summary>
    public const string Keyword = "_FR_DECKWET";

    /// <summary>Shift + , : 0 full, 1 static only, 2 off, 3 full with the whole deck soaked on entering it.</summary>
    public static int Step { get; private set; }
    public static bool Driving => Step == 0 || Step == 3;
    public static bool Shown => Step != 2;
    static readonly List<FrontRoomsStructuresDeckWet> live = new List<FrontRoomsStructuresDeckWet>();
    static FrontRoomsStructuresDeckWet publisher;
    static bool soakPending;

    FrontRoomsStructures host;
    FrontRoomsStructuresDistrict district;
    Texture2D wetTex, levelTex;
    ushort[] wetData;
    float[] level, water, stamps;
    int w, d, splashes;
    float x0, z0, yBase, baseTime, nextUpload, splashNext, dripLeft, dripAcc;
    bool dirty, hadFeet, wasInWater, dripSide;
    Vector3 lastFeet;
    // the deck's water-side boundary: texel, its water texel, world xz, inward (away from the water)
    int[] edgeTexel, edgeWater;
    Vector2[] edgeAt, edgeIn;

    public string Report { get; private set; } = "";

    /// <summary>Builds the wet map of a pool district's dry tiled decks (NEW only); call after its pool finish and last Finish.</summary>
    public static FrontRoomsStructuresDeckWet Build(FrontRoomsStructuresKit kit)
    {
        if (kit == null || !kit.New || kit.Root == null || kit.Host == null || kit.District == null) return null;
        if (!SystemInfo.SupportsTextureFormat(TextureFormat.RGHalf)) return null;
        var scan = new FrontRoomsStructurePoolFinish.Scan(kit);
        if (scan.floors.Count == 0) return null;
        var c = kit.Root.gameObject.AddComponent<FrontRoomsStructuresDeckWet>();
        if (!c.Init(kit, scan)) { Destroy(c); return null; }
        Debug.Log(FrontRoomsStructures.Log + c.Report);
        return c;
    }

    /// <summary>Shift + , : the next state; the line to flash (Chinese).</summary>
    public static string Cycle(FrontRoomsStructuresDistrict current)
    {
        Step = (Step + 1) % 4;
        if (Step == 1) foreach (var c in live) c.ClearStamps();
        soakPending = Step == 3;
        string line;
        switch (Step)
        {
            case 1: line = "湿地面：只有静态（排水口的积水、池边常湿的一条），走动不溅水"; break;
            case 2: line = "湿地面：关（和今天一样）"; break;
            case 3: line = "湿地面：全开，并把整片池边地面一下子弄湿，看它怎么干（约一分钟，光泽先退，勾缝后干）"; break;
            default: line = "湿地面：全开（排水口积水、池边湿带，出水和蹚水会溅湿地面，约一分钟干透）"; break;
        }
        var has = false;
        foreach (var c in live) if (c != null && c.district == current) has = true;
        return has ? line : line + "（这个区没有泳池地面：SP1、SP2、SP6 的新版才有）";
    }

    /// <summary>Scene end: the key back to full and the globals off (they would stay in the Editor after Play).</summary>
    public static void ResetScene()
    {
        Step = 0;
        soakPending = false;
        publisher = null;
        GlobalsOff();
    }

    static void GlobalsOff()
    {
        Shader.SetGlobalVector(TimeId, new Vector4(Time.time, 0f, 0f, 0f));
        Shader.SetGlobalTexture(WetId, Texture2D.blackTexture);
        Shader.SetGlobalTexture(LevelId, Texture2D.blackTexture);
        Shader.DisableKeyword(Keyword);
    }

    // ---------------------------------------------------------------- the build

    bool Init(FrontRoomsStructuresKit kit, FrontRoomsStructurePoolFinish.Scan scan)
    {
        host = kit.Host;
        district = kit.District;
        var rp = kit.Root.position;
        yBase = rp.y;

        // the rect: every tiled floor's plan, a tile of margin, on the world tile grid
        float lx = float.MaxValue, lz = float.MaxValue, hx = float.MinValue, hz = float.MinValue;
        foreach (var t in scan.floors)
        {
            lx = Mathf.Min(lx, t.lo.x); lz = Mathf.Min(lz, t.lo.y);
            hx = Mathf.Max(hx, t.hi.x); hz = Mathf.Max(hz, t.hi.y);
        }
        x0 = (Mathf.Floor((lx + rp.x) / Texel) - 1f) * Texel;
        z0 = (Mathf.Floor((lz + rp.z) / Texel) - 1f) * Texel;
        w = Mathf.Clamp(Mathf.CeilToInt((hx + rp.x - x0) / Texel) + 1, 1, 1024);
        d = Mathf.Clamp(Mathf.CeilToInt((hz + rp.z - z0) / Texel) + 1, 1, 1024);
        var n = w * d;
        level = new float[n];
        water = new float[n];
        stamps = new float[n];
        for (var k = 0; k < n; k++) { level[k] = NoDeck; water[k] = NoWater; stamps[k] = Never; }

        // water surfaces (local heights; the highest over a texel, and every one for the floor test)
        var watersAt = new List<float>[n];
        foreach (var t in scan.waters)
            Raster(t, rp, (k, h) =>
            {
                if (h > water[k]) water[k] = h;
                if (watersAt[k] == null) watersAt[k] = new List<float>(1);
                watersAt[k].Add(h);
            });
        // every tiled floor over a texel; the deck is the lowest dry one (a deck by the water rather than a floor over it)
        var floorsAt = new List<float>[n];
        foreach (var t in scan.floors)
            Raster(t, rp, (k, h) =>
            {
                if (floorsAt[k] == null) floorsAt[k] = new List<float>(2);
                floorsAt[k].Add(h);
            });
        for (var k = 0; k < n; k++)
        {
            var fl = floorsAt[k];
            if (fl == null) continue;
            foreach (var h in fl)
                if (!Submerged(h, fl, watersAt[k]) && (level[k] <= NoDeck + 1f || h < level[k])) level[k] = h;
        }

        var deck = 0;
        for (var k = 0; k < n; k++) if (IsDeck(k)) deck++;
        if (deck == 0) return false;

        var damp = new float[n];
        var puddle = new float[n];
        var edges = BuildEdges(out var edgeDist);
        var band = StandingDamp(damp, edgeDist);
        var drains = Drains(kit, rp, puddle, damp);
        var corners = Corners(scan, rp, puddle);

        // the textures
        wetData = new ushort[n * 2];
        var levelData = new ushort[n * 2];
        for (var k = 0; k < n; k++)
        {
            wetData[2 * k] = Mathf.FloatToHalf(Never);
            wetData[2 * k + 1] = Mathf.FloatToHalf(IsDeck(k) ? Mathf.Clamp01(puddle[k]) : 0f);
            levelData[2 * k] = Mathf.FloatToHalf(level[k]);
            levelData[2 * k + 1] = Mathf.FloatToHalf(IsDeck(k) ? Mathf.Clamp01(damp[k]) : 0f);
        }
        wetTex = new Texture2D(w, d, TextureFormat.RGHalf, false, true)
        {
            name = district.Code + " deck wet", wrapMode = TextureWrapMode.Clamp, filterMode = FilterMode.Bilinear, anisoLevel = 0,
            hideFlags = HideFlags.DontSave
        };
        wetTex.SetPixelData(wetData, 0);
        wetTex.Apply(false, false);
        levelTex = new Texture2D(w, d, TextureFormat.RGHalf, false, true)
        {
            name = district.Code + " deck level", wrapMode = TextureWrapMode.Clamp, filterMode = FilterMode.Point, anisoLevel = 0,
            hideFlags = HideFlags.DontSave
        };
        levelTex.SetPixelData(levelData, 0);
        levelTex.Apply(false, true);
        baseTime = Time.time;

        var pud = 0;
        for (var k = 0; k < n; k++) if (puddle[k] > .05f) pud++;
        Report = district.Code + " deck wet (LW8): " + w + " x " + d + " texels of " + (Texel * 1000f).ToString("0") + " mm, deck " + deck
            + ", water edge " + edges + " tiles, standing damp " + band + " (" + FrontRoomsStructuresAssets.EdgeFor(district.Key) + "), drains "
            + drains + ", corner puddles " + corners + ", puddle tiles " + pud + "; " + ((n * 8) / 1024) + " KB.";
        return true;
    }

    bool IsDeck(int k) => level[k] > NoDeck + 1f;

    /// <summary>A floor under water: the nearest water surface over it (from 4 mm under it) lies within 1.5 m, or within 6 m with no
    /// other tiled floor between them (a deep basin's or a diving well's floor; not a room under an upper pool's basin).</summary>
    static bool Submerged(float h, List<float> floors, List<float> waters)
    {
        if (waters == null) return false;
        var top = float.MaxValue;
        foreach (var wy in waters)
            if (wy >= h - .004f && wy < top) top = wy;
        if (top - h <= 1.5f) return true;
        if (top - h > DeepBasin) return false;
        foreach (var f in floors)
            if (f > h + .05f && f < top - .004f) return false;
        return true;
    }

    void Raster(FrontRoomsStructurePoolFinish.Tri t, Vector3 rp, System.Action<int, float> put)
    {
        var i0 = Mathf.Max(0, Mathf.CeilToInt((t.lo.x + rp.x - x0) / Texel - .5f));
        var i1 = Mathf.Min(w - 1, Mathf.FloorToInt((t.hi.x + rp.x - x0) / Texel - .5f));
        var j0 = Mathf.Max(0, Mathf.CeilToInt((t.lo.y + rp.z - z0) / Texel - .5f));
        var j1 = Mathf.Min(d - 1, Mathf.FloorToInt((t.hi.y + rp.z - z0) / Texel - .5f));
        for (var j = j0; j <= j1; j++)
            for (var i = i0; i <= i1; i++)
            {
                var x = x0 + (i + .5f) * Texel - rp.x;
                var z = z0 + (j + .5f) * Texel - rp.z;
                if (Inside(t, x, z)) put(j * w + i, t.y0);
            }
    }

    static bool Inside(FrontRoomsStructurePoolFinish.Tri t, float x, float z)
    {
        float d1 = Side(x, z, t.a, t.b), d2 = Side(x, z, t.b, t.c), d3 = Side(x, z, t.c, t.a);
        var neg = d1 < -1e-7f || d2 < -1e-7f || d3 < -1e-7f;
        var pos = d1 > 1e-7f || d2 > 1e-7f || d3 > 1e-7f;
        return !(neg && pos);
    }

    static float Side(float x, float z, Vector3 p, Vector3 q) => (x - q.x) * (p.z - q.z) - (p.x - q.x) * (z - q.z);

    /// <summary>A water surface from 0.05 m over the deck down to 0.35 m under it (rim-flow, roll-out, recessed; not a tank's 0.6 m
    /// bullnose drop): water that reaches this deck.</summary>
    static bool Reaches(float deckH, float waterH) => waterH > NoWater + 1f && waterH <= deckH + .05f && waterH >= deckH - .35f;

    /// <summary>The deck's water-side boundary (a deck tile with a non-deck neighbour and reaching water within 0.6 m) and every deck
    /// tile's distance from it along its own deck (2 m at most; not across a step).</summary>
    int BuildEdges(out float[] dist)
    {
        var n = w * d;
        dist = new float[n];
        var src = new int[n];
        for (var k = 0; k < n; k++) { dist[k] = float.MaxValue; src[k] = -1; }
        var tex = new List<int>();
        var wat = new List<int>();
        const int Reach = 4;
        for (var j = 0; j < d; j++)
            for (var i = 0; i < w; i++)
            {
                var k = j * w + i;
                if (!IsDeck(k)) continue;
                var open = false;
                for (var dj = -1; dj <= 1 && !open; dj++)
                    for (var di = -1; di <= 1 && !open; di++)
                    {
                        int ii = i + di, jj = j + dj;
                        if (ii < 0 || jj < 0 || ii >= w || jj >= d) { open = true; continue; }
                        var kk = jj * w + ii;
                        if (!IsDeck(kk) || Mathf.Abs(level[kk] - level[k]) > .05f) open = true;
                    }
                if (!open) continue;
                var best = -1;
                var bd = float.MaxValue;
                for (var dj = -Reach; dj <= Reach; dj++)
                    for (var di = -Reach; di <= Reach; di++)
                    {
                        int ii = i + di, jj = j + dj;
                        if (ii < 0 || jj < 0 || ii >= w || jj >= d) continue;
                        var kk = jj * w + ii;
                        if (!Reaches(level[k], water[kk])) continue;
                        var dd = di * di + dj * dj;
                        if (dd < bd) { bd = dd; best = kk; }
                    }
                if (best < 0 || bd > Reach * Reach) continue;
                tex.Add(k);
                wat.Add(best);
                dist[k] = 0f;
                src[k] = k;
            }
        // nearest-source propagation over the same deck (8-neighbour, Euclidean to the source)
        var queue = new Queue<int>(tex);
        const float Max = 2f;
        while (queue.Count > 0)
        {
            var k = queue.Dequeue();
            int i = k % w, j = k / w, s = src[k];
            int si = s % w, sj = s / w;
            for (var dj = -1; dj <= 1; dj++)
                for (var di = -1; di <= 1; di++)
                {
                    if (di == 0 && dj == 0) continue;
                    int ii = i + di, jj = j + dj;
                    if (ii < 0 || jj < 0 || ii >= w || jj >= d) continue;
                    var kk = jj * w + ii;
                    if (!IsDeck(kk) || Mathf.Abs(level[kk] - level[k]) > .05f) continue;
                    var dd = Mathf.Sqrt((ii - si) * (ii - si) + (jj - sj) * (jj - sj)) * Texel;
                    if (dd > Max || dd >= dist[kk] - 1e-4f) continue;
                    dist[kk] = dd;
                    src[kk] = s;
                    queue.Enqueue(kk);
                }
        }
        edgeTexel = tex.ToArray();
        edgeWater = wat.ToArray();
        edgeAt = new Vector2[edgeTexel.Length];
        edgeIn = new Vector2[edgeTexel.Length];
        for (var e = 0; e < edgeTexel.Length; e++)
        {
            edgeAt[e] = Centre(edgeTexel[e]);
            var v = edgeAt[e] - Centre(edgeWater[e]);
            edgeIn[e] = v.sqrMagnitude > 1e-6f ? v.normalized : Vector2.zero;
        }
        return edgeTexel.Length;
    }

    Vector2 Centre(int k) => new Vector2(x0 + (k % w + .5f) * Texel, z0 + (k / w + .5f) * Texel);

    /// <summary>The band the pool edge keeps wet (Red's ask 1): rim-flow 0.35 m at 0.7 (the water runs over the rim), roll-out 0.25 m
    /// at 0.45 (waves lap the gutter lip), recessed 0.15 m at 0.2; full over its inner half, its outer half broken per tile.</summary>
    int StandingDamp(float[] damp, float[] dist)
    {
        float band, amount;
        switch (FrontRoomsStructuresAssets.EdgeFor(district.Key))
        {
            case FrontRoomsStructuresAssets.PoolEdge.RimFlow: band = .35f; amount = .7f; break;
            case FrontRoomsStructuresAssets.PoolEdge.Recessed: band = .15f; amount = .2f; break;
            default: band = .25f; amount = .45f; break;
        }
        var count = 0;
        for (var k = 0; k < damp.Length; k++)
        {
            if (!IsDeck(k) || dist[k] > band) continue;
            var inner = band * .5f;
            var keep = dist[k] <= inner || Hash(k % w, k / w, 11) < (band - dist[k]) / (band - inner);
            if (!keep) continue;
            damp[k] = amount;
            count++;
        }
        return count;
    }

    /// <summary>A puddle round each deck drain (Kit_FloorDrain, G2-d): three discs of 0.25-0.45 m about the grate, full in their
    /// middle and shelving at the rim, on the drain's own deck only; a 0.25 m damp halo round it.</summary>
    int Drains(FrontRoomsStructuresKit kit, Vector3 rp, float[] puddle, float[] damp)
    {
        var count = 0;
        foreach (var t in kit.Root.GetComponentsInChildren<Transform>(true))
        {
            // the kit's own root only: its parts carry the name too (four transforms a drain)
            if (t == null || t.name == null || t.name.IndexOf("FloorDrain", System.StringComparison.Ordinal) < 0) continue;
            var part = false;
            for (var up = t.parent; up != null && up != kit.Root && !part; up = up.parent)
                part = up.name != null && up.name.IndexOf("FloorDrain", System.StringComparison.Ordinal) >= 0;
            if (part) continue;
            var p = t.position;
            var hy = p.y - yBase;
            int ci = Mathf.FloorToInt((p.x - x0) / Texel), cj = Mathf.FloorToInt((p.z - z0) / Texel);
            var discs = new Vector3[3];
            for (var m = 0; m < 3; m++)
            {
                var ox = m == 0 ? 0f : (Hash(ci, cj, 20 + m) - .5f) * .5f;
                var oz = m == 0 ? 0f : (Hash(ci, cj, 30 + m) - .5f) * .5f;
                discs[m] = new Vector3(p.x + ox, .25f + .2f * Hash(ci, cj, 40 + m), p.z + oz);
            }
            if (Blob(discs, hy, .25f, .6f, puddle, damp)) count++;
        }
        return count;
    }

    /// <summary>A few inside corners (two tiled wall faces 0.2-0.4 m away on both axes) hold a small puddle: one per 1.2 m cell, a
    /// seeded half of them, six at most per district (puddles at every wall foot would read as a flood).</summary>
    int Corners(FrontRoomsStructurePoolFinish.Scan scan, Vector3 rp, float[] puddle)
    {
        var cells = new Dictionary<long, int>();
        for (var k = 0; k < level.Length; k++)
        {
            // cheap first: the deck ends within 0.45 m both along x and along z (a wall's foot is never deck)
            if (!IsDeck(k) || !Ends(k, 1, 0) || !Ends(k, 0, 1)) continue;
            var c = Centre(k);
            float lx = c.x - rp.x, lz = c.y - rp.z, h = level[k];
            if (!scan.WallNear(lx, h, lz, .45f) || scan.WallNear(lx, h, lz, .12f)) continue;
            var wx = scan.WallNear(lx + .3f, h, lz, .1f) || scan.WallNear(lx - .3f, h, lz, .1f);
            var wz = scan.WallNear(lx, h, lz + .3f, .1f) || scan.WallNear(lx, h, lz - .3f, .1f);
            if (!wx || !wz) continue;
            var key = ((long)Mathf.FloorToInt(c.x / 1.2f) << 32) ^ (uint)Mathf.FloorToInt(c.y / 1.2f);
            if (!cells.ContainsKey(key)) cells[key] = k;
        }
        var picks = new List<int>();
        foreach (var kv in cells)
            if (Hash(kv.Value % w, kv.Value / w, 50) < .5f) picks.Add(kv.Value);
        picks.Sort((a, b) => Hash(a % w, a / w, 51).CompareTo(Hash(b % w, b / w, 51)));
        var count = 0;
        for (var m = 0; m < picks.Count && count < 6; m++)
        {
            var k = picks[m];
            var c = Centre(k);
            var r = .18f + .14f * Hash(k % w, k / w, 52);
            if (Blob(new[] { new Vector3(c.x, r, c.y) }, level[k], 0f, 0f, puddle, null)) count++;
        }
        return count;
    }

    /// <summary>Whether the deck (at this tile's height) ends within three tiles either way along (di, dj).</summary>
    bool Ends(int k, int di, int dj)
    {
        int i = k % w, j = k / w;
        for (var s = -1; s <= 1; s += 2)
            for (var m = 1; m <= 3; m++)
            {
                int ii = i + di * m * s, jj = j + dj * m * s;
                if (ii < 0 || jj < 0 || ii >= w || jj >= d) return true;
                var kk = jj * w + ii;
                if (!IsDeck(kk) || Mathf.Abs(level[kk] - level[k]) > .05f) return true;
            }
        return false;
    }

    /// <summary>Discs (x, radius, z) on the deck at height hy: puddle depth max over the discs of (r - d) / (0.6 r), clamped; an
    /// optional damp halo 'halo' metres wide at 'haloAmount'.</summary>
    bool Blob(Vector3[] discs, float hy, float halo, float haloAmount, float[] puddle, float[] damp)
    {
        var any = false;
        var reach = halo;
        foreach (var s in discs) reach = Mathf.Max(reach, s.y + halo);
        var minX = float.MaxValue; var maxX = float.MinValue; var minZ = float.MaxValue; var maxZ = float.MinValue;
        foreach (var s in discs) { minX = Mathf.Min(minX, s.x); maxX = Mathf.Max(maxX, s.x); minZ = Mathf.Min(minZ, s.z); maxZ = Mathf.Max(maxZ, s.z); }
        var i0 = Mathf.Max(0, Mathf.FloorToInt((minX - reach - x0) / Texel));
        var i1 = Mathf.Min(w - 1, Mathf.CeilToInt((maxX + reach - x0) / Texel));
        var j0 = Mathf.Max(0, Mathf.FloorToInt((minZ - reach - z0) / Texel));
        var j1 = Mathf.Min(d - 1, Mathf.CeilToInt((maxZ + reach - z0) / Texel));
        for (var j = j0; j <= j1; j++)
            for (var i = i0; i <= i1; i++)
            {
                var k = j * w + i;
                if (!IsDeck(k) || Mathf.Abs(level[k] - hy) > HeightTolerance) continue;
                var c = Centre(k);
                var depth = 0f;
                var gap = float.MaxValue;
                foreach (var s in discs)
                {
                    var dd = Vector2.Distance(c, new Vector2(s.x, s.z));
                    depth = Mathf.Max(depth, Mathf.Clamp01((s.y - dd) / (s.y * .6f)));
                    gap = Mathf.Min(gap, dd - s.y);
                }
                if (depth > 0f) { puddle[k] = Mathf.Max(puddle[k], depth); any = true; }
                if (damp != null && halo > 0f && gap < halo) damp[k] = Mathf.Max(damp[k], haloAmount * Mathf.Clamp01(1f - Mathf.Max(0f, gap) / halo));
            }
        return any;
    }

    static float Hash(int x, int z, int seed)
    {
        unchecked
        {
            var h = (uint)(x * 73856093) ^ (uint)(z * 19349663) ^ (uint)(seed * 83492791);
            h ^= h >> 13; h *= 0x5bd1e995; h ^= h >> 15;
            return (h & 0xFFFFFF) / 16777216f;
        }
    }

    // ---------------------------------------------------------------- the drive

    void OnEnable() { if (!live.Contains(this)) live.Add(this); }

    void OnDisable()
    {
        if (publisher == this) { publisher = null; GlobalsOff(); }
        else if (publisher == null) Shader.DisableKeyword(Keyword);
        hadFeet = false;
    }

    void OnDestroy()
    {
        live.Remove(this);
        if (publisher == this) { publisher = null; GlobalsOff(); }
        else if (publisher == null) Shader.DisableKeyword(Keyword);
        if (wetTex != null) Destroy(wetTex);
        if (levelTex != null) Destroy(levelTex);
    }

    void Update()
    {
        if (host == null || district == null || wetTex == null) return;
        var mine = Shown && host.Current == district;
        if (mine && publisher != this) Publish();
        else if (!mine && publisher == this) { publisher = null; GlobalsOff(); }
        if (publisher != this) return;
        var now = Time.time;
        if (now - baseTime > RebaseEvery) Rebase(now);
        if (soakPending) { soakPending = false; SoakAll(0f); }
        if (Driving) Drive(now);
        if (dirty && now >= nextUpload) Upload(now);
        Shader.SetGlobalVector(TimeId, new Vector4(now, baseTime, 1f, 0f));
    }

    void Publish()
    {
        publisher = this;
        Shader.SetGlobalTexture(WetId, wetTex);
        Shader.SetGlobalTexture(LevelId, levelTex);
        Shader.SetGlobalVector(RectId, new Vector4(x0, z0, 1f / (w * Texel), 1f / (d * Texel)));
        Shader.SetGlobalVector(YId, new Vector4(yBase, HeightTolerance, 0f, 0f));
        Shader.EnableKeyword(Keyword);
        hadFeet = false;
    }

    void Drive(float now)
    {
        var walker = host.Walker;
        if (walker == null) return;
        var feet = walker.transform.position;
        var moved = feet - lastFeet;
        if (!hadFeet || moved.sqrMagnitude > 16f)
        {
            // first frame here, or a jump (keys 1-9, R, [ ]): start dry
            if (hadFeet) ClearStamps();
            hadFeet = true;
            lastFeet = feet;
            wasInWater = InWater(feet, out _);
            dripLeft = 0f;
            return;
        }
        lastFeet = feet;
        var dt = Mathf.Max(Time.deltaTime, 1e-4f);
        var step = new Vector2(moved.x, moved.z).magnitude;
        var speed = step / dt;
        var inWater = InWater(feet, out var surface);
        if (inWater && !wasInWater && speed > 2f)
        {
            // in fast (the slide's catch pool): a splash on the nearest deck
            if (NearestEdge(feet, surface, 3f, out var at, out var inward)) Splash(new Vector3(at.x + inward.x * .5f, yBase + level[edgeTexel[lastEdge]], at.y + inward.y * .5f), 1f, 1f);
        }
        else if (inWater && speed > .5f && now >= splashNext)
        {
            // wading near an edge: the deck beyond the nearest edge point, by speed
            if (NearestEdge(feet, surface, 1.5f, out var at, out var inward))
            {
                Splash(new Vector3(at.x + inward.x * .4f, yBase + level[edgeTexel[lastEdge]], at.y + inward.y * .4f), .6f, Mathf.Lerp(.35f, 1f, speed / SprintSpeed));
                splashNext = now + 1f / 6f;
            }
        }
        else if (!inWater && wasInWater)
        {
            // out of the water: the exit soaked, then drips for 6 m
            Splash(feet, .9f, 1f);
            dripLeft = 6f;
            dripAcc = 0f;
        }
        if (!inWater && dripLeft > 0f && step > 0f)
        {
            dripAcc += step;
            dripLeft -= step;
            if (dripAcc >= .7f)
            {
                dripAcc = 0f;
                dripSide = !dripSide;
                var dir = new Vector2(moved.x, moved.z) / step;
                var side = new Vector3(-dir.y, 0f, dir.x) * (dripSide ? .12f : -.12f);
                Splash(feet + side, .25f, Mathf.Lerp(.2f, .8f, Mathf.Clamp01(dripLeft / 6f)));
            }
        }
        wasInWater = inWater;
    }

    int lastEdge;

    /// <summary>Whether the feet stand in water (its surface 0.05-2.5 m over them); the surface's local height.</summary>
    bool InWater(Vector3 feet, out float surface)
    {
        surface = NoWater;
        int i = Mathf.FloorToInt((feet.x - x0) / Texel), j = Mathf.FloorToInt((feet.z - z0) / Texel);
        if (i < 0 || j < 0 || i >= w || j >= d) return false;
        surface = water[j * w + i];
        var over = surface - (feet.y - yBase);
        return surface > NoWater + 1f && over >= .05f && over <= 2.5f;
    }

    /// <summary>The nearest water-side deck tile within 'max' metres in plan whose deck that water reaches; its centre and the way
    /// away from the water.</summary>
    bool NearestEdge(Vector3 feet, float surface, float max, out Vector2 at, out Vector2 inward)
    {
        at = inward = Vector2.zero;
        var p = new Vector2(feet.x, feet.z);
        var best = -1;
        var bd = max * max;
        for (var e = 0; e < edgeTexel.Length; e++)
        {
            var dd = (edgeAt[e] - p).sqrMagnitude;
            if (dd >= bd || !Reaches(level[edgeTexel[e]], surface)) continue;
            bd = dd;
            best = e;
        }
        if (best < 0) return false;
        lastEdge = best;
        at = edgeAt[best];
        inward = edgeIn[best];
        return true;
    }

    /// <summary>Soaks the deck tiles within 'radius' of a world point (on decks within 0.6 m of its height): a broken rim per tile,
    /// the outer tiles a few seconds older (they dry first); strength below 1 starts the stamp part-dried.</summary>
    public void Splash(Vector3 world, float radius, float strength)
    {
        if (stamps == null || radius <= 0f) return;
        var v = (Time.time - baseTime) - (1f - Mathf.Clamp01(strength)) * 50f;
        var hy = world.y - yBase;
        var reach = radius * 1.15f;
        var i0 = Mathf.Max(0, Mathf.FloorToInt((world.x - reach - x0) / Texel));
        var i1 = Mathf.Min(w - 1, Mathf.CeilToInt((world.x + reach - x0) / Texel));
        var j0 = Mathf.Max(0, Mathf.FloorToInt((world.z - reach - z0) / Texel));
        var j1 = Mathf.Min(d - 1, Mathf.CeilToInt((world.z + reach - z0) / Texel));
        splashes++;
        var p = new Vector2(world.x, world.z);
        for (var j = j0; j <= j1; j++)
            for (var i = i0; i <= i1; i++)
            {
                var k = j * w + i;
                if (!IsDeck(k) || Mathf.Abs(level[k] - hy) > .6f) continue;
                var dist = Vector2.Distance(Centre(k), p);
                var edge = radius * (.7f + .45f * Hash(i, j, splashes));
                if (dist > edge) continue;
                var s = v - dist / edge * 6f;
                if (s <= stamps[k]) continue;
                stamps[k] = s;
                wetData[2 * k] = Mathf.FloatToHalf(s);
                dirty = true;
            }
    }

    /// <summary>Every deck tile soaked as of 'ageSeconds' ago (the check row's drying film; Shift + , state 4).</summary>
    public void SoakAll(float ageSeconds)
    {
        if (stamps == null) return;
        var s = Mathf.Max(Never, (Time.time - baseTime) - Mathf.Max(0f, ageSeconds));
        for (var k = 0; k < stamps.Length; k++)
        {
            if (!IsDeck(k)) continue;
            stamps[k] = s;
            wetData[2 * k] = Mathf.FloatToHalf(s);
        }
        dirty = true;
        nextUpload = 0f;
    }

    void ClearStamps()
    {
        if (stamps == null) return;
        var h = Mathf.FloatToHalf(Never);
        for (var k = 0; k < stamps.Length; k++) { stamps[k] = Never; wetData[2 * k] = h; }
        dirty = true;
        nextUpload = 0f;
    }

    void Rebase(float now)
    {
        var shift = now - baseTime;
        baseTime = now;
        for (var k = 0; k < stamps.Length; k++)
        {
            if (stamps[k] <= Never) continue;
            stamps[k] = Mathf.Max(Never, stamps[k] - shift);
            wetData[2 * k] = Mathf.FloatToHalf(stamps[k]);
        }
        dirty = true;
        nextUpload = 0f;
    }

    void Upload(float now)
    {
        wetTex.SetPixelData(wetData, 0);
        wetTex.Apply(false, false);
        dirty = false;
        nextUpload = now + UploadEvery;
    }
}
