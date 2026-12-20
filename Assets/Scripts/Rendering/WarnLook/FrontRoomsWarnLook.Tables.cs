using System.Collections.Generic;
using FrontRooms.Map;
using UnityEngine;

// The cells' tables for the surface pass (FrontRoomsWarnSurface.shader's header says what each texel holds), kept in arrays by slot (cell & 63) and written only for the cells something happens in.
public sealed partial class FrontRoomsWarnLook
{
    readonly GridCoord[] cells = new GridCoord[Slots];
    readonly bool[] used = new bool[Slots];
    readonly float[] path = new float[Slots], number = new float[Slots], loss = new float[Slots], dark = new float[Slots];
    readonly byte[] kinds = new byte[Slots], edges = new byte[Slots], ceiling = new byte[Slots];
    readonly Color32[] middles = new Color32[Slots], halves = new Color32[Slots];
    readonly int[] list = new int[Slots];
    int live;

    Texture2D cellsTex, pathTex, gapTex, lampTex;
    byte[] cellsPx, lampPx;
    float[] pathPx;
    Color32[] gapPx;
    bool tablesDirty;
    int tablesFor = -1;
    GridCoord window;

    static int Slot(GridCoord c) => (c.x & 63) + ((c.y & 63) << 6);

    void SetupTables()
    {
        if (cellsTex != null) return;
        cellsTex = Table("FR warn cells", Side, TextureFormat.RGBA32);
        pathTex = Table("FR warn numbers", Side, TextureFormat.RGFloat);
        gapTex = Table("FR warn doorways", 2 * Side, TextureFormat.RGBA32);
        lampTex = Table("FR warn lamps", Side, TextureFormat.R8);
        cellsPx = new byte[Slots * 4];
        pathPx = new float[Slots * 2];
        gapPx = new Color32[Slots * 2];
        lampPx = new byte[Slots];
        ClearTables();
        PushTables();
    }

    static Texture2D Table(string name, int rows, TextureFormat format) => new Texture2D(Side, rows, format, false, true)
    {
        name = name, filterMode = FilterMode.Point, wrapMode = TextureWrapMode.Repeat, hideFlags = HideFlags.DontSave,
    };

    void ReleaseTables()
    {
        if (cellsTex == null) return;
        Destroy(cellsTex); Destroy(pathTex); Destroy(gapTex); Destroy(lampTex);
        cellsTex = pathTex = gapTex = lampTex = null;
    }

    void ClearTables()
    {
        live = 0;
        tablesFor = -1;
        if (cellsPx == null) return;
        for (var s = 0; s < Slots; s++) Drop(s);
        tablesDirty = true;
    }

    // a slot back to the real place
    void Drop(int s)
    {
        used[s] = false;
        path[s] = number[s] = even[s] = Far;
        loss[s] = dark[s] = 0f;
        kinds[s] = edges[s] = 0;
        cellsPx[4 * s] = cellsPx[4 * s + 1] = cellsPx[4 * s + 2] = cellsPx[4 * s + 3] = 0;
        pathPx[2 * s] = Far;
        pathPx[2 * s + 1] = 0f;
        gapPx[s] = gapPx[s + Slots] = new Color32(128, 128, 128, 128);
        lampPx[s] = 0;
    }

    // what lies on a cell's side k: 0 closed (a wall, a window), 1 open, 2 a doorway, 3 a door
    int Kind(GridCoord c, int k)
    {
        var s = Slot(c);
        if (used[s] && cells[s] == c) return kinds[s] >> (2 * k) & 3;
        return KindNow(c, Beside(c, k));
    }

    int KindNow(GridCoord a, GridCoord b)
    {
        if (!map.IsBuilt(a) || !map.IsBuilt(b)) return 0;
        if (map.DoorBetween(a, b) != null) return 3;
        switch (map.EffectiveEdge(a, b))
        {
            case EdgeKind.Open: return 1;
            case EdgeKind.Arch: return 2;
            case EdgeKind.Door: return 3;
            default: return 0;
        }
    }

    // the wallpaper whose print the white glow draws
    static Material paper;
    static bool paperLooked;
    static Material Paper()
    {
        if (!paperLooked) { paperLooked = true; paper = Resources.Load<Material>("Surfaces/L0_Wallpaper"); }
        return paper;
    }

