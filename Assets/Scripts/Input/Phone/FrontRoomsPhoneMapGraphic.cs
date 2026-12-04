using System.Collections.Generic;
using FrontRooms.Map;
using UnityEngine;
using UnityEngine.UI;

/// <summary>
/// The phone's Map screen as one mesh (交互设计, 2026-12-03; spec player_phone.md section 7, A66): north up, 3 m cells, walls as
/// lines, doors and arches as gaps, windows as double lines; rooms of a read plan outlined, walked rooms filled, the current
/// room lit in inverse; the printed route dashed; the trail through walked rooms' centres; marks for things seen. Only what
/// the records hold is drawn: never the Relay, never a room not read or walked, never a route of the phone's own.
/// Placeholder graphics until 平面视觉 · 信息设计 sets the map language.
/// </summary>
[AddComponentMenu("")]
// uGUI's Graphic no longer requires a CanvasRenderer (Image, RawImage and Text each ask for one themselves). Without it the
// editor hands back a missing-component stand-in and the map threw MissingComponentException every frame, drawing nothing
// (游戏视觉's harness, 12-04 02:29). A player adds the renderer lazily, so this only showed in the editor.
[RequireComponent(typeof(CanvasRenderer))]
public sealed class FrontRoomsPhoneMapGraphic : MaskableGraphic
{
    internal FrontRoomsPhoneFloorRecord Floor;
    /// <summary>The map position (in cells) at the rect's centre.</summary>
    internal Vector2 Centre;
    internal float CellPx = 12f;
    internal Color Ink = Color.black;
    internal Color Field = Color.white;
    /// <summary>The current room lit (only on the floor the player is on).</summary>
    internal bool ShowCurrent = true;
    /// <summary>A PlanGarbled event (A73, 叙事设计 97 section 6): 0..1; one seed per event, so the wrong picture stands still.</summary>
    internal float Garble;
    internal int GarbleSeed;
    /// <summary>Where the event's stray lines stand, in map cells, and how far they spread: fixed when the event starts, so a
    /// pan or a zoom never redraws a different wrong picture (review 12-03).</summary>
    internal Vector2 GarbleAnchor, GarbleSpread;

    readonly List<GridCoord> visible = new List<GridCoord>();
    readonly HashSet<GridCoord> currentCells = new HashSet<GridCoord>();
    readonly HashSet<GridCoord> roomMarkCells = new HashSet<GridCoord>();
    Rect r;