    // everything of a cell that only the map's building changes
    void ReadCell(int s, GridCoord c)
    {
        byte kind = 0, edge = 0;
        var mid = new Color32(128, 128, 128, 128);
        var half = new Color32(128, 128, 128, 128);
        var cc = map.CellCenter(c);
        for (var k = 0; k < 4; k++)
        {
            var n = Beside(c, k);
            var kd = KindNow(c, n);
            kind |= (byte)(kd << (2 * k));
            if (kd != 0) edge |= (byte)(1 << k);
            if (kd != 1) edge |= (byte)(16 << k);      // a wall is drawn on this side
            if (kd < 2) continue;
            // where the doorway's middle lies along the side (-1.5 .. 1.5 m), and half its width as built
            var at = map.CrossingPoint(c, n);
            var b = (byte)Mathf.Clamp(Mathf.RoundToInt(((k < 2 ? at.z - cc.z : at.x - cc.x) / 3f + .5f) * 255f), 0, 255);
            var wide = map.ArchWidthBetween(c, n);
            var h = (byte)Mathf.Clamp(Mathf.RoundToInt((wide > 0f ? wide : ModuleUnits.DoorWidth) / 3f * 255f), 0, 255);
            if (k == 0) { mid.r = b; half.r = h; } else if (k == 1) { mid.g = b; half.g = h; } else if (k == 2) { mid.b = b; half.b = h; } else { mid.a = b; half.a = h; }
        }
        kinds[s] = kind;
        edges[s] = edge;
        middles[s] = mid;
        halves[s] = half;
        var top = cc.y + MapGrid.CeilingHeight(map.ZoneOf(c).height) - map.transform.position.y;
        var ca = Mathf.Clamp(Mathf.RoundToInt(top / 8f * 255f), 2, 255) & 254;
        ceiling[s] = (byte)(ca | (Paper() != null && map.WallPaperOf(c) == Paper() ? 1 : 0));
    }

    // when the building changed (a chunk came or went, a door) every cell in the tables is read anew, some a frame; true once they all have been
    const int ReadsAFrame = 96;
    int readAt = -1, reads;

    bool TablesRefresh(Vector3 feet)
    {
        window = map.CellOf(feet);
        reads = ReadsAFrame;
        if (tablesFor != map.PassageRevision)
        {
            tablesFor = map.PassageRevision;
            readAt = live - 1;
        }
        if (readAt < 0) return false;
        for (readAt = Mathf.Min(readAt, live - 1); readAt >= 0 && reads > 0; readAt--, reads--)
        {
            var s = list[readAt];
            if (map.IsBuilt(cells[s])) ReadCell(s, cells[s]);
        }
        return readAt < 0;
    }

    // a square that is black and white, on its way there or back: its openings toward the others keep their strip until it is wholly real again
    bool PanelOn(GridCoord c)
    {
        if (panelSet.Contains(c)) return true;
        var s = Slot(c);
        return used[s] && cells[s] == c && number[s] < P0 + 3.99f;
    }

    // a cell's four sides for the pass, two bits each: 0 flat (a wall, or nothing to carry over), 1 the field runs on, 2 the line lies in this opening, 3 in this doorway or door
    int SidesOf(int s, GridCoord c)
    {
        var code = 0;
        var mine = PanelOn(c);
        for (var k = 0; k < 4; k++)
        {
            var kind = kinds[s] >> (2 * k) & 3;
            if (kind == 0) continue;
            var split = mine != PanelOn(Beside(c, k));
            code |= (split ? (kind == 1 ? 2 : 3) : 1) << (2 * k);
        }
        return code;
    }

    void TablesTick(bool on, Vector3 feet, float dt)
    {
        // the cells round it (and round where it is heading), and those still on their way back
        for (var i = live - 1; i >= 0; i--)
        {
            var s = list[i];
            var c = cells[s];
            if (map.IsBuilt(c) && Mathf.Abs(c.x - window.x) <= Reach && Mathf.Abs(c.y - window.y) <= Reach) continue;
            Drop(s);
            list[i] = list[--live];
            tablesDirty = true;
        }
        if (on && haveA)
        {
            Take(fieldA.Root);
            if (leadOn) Take(fieldL.Root);
        }
        foreach (var c in panelSet) Use(c);
        if (live == 0) return;
        tablesDirty = true;
        var p0 = P0;
        var count = live;
        for (var i = 0; i < count; i++)
        {
            var s = list[i];
            var c = cells[s];
            var d = on ? Dist(c, slide) : float.PositiveInfinity;
            var want = float.IsInfinity(d) ? Far : Mathf.Min(d, Far);
            // it comes as fast as it must and goes back unhurried (a Relay that only stops for a moment does not whip it about)
            path[s] = Mathf.MoveTowards(path[s], want, (want < path[s] ? Mathf.Max(7f, 3f * (path[s] - want)) : Mathf.Max(3f, .5f * (want - path[s]))) * dt);
            even[s] = SquareNumber(s, c, path[s], even[s], even[s] < Far - .01f, dt);
            number[s] = Shown(s, c, number[s], dt);
            // the colour it has lost, for the grey's curve
            var dd = on ? Dist(c) : float.PositiveInfinity;
            if (number[s] < dd && (on || number[s] < p0)) dd = number[s];
            loss[s] = Mathf.MoveTowards(loss[s], float.IsInfinity(dd) ? 0f : Step(0f, 1f, (Alert + 3f - dd) / (Alert + 3f - Core)), 1.5f * dt);
            // its lamps out: the print glows; it comes and goes with a lamp's death and return, never with a flicker
            var lv = lampCells.TryGetValue(c, out var lamp) ? lamp.light : 1f;
            dark[s] = Mathf.MoveTowards(dark[s], on ? Mathf.Clamp01((.35f - lv) / .25f) : 0f, 1.5f * dt);
        }
        for (var i = live - 1; i >= 0; i--)
        {
            var s = list[i];
            if (path[s] >= Far - .01f && number[s] >= Far - .01f && loss[s] <= 0f && dark[s] <= 0f && !panelSet.Contains(cells[s]))
            {
                Drop(s);
                list[i] = list[--live];
                continue;
            }
            var c = cells[s];
            cellsPx[4 * s] = (byte)Mathf.RoundToInt(Mathf.Clamp01(loss[s]) * 255f);
            cellsPx[4 * s + 1] = edges[s];
            cellsPx[4 * s + 2] = (byte)Mathf.RoundToInt(Mathf.Clamp01(dark[s]) * 255f);
            cellsPx[4 * s + 3] = ceiling[s];
            pathPx[2 * s] = number[s];
            pathPx[2 * s + 1] = SidesOf(s, c);
            gapPx[s] = middles[s];
            gapPx[s + Slots] = halves[s];
            lampPx[s] = (byte)Mathf.RoundToInt(Mathf.Clamp01(map.LampLevel(c)) * 255f);
        }
    }

    const int TakeRing = 13;      // cells: the fields reach no farther

    void Take(GridCoord round)
    {
        for (var y = -TakeRing; y <= TakeRing; y++)
            for (var x = -TakeRing; x <= TakeRing; x++)
            {
                var c = new GridCoord(round.x + x, round.y + y);
                var s = Slot(c);
                if (used[s] && cells[s] == c) continue;
                if (Dist(c, slide) < Far) Use(c);
            }
    }

    void Use(GridCoord c)
    {
        var s = Slot(c);
        if (used[s]) return;          // it, or another cell 192 m away that is still easing back
        if (reads <= 0 || Mathf.Abs(c.x - window.x) > Reach || Mathf.Abs(c.y - window.y) > Reach || !map.IsBuilt(c)) return;
        reads--;                      // (the rest of them next frame)
        used[s] = true;
        cells[s] = c;
        path[s] = number[s] = even[s] = Far;
        loss[s] = dark[s] = 0f;
        beats[s] = new Beat { rng = Seed(c, (uint)(clock * 60f)) };
        ReadCell(s, c);
        list[live++] = s;
    }

    /// <summary>The number a place goes by, as the surfaces' line does: bilinear between the cells' middles where the way is open, flat toward a wall.</summary>
    public float NumberAt(Vector3 at) => Between(at, true);
    /// <summary>The Relay's own way to a place (nothing of where it is heading), 40 m and more as 40: what nearer means on the screen.</summary>
    public float BodyAt(Vector3 at) => Between(at, false);

    /// <summary>A square that is black and white to its middle (telemetry, tools).</summary>
    public bool Grey(GridCoord c) => Of(c, true) < P0;

    float Of(GridCoord c, bool numbers)
    {
        if (numbers) { var s = Slot(c); return used[s] && cells[s] == c ? number[s] : Far; }
        var d = BodyDist(c);
        return d > Far ? Far : d;
    }

    float Between(Vector3 at, bool numbers)
    {
        if (map == null) return Far;
        var c = map.CellOf(at);
        var o = map.CellCenter(c);
        var fx = Mathf.Clamp((at.x - o.x) / MapGrid.CellSize, -.5f, .5f);
        var fy = Mathf.Clamp((at.z - o.z) / MapGrid.CellSize, -.5f, .5f);
        int kx = fx >= 0f ? 0 : 1, ky = fy >= 0f ? 2 : 3;
        bool ox = Kind(c, kx) != 0, oy = Kind(c, ky) != 0;
        GridCoord cx = Beside(c, kx), cy = Beside(c, ky);
        var p0 = Of(c, numbers);
        var px = ox ? Of(cx, numbers) : p0;
        var py = oy ? Of(cy, numbers) : p0;
        var pd = px + py - p0;
        if (ox && oy && (Kind(cx, ky) != 0 || Kind(cy, kx) != 0)) pd = Of(Beside(cx, ky), numbers);
        return Mathf.Lerp(Mathf.Lerp(p0, px, Mathf.Abs(fx)), Mathf.Lerp(py, pd, Mathf.Abs(fx)), Mathf.Abs(fy));
    }