    protected override void OnPopulateMesh(VertexHelper vh)
    {
        vh.Clear();
        var f = Floor;
        if (f == null || f.Cells.Count == 0 || CellPx <= .5f) return;
        r = rectTransform.rect;
        var halfX = r.width * .5f / CellPx + 1.5f;
        var halfY = r.height * .5f / CellPx + 1.5f;
        var minX = Mathf.FloorToInt(Centre.x - halfX);
        var maxX = Mathf.CeilToInt(Centre.x + halfX);
        var minY = Mathf.FloorToInt(Centre.y - halfY);
        var maxY = Mathf.CeilToInt(Centre.y + halfY);

        visible.Clear();
        foreach (var c in f.Cells.Keys)
            if (c.x >= minX && c.x <= maxX && c.y >= minY && c.y <= maxY) visible.Add(c);

        currentCells.Clear();
        if (ShowCurrent && f.HasCurrent)
        {
            var list = f.CellsOfRoom(f.CurrentRoom);
            for (var i = 0; i < list.Count; i++) currentCells.Add(list[i]);
        }

        var wall = Mathf.Max(1f, Mathf.Round(CellPx * .12f));
        var soft = new Color(Ink.r, Ink.g, Ink.b, Ink.a * .16f);
        var planInk = new Color(Ink.r, Ink.g, Ink.b, Ink.a * .82f);

        // 1. Walked rooms filled; 2. the current room lit (inverse).
        for (var i = 0; i < visible.Count; i++)
        {
            var c = visible[i];
            if (currentCells.Contains(c)) continue;
            if (!f.WalkedCells.Contains(c)) continue;
            CellQuad(vh, c, 0f, soft);
        }
        foreach (var c in currentCells)
            if (c.x >= minX && c.x <= maxX && c.y >= minY && c.y <= maxY) CellQuad(vh, c, 0f, Ink);

        // 3. Walls, doors, arches and windows: each edge once (east and north from its own cell; west and south only where
        // the neighbour is unknown).
        for (var i = 0; i < visible.Count; i++)
        {
            var c = visible[i];
            var cell = f.Cells[c];
            var ink = f.WalkedCells.Contains(c) ? Ink : planInk;
            for (var side = 0; side < 4; side++)
            {
                var n = Neighbour(c, side);
                if (side >= 2 && f.Cells.ContainsKey(n)) continue;
                var kind = cell.Edge(side);
                if (side < 2)
                {
                    FrontRoomsPhoneCell other;
                    // The stronger of the two sides' words (a plan and a walk can disagree at a border).
                    if (f.Cells.TryGetValue(n, out other)) kind = Stronger(kind, other.Edge(side + 2));
                }
                if (kind == EdgeKind.Open) continue;
                Vector2 a, b;
                EdgeEnds(c, side, out a, out b);
                if (Garble > 0f)
                {
                    // One verdict per edge and event, whichever cell draws it and wherever the view stands (review 12-03: a
                    // random stream in drawing order changed the picture at every pan, and made garbage at every rebuild).
                    int ex, ey, axis;
                    EdgeKey(c, side, out ex, out ey, out axis);
                    if (Hash01(GarbleSeed, ex, ey, axis) < .38f * Garble) continue;
                    var j = new Vector2(Hash01(GarbleSeed, ex, ey, axis + 2) - .5f, Hash01(GarbleSeed, ex, ey, axis + 4) - .5f) * (.7f * Garble);
                    a += j;
                    b += j;
                }
                var inCurrent = currentCells.Contains(c) || currentCells.Contains(n);
                DrawEdge(vh, a, b, kind, wall, ink, inCurrent);
            }
        }

        // 4. The printed route (dashed), 5. the trail, 6. the plan's exits, stairs and YOU ARE HERE, 7. marks.
        DrawRoute(vh, f, Mathf.Max(2f, Mathf.Round(CellPx * .16f)));
        DrawTrail(vh, f, Mathf.Max(1f, Mathf.Round(CellPx * .08f)));
        for (var i = 0; i < f.Exits.Count; i++) ExitGlyph(vh, f.Exits[i]);
        for (var i = 0; i < f.Stairs.Count; i++) StairGlyph(vh, f.Stairs[i]);
        if (f.HasYouAreHere) HereGlyph(vh, f.YouAreHere);
        roomMarkCells.Clear();
        for (var i = 0; i < f.Marks.Count; i++)
        {
            var m = f.Marks[i];
            GridCoord at;
            switch (m.kind)
            {
                case FrontRoomsPhoneMark.Exit: ExitGlyph(vh, m.cell); break;
                case FrontRoomsPhoneMark.StairDoor: StairGlyph(vh, m.cell); break;
                case FrontRoomsPhoneMark.LockedDoor: LockGlyph(vh, m.cell); break;
                case FrontRoomsPhoneMark.Station: if (RoomMarkCell(f, m.cell, out at)) StationGlyph(vh, at); break;
                case FrontRoomsPhoneMark.DocumentSource: if (RoomMarkCell(f, m.cell, out at)) PageGlyph(vh, at); break;
            }
        }
        if (Garble > .01f)
        {
            // A few lines that are not there, standing on the map where the event put them.
            for (var k = 0; k < 6; k++)
            {
                var p = GarbleAnchor + new Vector2((Hash01(GarbleSeed, k, 0, 7) - .5f) * 2f * GarbleSpread.x, (Hash01(GarbleSeed, k, 1, 7) - .5f) * 2f * GarbleSpread.y);
                var length = 1f + Hash01(GarbleSeed, k, 2, 7) * 3f;
                var q = p + (Hash01(GarbleSeed, k, 3, 7) < .5f ? new Vector2(length, 0f) : new Vector2(0f, length));
                Segment(vh, p, q, wall, new Color(Ink.r, Ink.g, Ink.b, Ink.a * Garble));
            }
        }
    }