    /// <summary>The map's question (the Relay counts as seen in its own dark; the rig's lens): this cell's lamps are out because of it.</summary>
    public bool Dark(GridCoord c) => lampCells.Count > 0 && lampCells.TryGetValue(c, out var lamp) && lamp.light < FrontRoomsMapHunter.RelayLitLevel;

    // ---------------------------------------------------------------- to the pass
    static readonly int CellsId = Shader.PropertyToID("_ZD_Cells"), PathId = Shader.PropertyToID("_ZD_Path"), GapsId = Shader.PropertyToID("_ZD_Gaps"), LampsId = Shader.PropertyToID("_ZD_Lamps"),
        OriginId = Shader.PropertyToID("_ZD_Origin"), WindowId = Shader.PropertyToID("_ZD_Window"), LensId = Shader.PropertyToID("_ZD_Lens"), LensSignId = Shader.PropertyToID("_ZD_LensSign"),
        StyleId = Shader.PropertyToID("_ZD_Style"), LookId = Shader.PropertyToID("_ZD_Look"), Look2Id = Shader.PropertyToID("_ZD_Look2"), EdgeId = Shader.PropertyToID("_ZD_Edge"),
        Edge2Id = Shader.PropertyToID("_ZD_Edge2"), Edge4Id = Shader.PropertyToID("_ZD_Edge4"), Edge5Id = Shader.PropertyToID("_ZD_Edge5"), Edge6Id = Shader.PropertyToID("_ZD_Edge6"),
        TuneAId = Shader.PropertyToID("_ZD_TuneA"), TuneBId = Shader.PropertyToID("_ZD_TuneB"), TuneCId = Shader.PropertyToID("_ZD_TuneC"), BwId = Shader.PropertyToID("_ZD_Bw"), InkId = Shader.PropertyToID("_ZD_Ink"), RelayLId = Shader.PropertyToID("_ZD_RelayL"),
        LiteId = Shader.PropertyToID("_ZD_Lite"), PrintTexId = Shader.PropertyToID("_ZD_PrintTex"), PrintStId = Shader.PropertyToID("_ZD_PrintST"),
        BedNId = Shader.PropertyToID("_SlotBedN"), BedMId = Shader.PropertyToID("_SlotBedM");
    bool bedAlongX;
    float bedTurn = 1f;