    // ------------------------------------------------------------------ geometry

    /// <summary>An edge by the line it lies on: x and y of its low end and its axis (0 upright, 1 level), the same from
    /// either of its cells.</summary>
    static void EdgeKey(GridCoord c, int side, out int x, out int y, out int axis)
    {
        x = side == 0 ? c.x + 1 : c.x;
        y = side == 1 ? c.y + 1 : c.y;
        axis = side == 0 || side == 2 ? 0 : 1;
    }

    /// <summary>A fixed 0..1 for (seed, x, y, salt): no allocation, the same answer on every redraw.</summary>
    static float Hash01(int seed, int x, int y, int salt)
    {
        unchecked
        {
            var h = (uint)seed * 0x9E3779B1u;
            h ^= (uint)x * 0x85EBCA77u;
            h = (h << 13) | (h >> 19);
            h ^= (uint)y * 0xC2B2AE3Du;
            h = (h << 17) | (h >> 15);
            h ^= (uint)salt * 0x27D4EB2Fu;
            h ^= h >> 16;
            h *= 0x7FEB352Du;
            h ^= h >> 15;
            h *= 0x846CA68Bu;
            h ^= h >> 16;
            return (h & 0xFFFFFFu) / 16777216f;
        }
    }

    static GridCoord Neighbour(GridCoord c, int side) =>
        side == 0 ? new GridCoord(c.x + 1, c.y) : side == 1 ? new GridCoord(c.x, c.y + 1) : side == 2 ? new GridCoord(c.x - 1, c.y) : new GridCoord(c.x, c.y - 1);

    static void EdgeEnds(GridCoord c, int side, out Vector2 a, out Vector2 b)
    {
        switch (side)
        {
            case 0: a = new Vector2(c.x + 1, c.y); b = new Vector2(c.x + 1, c.y + 1); break;
            case 1: a = new Vector2(c.x, c.y + 1); b = new Vector2(c.x + 1, c.y + 1); break;
            case 2: a = new Vector2(c.x, c.y); b = new Vector2(c.x, c.y + 1); break;
            default: a = new Vector2(c.x, c.y); b = new Vector2(c.x + 1, c.y); break;
        }
    }

    static EdgeKind Stronger(EdgeKind a, EdgeKind b) => Rank(a) >= Rank(b) ? a : b;

    static int Rank(EdgeKind k)
    {
        switch (k)
        {
            case EdgeKind.Wall: return 4;
            case EdgeKind.Window: return 3;
            case EdgeKind.Door: return 2;
            case EdgeKind.Arch: return 1;
            default: return 0;
        }
    }

    /// <summary>A map position (cells) to this rect's local pixels, on whole pixels.</summary>
    Vector2 P(Vector2 m)
    {
        var x = (m.x - Centre.x) * CellPx;
        var y = (m.y - Centre.y) * CellPx;
        return new Vector2(Mathf.Round(x - r.xMin) + r.xMin, Mathf.Round(y - r.yMin) + r.yMin);
    }

    Vector2 PRaw(Vector2 m) => new Vector2((m.x - Centre.x) * CellPx, (m.y - Centre.y) * CellPx);

    void CellQuad(VertexHelper vh, GridCoord c, float inset, Color col)
    {
        var a = P(new Vector2(c.x + inset, c.y + inset));
        var b = P(new Vector2(c.x + 1 - inset, c.y + 1 - inset));
        Fill(vh, a.x, a.y, b.x, b.y, col);
    }

    void Box(VertexHelper vh, GridCoord c, float x0, float y0, float x1, float y1, Color col)
    {
        var a = P(new Vector2(c.x + x0, c.y + y0));
        var b = P(new Vector2(c.x + x1, c.y + y1));
        if (b.x - a.x < 1f) b.x = a.x + 1f;
        if (b.y - a.y < 1f) b.y = a.y + 1f;
        Fill(vh, a.x, a.y, b.x, b.y, col);
    }

    static void Fill(VertexHelper vh, float x0, float y0, float x1, float y1, Color col)
    {
        var i = vh.currentVertCount;
        Color32 c = col;
        vh.AddVert(new Vector3(x0, y0), c, Vector4.zero);
        vh.AddVert(new Vector3(x0, y1), c, Vector4.zero);
        vh.AddVert(new Vector3(x1, y1), c, Vector4.zero);
        vh.AddVert(new Vector3(x1, y0), c, Vector4.zero);
        vh.AddTriangle(i, i + 1, i + 2);
        vh.AddTriangle(i + 2, i + 3, i);
    }

    /// <summary>A line of <paramref name="thickness"/> pixels between two map positions; axis-aligned ones land on whole pixels.</summary>
    void Segment(VertexHelper vh, Vector2 ma, Vector2 mb, float thickness, Color col)
    {
        var a = P(ma);
        var b = P(mb);
        var h = thickness * .5f;
        if (Mathf.Abs(a.y - b.y) < .01f)
        {
            var y0 = Mathf.Round(a.y - h);
            Fill(vh, Mathf.Min(a.x, b.x) - h, y0, Mathf.Max(a.x, b.x) + h, y0 + thickness, col);
            return;
        }
        if (Mathf.Abs(a.x - b.x) < .01f)
        {
            var x0 = Mathf.Round(a.x - h);
            Fill(vh, x0, Mathf.Min(a.y, b.y) - h, x0 + thickness, Mathf.Max(a.y, b.y) + h, col);
            return;
        }
        a = PRaw(ma);
        b = PRaw(mb);
        var d = (b - a).normalized;
        var n = new Vector2(-d.y, d.x) * h;
        var i = vh.currentVertCount;
        Color32 c = col;
        vh.AddVert(a - n, c, Vector4.zero);
        vh.AddVert(a + n, c, Vector4.zero);
        vh.AddVert(b + n, c, Vector4.zero);
        vh.AddVert(b - n, c, Vector4.zero);
        vh.AddTriangle(i, i + 1, i + 2);
        vh.AddTriangle(i + 2, i + 3, i);
    }

    void Triangle(VertexHelper vh, Vector2 ma, Vector2 mb, Vector2 mc, Color col)
    {
        var i = vh.currentVertCount;
        Color32 c = col;
        vh.AddVert(PRaw(ma), c, Vector4.zero);
        vh.AddVert(PRaw(mb), c, Vector4.zero);
        vh.AddVert(PRaw(mc), c, Vector4.zero);
        vh.AddTriangle(i, i + 1, i + 2);
    }

    void DrawEdge(VertexHelper vh, Vector2 a, Vector2 b, EdgeKind kind, float wall, Color ink, bool inCurrent)
    {
        switch (kind)
        {
            case EdgeKind.Wall:
                Segment(vh, a, b, wall, ink);
                break;
            case EdgeKind.Door:
            case EdgeKind.Arch:
            {
                var stub = kind == EdgeKind.Door ? .24f : .12f;
                Segment(vh, a, Vector2.Lerp(a, b, stub), wall, ink);
                Segment(vh, Vector2.Lerp(a, b, 1f - stub), b, wall, ink);
                // On the lit room's dark block the gap is drawn in the backlight's colour, so its doors still read.
                if (inCurrent) Segment(vh, Vector2.Lerp(a, b, stub + .04f), Vector2.Lerp(a, b, 1f - stub - .04f), wall, Field);
                break;
            }
            case EdgeKind.Window:
            {
                var d = b - a;
                var n = new Vector2(-d.y, d.x).normalized * (wall * .9f / Mathf.Max(1f, CellPx));
                var thin = Mathf.Max(1f, Mathf.Round(wall * .6f));
                var col = inCurrent ? Field : ink;
                Segment(vh, a + n, b + n, thin, col);
                Segment(vh, a - n, b - n, thin, col);
                // The wall's ends either side of the glass.
                Segment(vh, a, Vector2.Lerp(a, b, .08f), wall, ink);
                Segment(vh, Vector2.Lerp(a, b, .92f), b, wall, ink);
                break;
            }
        }
    }