    void PushTables()
    {
        if (cellsTex == null) return;
        if (tablesDirty)
        {
            tablesDirty = false;
            cellsTex.SetPixelData(cellsPx, 0); cellsTex.Apply(false);
            pathTex.SetPixelData(pathPx, 0); pathTex.Apply(false);
            gapTex.SetPixelData(gapPx, 0); gapTex.Apply(false);
            lampTex.SetPixelData(lampPx, 0); lampTex.Apply(false);
        }
        var mat = SurfaceMaterial;
        if (mat == null) return;
        var t = FrontRoomsWarnTuning.Active;
        var o = map.transform.position;
        mat.SetTexture(CellsId, cellsTex);
        mat.SetTexture(PathId, pathTex);
        mat.SetTexture(GapsId, gapTex);
        mat.SetTexture(LampsId, lampTex);
        mat.SetVector(OriginId, new Vector4(o.x, o.z, MapGrid.CellSize, live > 0 ? 1f : 0f));
        mat.SetVector(WindowId, new Vector4(window.x, window.y, Reach, 0f));
        mat.SetVector(StyleId, new Vector4(0f, .15f, 0f, 0f));
        mat.SetVector(LookId, new Vector4(3f, 3f, Mathf.Repeat(clock, 600f), 0f));
        mat.SetVector(Look2Id, new Vector4(1f, o.y, 0f, 0f));
        float own = Mathf.Clamp(-1f + 2f * t.ownShare, -1f, 1f), colour = Mathf.Clamp(-1f + 2f * (t.ownShare + t.colourShare), own, 1f);
        mat.SetVector(EdgeId, new Vector4(t.reach, .5f * t.stripWidth, t.linesGap, 0f));
        mat.SetVector(Edge2Id, new Vector4(1f, t.glow, 0f, t.wander));
        mat.SetVector(Edge4Id, new Vector4(FrontRoomsSettings.ReduceFlashing ? 0f : 1f, 2f, t.snow, t.lines));
        mat.SetVector(TuneAId, new Vector4(t.turnWander, Mathf.Max(.05f, t.coastSize), own, colour));
        mat.SetVector(TuneBId, new Vector4(t.redraw, Mathf.Clamp(t.pixelSize, 5f, 300f) * .001f, t.printContrast, t.bwContrast));
        var lite = FrontRoomsHandheld.Active;
        mat.SetVector(BwId, new Vector4(t.bwBlack, t.bwWhite, 1f / Mathf.Max(.1f, t.bwMid), Mathf.Abs(t.bwBlack) + Mathf.Abs(t.bwWhite - 1f) + Mathf.Abs(t.bwMid - 1f) > 1e-4f ? 1f : 0f));
        // (the stripes' ink lies at .469 of the arrows': the power that shows them at printWhite of the arrows' light)
        mat.SetVector(InkId, new Vector4(t.arrowWhite, Mathf.Log(Mathf.Clamp(t.printWhite, .01f, .9f)) / Mathf.Log(.4690416f), Mathf.Max(1f, t.snowSize), Mathf.Clamp(t.snowRate, 1f, 60f)));
        mat.SetVector(TuneCId, new Vector4(t.grille, lite ? 0f : t.relief, t.shine, t.breath));
        mat.SetFloat(LiteId, lite ? 1f : 0f);
        mat.SetVector(RelayLId, RelayLight(out var at, out var level) ? new Vector4(at.x, at.y, at.z, level) : Vector4.zero);
        // which way the pixels on floors and ceilings lie: along the axis the player looks, kept until they have turned 60 degrees off it, then laid anew within half a second
        if (cam != null)
        {
            var f = cam.transform.forward;
            float fx = Mathf.Abs(f.x), fz = Mathf.Abs(f.z);
            if (bedTurn >= 1f && (bedAlongX ? fz > 1.73f * fx : fx > 1.73f * fz)) { bedAlongX = !bedAlongX; bedTurn = 0f; }
        }
        bedTurn = Mathf.Min(1f, bedTurn + Time.deltaTime * 2f);
        mat.SetVector(Edge5Id, new Vector4(90f, bedAlongX ? 1f : 0f, bedTurn, 0f));
        // where the Relay stands: all of its pixels go by it
        var rc = map.CellOf(relayAt);
        var rs = Slot(rc);
        relayLoss = haveA && used[rs] && cells[rs] == rc ? loss[rs] : 0f;
        // the picture the pass sees went through the film look's lens distortion: the depth is read there too
        var stack = UnityEngine.Rendering.VolumeManager.instance.stack;
        var ld = stack != null ? stack.GetComponent<UnityEngine.Rendering.Universal.LensDistortion>() : null;
        if (ld != null && ld.IsActive() && Mathf.Approximately(ld.xMultiplier.value, 1f) && Mathf.Approximately(ld.yMultiplier.value, 1f)
            && (ld.center.value - new Vector2(.5f, .5f)).sqrMagnitude < 1e-8f)
        {
            var theta = Mathf.Deg2Rad * Mathf.Min(160f, 1.6f * Mathf.Max(Mathf.Abs(ld.intensity.value * 100f), 1f));
            mat.SetVector(LensId, new Vector4(1f, ld.intensity.value >= 0f ? theta : 1f / theta, 2f * Mathf.Tan(theta * .5f), 1f / Mathf.Max(.01f, ld.scale.value)));
            mat.SetFloat(LensSignId, ld.intensity.value >= 0f ? 1f : -1f);
        }
        else mat.SetVector(LensId, Vector4.zero);
    }
    float relayLoss;

    /// <summary>Some of it is in this camera's view: else the surface pass is not drawn at all.</summary>
    bool InView(Camera c)
    {
        if (live == 0) return false;
        GeometryUtility.CalculateFrustumPlanes(c, planes);
        var p0 = P0;
        for (var i = 0; i < live; i++)
        {
            var s = list[i];
            if (number[s] >= p0 + 3.99f) continue;
            var cc = map.CellCenter(cells[s]);
            var h = ceiling[s] / 255f * 8f;
            // its strip reaches out of its openings by less than the neighbour's half
            if (GeometryUtility.TestPlanesAABB(planes, new Bounds(new Vector3(cc.x, cc.y + .5f * h, cc.z), new Vector3(6f, h + .4f, 6f)))) return true;
        }
        return false;
    }
    readonly Plane[] planes = new Plane[6];
}