    Color On(GridCoord cell, Color normal) => currentCells.Contains(cell) ? Field : normal;

    Color OnPoint(Vector2 m, Color normal) => On(new GridCoord(Mathf.FloorToInt(m.x), Mathf.FloorToInt(m.y)), normal);

    void DrawRoute(VertexHelper vh, FrontRoomsPhoneFloorRecord f, float thickness)
    {
        if (f.Route.Count < 2) return;
        const float dash = .46f, gap = .3f;
        var phase = 0f;
        for (var i = 0; i + 1 < f.Route.Count; i++)
        {
            var a = new Vector2(f.Route[i].x + .5f, f.Route[i].y + .5f);
            var b = new Vector2(f.Route[i + 1].x + .5f, f.Route[i + 1].y + .5f);
            var length = Vector2.Distance(a, b);
            if (length < .001f) continue;
            var dir = (b - a) / length;
            var t = 0f;
            while (t < length)
            {
                var inDash = phase < dash;
                var left = inDash ? dash - phase : dash + gap - phase;
                var step = Mathf.Min(left, length - t);
                if (inDash && step > .02f)
                {
                    var p = a + dir * t;
                    var q = a + dir * (t + step);
                    Segment(vh, p, q, thickness, OnPoint((p + q) * .5f, Ink));
                }
                t += step;
                phase += step;
                if (phase >= dash + gap - .0001f) phase = 0f;
            }
        }
        if (!f.RouteContinues) return;
        // The route runs on past the paper: an arrowhead at its end, along its last leg (a placeholder until 信息设计's map
        // language lands).
        var n = f.Route.Count;
        var end = new Vector2(f.Route[n - 1].x + .5f, f.Route[n - 1].y + .5f);
        for (var k = n - 2; k >= 0; k--)
        {
            var prev = new Vector2(f.Route[k].x + .5f, f.Route[k].y + .5f);
            var d = end - prev;
            if (d.sqrMagnitude < .0001f) continue;
            d.Normalize();
            var side = new Vector2(-d.y, d.x);
            var back = end - d * .04f;
            Triangle(vh, end + d * .44f, back + side * .27f, back - side * .27f, OnPoint(end, Ink));
            break;
        }
    }

    void DrawTrail(VertexHelper vh, FrontRoomsPhoneFloorRecord f, float thickness)
    {
        if (f.Trail.Count == 0) return;
        var col = new Color(Ink.r, Ink.g, Ink.b, Ink.a * .55f);
        var dot = Mathf.Max(2f, Mathf.Round(CellPx * .22f));
        Vector2 last = Vector2.zero;
        var has = false;
        for (var i = 0; i < f.Trail.Count; i++)
        {
            Vector2 c;
            if (!f.TryRoomCentre(f.Trail[i], out c)) continue;
            if (has && (c - last).sqrMagnitude > .0001f) Segment(vh, last, c, thickness, OnPoint((last + c) * .5f, col));
            var p = P(c);
            var h = dot * .5f;
            Fill(vh, Mathf.Round(p.x - h), Mathf.Round(p.y - h), Mathf.Round(p.x - h) + dot, Mathf.Round(p.y - h) + dot, OnPoint(c, col));
            last = c;
            has = true;
        }
    }

    /// <summary>Where a room-level mark stands. Station and DocumentSource name a room (its id, as EnterRoom gives it: the
    /// phone knows the room, never the spot), so the glyph takes the room's known cell nearest its middle that no other
    /// room mark took. False while the room has no known cell: nothing unseen is drawn.</summary>
    bool RoomMarkCell(FrontRoomsPhoneFloorRecord f, GridCoord room, out GridCoord at)
    {
        at = default(GridCoord);
        Vector2 middle;
        if (!f.TryRoomCentre(room, out middle)) return false;
        var cells = f.CellsOfRoom(room);
        var best = float.MaxValue;
        for (var i = 0; i < cells.Count; i++)
        {
            var d = (new Vector2(cells[i].x + .5f, cells[i].y + .5f) - middle).sqrMagnitude;
            if (roomMarkCells.Contains(cells[i])) d += 1e6f;
            if (d < best)
            {
                best = d;
                at = cells[i];
            }
        }
        if (best == float.MaxValue) return false;
        roomMarkCells.Add(at);
        return true;
    }

    void ExitGlyph(VertexHelper vh, GridCoord c)
    {
        var ink = On(c, Ink);
        var field = On(c, Ink) == Ink ? Field : Ink;
        Box(vh, c, .14f, .14f, .86f, .86f, ink);
        Box(vh, c, .3f, .3f, .7f, .7f, field);
        Box(vh, c, .4f, .4f, .6f, .6f, ink);
    }

    void StairGlyph(VertexHelper vh, GridCoord c)
    {
        var ink = On(c, Ink);
        Box(vh, c, .2f, .2f, .8f, .32f, ink);
        Box(vh, c, .2f, .32f, .32f, .8f, ink);
        Box(vh, c, .32f, .44f, .8f, .56f, ink);
        Box(vh, c, .56f, .56f, .68f, .8f, ink);
        Box(vh, c, .56f, .68f, .8f, .8f, ink);
    }

    void HereGlyph(VertexHelper vh, GridCoord c)
    {
        var ink = On(c, Ink);
        var m = new Vector2(c.x + .5f, c.y + .5f);
        const float s = .36f;
        Triangle(vh, m + new Vector2(0f, s), m + new Vector2(s, 0f), m + new Vector2(0f, -s), ink);
        Triangle(vh, m + new Vector2(0f, -s), m + new Vector2(-s, 0f), m + new Vector2(0f, s), ink);
    }

    void LockGlyph(VertexHelper vh, GridCoord c)
    {
        var ink = On(c, Ink);
        Box(vh, c, .3f, .22f, .7f, .54f, ink);
        Box(vh, c, .36f, .54f, .44f, .74f, ink);
        Box(vh, c, .56f, .54f, .64f, .74f, ink);
        Box(vh, c, .36f, .74f, .64f, .8f, ink);
    }

    void StationGlyph(VertexHelper vh, GridCoord c)
    {
        var ink = On(c, Ink);
        Box(vh, c, .18f, .18f, .82f, .26f, ink);
        Box(vh, c, .18f, .74f, .82f, .82f, ink);
        Box(vh, c, .18f, .26f, .26f, .74f, ink);
        Box(vh, c, .74f, .26f, .82f, .74f, ink);
        Box(vh, c, .46f, .34f, .54f, .66f, ink);
        Box(vh, c, .34f, .46f, .66f, .54f, ink);
    }

    void PageGlyph(VertexHelper vh, GridCoord c)
    {
        var ink = On(c, Ink);
        Box(vh, c, .28f, .18f, .72f, .24f, ink);
        Box(vh, c, .28f, .24f, .34f, .82f, ink);
        Box(vh, c, .66f, .24f, .72f, .68f, ink);
        Box(vh, c, .34f, .76f, .58f, .82f, ink);
        Box(vh, c, .4f, .44f, .6f, .48f, ink);
        Box(vh, c, .4f, .56f, .6f, .6f, ink);
    }
}
