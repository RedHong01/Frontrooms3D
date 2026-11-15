using System;
using System.Collections.Generic;
using FrontRooms.Map;
using UnityEngine;

/// <summary>
/// C, an evacuation plan of where you are (20_design.md section 8; Red 2026-11-12 21:26 PST "C+D"; MAP_GENERATION.md
/// "Lost-player help"): the map's rules for WHERE a live sheet hangs and WHEN it may be hung, moved, counted as seen or taken
/// down. The drawing is 游戏视觉's (FrontRoomsEgressSheet.Hang); the map chooses the wall and fills the input
/// (FrontRoomsMapWorld.LostSheet.cs), and FrontRoomsLostSheetDirector runs it in play.
/// - Where: the room the player is heading into (one opening off their room set, picked by heading with hysteresis), on a plain
///   wall that faces the way in (the reader looks along the way in), 1.5-4 m from the opening and within 45 degrees of it,
///   frame centre 1.56 m up; no window, arch or door on the wall line or the cell's side edges within 1 m of the frame; no door
///   sweep (either side, any door of the cell and its two neighbours along the wall) over the 1.2 x 1.0 m keep-clear rect; never
///   in the station, X, the start area, a pool cell or a module room; the calm route must reach the reader's cell.
/// - When: SheetCadence (stage 2, then 360 m more lost walking after each seen sheet), SheetLatch (seen = Ready, in view, within
///   6 m for 3 frames, then for good), MayRemove (a sheet goes only out of view, and once glimpsed only out of sight).
/// Plain rules on map-local metres and cells: the same on desktop, iPhone, iPad and WebGL. Salt 271 is new (the replan's 263, 269).
/// </summary>
public static class FrontRoomsLostSheet
{
    // ---------- values (design.txt section 7; the playtest tunes them) ----------

    /// <summary>Lost metres (the watch's walk without a new best) between a seen sheet and the next one; the first comes at stage 2.</summary>
    public const float NextSheetWalked = 360f;
    /// <summary>The director's slow tick (hang, move, withdraw); the seen test runs every frame.</summary>
    public const float TickSeconds = .25f;
    /// <summary>The frame's distance from the opening's crossing point, and the cone round the way in.</summary>
    public const float MinMetres = 1.5f, MaxMetres = 4f, ConeDegrees = 45f;
    /// <summary>The frame along the wall from the edge's middle (+ = the reader's right), centre first.</summary>
    public static readonly float[] Alongs = { 0f, -.5f, .5f };
    /// <summary>No window, arch or door within this of the frame's sides (the wall line and the cell's side edges).</summary>
    public const float OpeningClear = 1f;
    /// <summary>A door's sweep: a quarter disc at its hinge, the leaf's width plus this.</summary>
    public const float SweepMargin = .05f;
    /// <summary>The keep-clear box in front of the frame: along the wall, out from the face, and its band of height.</summary>
    public const float ClearAlong = 1.2f, ClearDeep = 1f, ClearBottom = .1f, ClearTop = 2.1f;
    /// <summary>The box starts this far off the face (the wall and its base trim are not furniture).</summary>
    public const float ClearOffFace = .03f;
    /// <summary>No outlet, switch or jack within this of the frame's wall rect.</summary>
    public const float FixtureMargin = .1f;
    /// <summary>Seen: Ready, in view and this near for this many frames in a row.</summary>
    public const float SeenMetres = 6f;
    public const int SeenFrames = 3;
    /// <summary>The seen test's cheap pre-test: farther than this is never seen.</summary>
    public const float SeenPreTestMetres = 12f;
    /// <summary>Moves: at least this long apart, at most this many per sheet.</summary>
    public const float MoveEvery = 1.5f;
    public const int MaxMoves = 12;
    /// <summary>Seen sheets kept to hang again after a same-revision rebuild, per floor (oldest out).</summary>
    public const int MaxSnapshots = 8;
    /// <summary>The handed route's longest walk (cells).</summary>
    public const int RouteMax = 256;
    /// <summary>The heading: a body faster than this walks where it moves, else where it looks. The opening ahead: within 70 degrees.</summary>
    public const float MovingSpeed = .5f;
    public const float PredictCosine = .34202f;
    public const float PredictMetreWeight = .05f;
    /// <summary>A new predicted opening must win by this for this long.</summary>
    public const float PredictWin = .15f, PredictHoldSeconds = .5f;
    /// <summary>The tie-break's salt (new; the replan's 263 and 269 stay theirs).</summary>
    public const int Salt = 271;
    /// <summary>The ideal distance from the opening (the ranking's second key).</summary>
    public const float IdealMetres = 2.5f;
    /// <summary>The 9 sample points sit this far out from the face.</summary>
    public const float SampleOffFace = .01f;

    // The frame as hung (FrontRoomsPlacard): its face centre height, size, and the wall's half thickness plus the proud gap.
    public static float CentreHeight => FrontRoomsPlacard.CentreHeight;
    public static Vector2 FrameSize => FrontRoomsPlacard.FrameSize;
    public const float Proud = .0005f;

    // ---------- the map as the rules read it ----------

    /// <summary>What the wall rule reads (the live map: FrontRoomsMapWorld.SheetCells; tests: a plain grid).</summary>
    public interface ICells
    {
        /// <summary>A built map cell (not reserved).</summary>
        bool IsBuilt(GridCoord c);
        /// <summary>The edge as built (EffectiveEdge where both chunks stand; the seed's border rule toward a chunk not built).</summary>
        EdgeKind Edge(GridCoord a, GridCoord b);
        /// <summary>A way in for the player: an Open or Arch edge, or a Door not locked against them.</summary>
        bool Passable(GridCoord a, GridCoord b);
        /// <summary>Why this cell's room may not hold a sheet (the station, X, the start area, a pool cell, a module room), or null.</summary>
        string Excluded(GridCoord c);
        /// <summary>"Your room" (FrontRoomsWayfinding.RoomSet).</summary>
        void Room(GridCoord c, List<GridCoord> into);
        /// <summary>Where to cross from a into b, map-local XZ metres.</summary>
        Vector2 Crossing(GridCoord a, GridCoord b);
        /// <summary>A Door, Arch or Window edge's opening along the edge from its west / south end, metres.</summary>
        bool Opening(GridCoord a, GridCoord b, out float from, out float to);
        /// <summary>A door's hinge at the edge's high end (north jamb of an east edge, east jamb of a north edge).</summary>
        bool HingeHigh(GridCoord a, GridCoord b);
        /// <summary>The calm route reaches the cell (or it is the goal).</summary>
        bool Routed(GridCoord c);
        /// <summary>The floor seed (the tie-break).</summary>
        int Seed { get; }
    }

    /// <summary>One opening off the player's room: from a (in it) into b (the next room), with its prediction score.</summary>
    public struct Opening
    {
        public GridCoord a, b;
        public int dir;
        public Vector2 crossing;
        public float score, metres;
        public bool ahead;
    }

    /// <summary>One wall spot for a sheet.</summary>
    public struct Spot
    {
        /// <summary>The reader's cell, the wall's side of it (0 E, 1 N, 2 W, 3 S) and the frame's offset along the wall.</summary>
        public GridCoord cell;
        public int dir;
        public float along;
        /// <summary>The opening it was found through: from (the player's room) into (the sheet's room).</summary>
        public GridCoord from, into;
        /// <summary>The frame's face centre, map-local XZ; its distance and angle from the opening's crossing point.</summary>
        public Vector2 centre;
        public float metres, degrees;
        public uint hash;
        /// <summary>The opening's rank (0 = the predicted one).</summary>
        public int rank;
        public bool valid;
        public bool SameWall(Spot o) => valid && o.valid && cell == o.cell && dir == o.dir && Mathf.Abs(along - o.along) < .01f;
        public override string ToString() => valid ? cell + " wall " + "ENWS"[dir] + " along " + along.ToString("0.0") : "none";
    }

    public static int DirX(int k) => FrontRoomsWayfinding.DirX[k];
    public static int DirY(int k) => FrontRoomsWayfinding.DirY[k];
    public static GridCoord Step(GridCoord c, int k) => new GridCoord(c.x + DirX(k), c.y + DirY(k));
    static int DirOf(GridCoord a, GridCoord b) => b.x > a.x ? 0 : b.y > a.y ? 1 : b.x < a.x ? 2 : 3;

    /// <summary>Map-local XZ of a cell's centre.</summary>
    public static Vector2 CellCentre(GridCoord c) => new Vector2((c.x + .5f) * MapGrid.CellSize, (c.y + .5f) * MapGrid.CellSize);
    /// <summary>Into the wall on side k (XZ).</summary>
    public static Vector2 Into(int k) => new Vector2(DirX(k), DirY(k));
    /// <summary>The reader's right facing side k (XZ).</summary>
    public static Vector2 Right(int k) => new Vector2(DirY(k), -DirX(k));

    /// <summary>The frame's face centre, map-local XZ: the wall face of side k of c, `along` to the reader's right.</summary>
    public static Vector2 FaceCentre(GridCoord c, int k, float along) =>
        CellCentre(c) + Into(k) * (MapGrid.CellSize * .5f - ModuleUnits.WallHalf - Proud) + Right(k) * along;

    /// <summary>The frame's world pose on a map: origin its face centre, +Z out of the wall into the cell (FrontRoomsPlacard.Spot's frame).</summary>
    public static void Pose(Transform map, GridCoord c, int k, float along, out Vector3 position, out Quaternion rotation)
    {
        var f = FaceCentre(c, k, along);
        var local = new Vector3(f.x, CentreHeight, f.y);
        var n = new Vector3(DirX(k), 0f, DirY(k));
        position = map != null ? map.TransformPoint(local) : local;
        rotation = (map != null ? map.rotation : Quaternion.identity) * Quaternion.LookRotation(-n, Vector3.up);
    }

    // ---------- where: the openings and the predicted one ----------

    static readonly List<GridCoord> roomA = new List<GridCoord>(16), roomB = new List<GridCoord>(16);
    static readonly HashSet<GridCoord> inA = new HashSet<GridCoord>();

    /// <summary>
    /// The openings off the player's room (built, not reserved, a way in, the next room not this one), each scored by heading:
    /// dot(v / |v|, h) - 0.05 |v| with v from the eye to the crossing (flat); `ahead` when the dot is at least cos 70. Sorted
    /// best first (ties by cell). The next room's own exclusions are read later (Walls), so a refused room still steers.
    /// </summary>
    public static void Openings(ICells cells, GridCoord player, Vector2 eye, Vector2 heading, List<Opening> into)
    {
        into.Clear();
        if (!cells.IsBuilt(player)) return;
        cells.Room(player, roomA);
        inA.Clear();
        foreach (var c in roomA) inA.Add(c);
        var h = heading.sqrMagnitude > 1e-6f ? heading.normalized : Vector2.zero;
        foreach (var a in roomA)
        for (var k = 0; k < 4; k++)
        {
            var b = Step(a, k);
            if (inA.Contains(b) || !cells.IsBuilt(b) || !cells.Passable(a, b)) continue;
            var o = cells.Crossing(a, b);
            if (float.IsNaN(o.x) || float.IsInfinity(o.x)) continue;
            var v = o - eye;
            var m = v.magnitude;
            var dot = m > 1e-4f ? Vector2.Dot(v / m, h) : 1f;
            into.Add(new Opening { a = a, b = b, dir = k, crossing = o, metres = m, score = dot - PredictMetreWeight * m, ahead = dot >= PredictCosine });
        }
        into.Sort(CompareOpenings);
    }

    static int CompareOpenings(Opening x, Opening y)
    {
        if (x.ahead != y.ahead) return x.ahead ? -1 : 1;
        if (x.ahead && Mathf.Abs(x.score - y.score) > 1e-5f) return y.score.CompareTo(x.score);
        if (!x.ahead && Mathf.Abs(x.metres - y.metres) > 1e-5f) return x.metres.CompareTo(y.metres);
        if (x.a.x != y.a.x) return x.a.x.CompareTo(y.a.x);
        if (x.a.y != y.a.y) return x.a.y.CompareTo(y.a.y);
        return x.dir.CompareTo(y.dir);
    }

    /// <summary>The predicted opening with hysteresis: a new best must win by PredictWin for PredictHoldSeconds.</summary>
    public sealed class Predictor
    {
        public bool Has { get; private set; }
        public GridCoord A { get; private set; }
        public GridCoord B { get; private set; }
        bool challenger;
        GridCoord ca, cb;
        float since;

        public void Reset() { Has = challenger = false; }

        /// <summary>Feed this tick's openings (sorted by Openings); returns the index of the predicted one in the list, or -1.</summary>
        public int Update(List<Opening> openings, float now)
        {
            if (openings.Count == 0) { Reset(); return -1; }
            var best = openings[0];
            var held = -1;
            if (Has) for (var i = 0; i < openings.Count; i++) if (openings[i].a == A && openings[i].b == B) { held = i; break; }
            if (held < 0 || held == 0)
            {
                // Nothing held, the held one gone (the player walked into another room), or the held one is still the best.
                A = best.a; B = best.b; Has = true; challenger = false;
                return 0;
            }
            var h = openings[held];
            var wins = best.ahead && (!h.ahead || best.score >= h.score + PredictWin);
            if (!wins) { challenger = false; return held; }
            if (!challenger || ca != best.a || cb != best.b) { challenger = true; ca = best.a; cb = best.b; since = now; return held; }
            if (now - since < PredictHoldSeconds) return held;
            A = best.a; B = best.b; challenger = false;
            return 0;
        }
    }

    // ---------- where: the walls of the next room ----------

    /// <summary>
    /// The wall spots of the room behind one opening that pass every rule the map can read without physics or an eye (design
    /// 2.3-2.4): plain walls facing the way in, the distance and cone from the crossing point, no opening within OpeningClear,
    /// no door sweep over the keep-clear rect, the room allowed, the route reaching the cell. Appended to `into` with `rank`;
    /// returns the room's refusal reason when it has none (else null).
    /// </summary>
    public static string Walls(ICells cells, Opening o, int rank, List<Spot> into)
    {
        cells.Room(o.b, roomB);
        if (roomB.Count == 0) return "the next room is not built";
        foreach (var c in roomB)
        {
            var why = cells.Excluded(c);
            if (why != null) return why;
        }
        var k = o.dir;
        var d = Into(k);
        var before = into.Count;
        foreach (var c in roomB)
        {
            var wallCell = Step(c, k);
            if (cells.Edge(c, wallCell) != EdgeKind.Wall) continue;
            if (!cells.Routed(c)) continue;
            foreach (var along in Alongs)
            {
                var s = FaceCentre(c, k, along);
                var v = s - o.crossing;
                var m = v.magnitude;
                if (m < MinMetres || m > MaxMetres) continue;
                var deg = Vector2.Angle(v, d);
                if (deg > ConeDegrees) continue;
                if (!OpeningsClear(cells, c, k, along)) continue;
                if (!SweepsClear(cells, c, k, along)) continue;
                into.Add(new Spot
                {
                    cell = c, dir = k, along = along, from = o.a, into = o.b, centre = s, metres = m, degrees = deg, rank = rank, valid = true,
                    hash = MapHash.Hash(cells.Seed, c.x * 4 + k, c.y, Salt) ^ (uint)Mathf.RoundToInt(along * 2f + 1f),
                });
            }
        }
        if (into.Count > before) into.Sort(before, into.Count - before, SpotOrder.Instance);
        return into.Count > before ? null : "no plain wall faces the way in";
    }

    sealed class SpotOrder : IComparer<Spot>
    {
        public static readonly SpotOrder Instance = new SpotOrder();
        public int Compare(Spot x, Spot y)
        {
            if (x.rank != y.rank) return x.rank.CompareTo(y.rank);
            if (Mathf.Abs(x.degrees - y.degrees) > .5f) return x.degrees.CompareTo(y.degrees);
            var mx = Mathf.Abs(x.metres - IdealMetres);
            var my = Mathf.Abs(y.metres - IdealMetres);
            if (Mathf.Abs(mx - my) > .01f) return mx.CompareTo(my);
            return x.hash.CompareTo(y.hash);
        }
    }

    // An edge's coordinate axis (+x for a north/south edge, +z for an east/west one) and its west / south end, map-local XZ.
    static void EdgeFrame(GridCoord a, GridCoord b, out GridCoord lo, out Vector2 start, out Vector2 axis)
    {
        lo = a;
        var hi = b;
        if (hi.x < lo.x || hi.y < lo.y) { lo = b; hi = a; }
        var cs = MapGrid.CellSize;
        if (hi.x > lo.x) { start = new Vector2((lo.x + 1) * cs, lo.y * cs); axis = new Vector2(0f, 1f); }
        else { start = new Vector2(lo.x * cs, (lo.y + 1) * cs); axis = new Vector2(1f, 0f); }
    }

    static bool IsOpening(EdgeKind kind) => kind == EdgeKind.Door || kind == EdgeKind.Arch || kind == EdgeKind.Window;

    /// <summary>No window, arch or door on the wall line (the two cells beside c along it) or on c's two side edges within OpeningClear of the frame.</summary>
    public static bool OpeningsClear(ICells cells, GridCoord c, int k, float along)
    {
        var half = FrameSize.x * .5f;
        float left = along - half, right = along + half;
        var r = Right(k);
        var rk = r.x > .5f ? 0 : r.y > .5f ? 1 : r.x < -.5f ? 2 : 3;
        var lk = (rk + 2) & 3;
        var cs = MapGrid.CellSize;
        var cc = CellCentre(c);
        // The wall line: the same side of the cells to the reader's right and left.
        for (var m = -1; m <= 1; m += 2)
        {
            var n = Step(c, m > 0 ? rk : lk);
            var w = Step(n, k);
            if (!IsOpening(cells.Edge(n, w))) continue;
            if (!cells.Opening(n, w, out var f, out var t)) { f = 0f; t = cs; }
            EdgeFrame(n, w, out _, out var start, out var axis);
            // Along the reader's right, measured from c's centre.
            var p0 = Vector2.Dot(start + axis * f - cc, r);
            var p1 = Vector2.Dot(start + axis * t - cc, r);
            var lo = Mathf.Min(p0, p1);
            var hi = Mathf.Max(p0, p1);
            var gap = hi < left ? left - hi : lo > right ? lo - right : -1f;
            if (gap < OpeningClear) return false;
        }
        // c's side edges: the opening's nearest point to the frame's side on the wall line.
        var into = Into(k);
        for (var m = -1; m <= 1; m += 2)
        {
            var n = Step(c, m > 0 ? rk : lk);
            if (!IsOpening(cells.Edge(c, n))) continue;
            if (!cells.Opening(c, n, out var f, out var t)) { f = 0f; t = cs; }
            EdgeFrame(c, n, out _, out var start, out var axis);
            // Depth from c's wall line (positive into the room) of both ends of the opening.
            var wallLine = Vector2.Dot(cc + into * (cs * .5f), into);
            var d0 = wallLine - Vector2.Dot(start + axis * f, into);
            var d1 = wallLine - Vector2.Dot(start + axis * t, into);
            var depth = Mathf.Max(0f, Mathf.Min(d0, d1));
            var lateral = cs * .5f - (m > 0 ? right : -left);
            if (lateral < 0f) lateral = 0f;
            if (Mathf.Sqrt(lateral * lateral + depth * depth) < OpeningClear) return false;
        }
        return true;
    }

    /// <summary>
    /// The keep-clear rect (map-local XZ, axis-aligned: walls are): ClearAlong along the wall round the frame, ClearDeep out from
    /// the face.
    /// </summary>
    public static Rect ClearRect(GridCoord c, int k, float along)
    {
        var f = FaceCentre(c, k, along);
        var r = Right(k);
        var o = -Into(k);
        var a = f - r * (ClearAlong * .5f);
        var b = f + r * (ClearAlong * .5f) + o * ClearDeep;
        return Rect.MinMaxRect(Mathf.Min(a.x, b.x), Mathf.Min(a.y, b.y), Mathf.Max(a.x, b.x), Mathf.Max(a.y, b.y));
    }

    static readonly GridCoord[] sweepCells = new GridCoord[3];

    /// <summary>No door of c or of the two cells beside it along the wall sweeps (either way: a door opens away from its opener) over the keep-clear rect.</summary>
    public static bool SweepsClear(ICells cells, GridCoord c, int k, float along)
    {
        var rect = ClearRect(c, k, along);
        var r = Right(k);
        var rk = r.x > .5f ? 0 : r.y > .5f ? 1 : r.x < -.5f ? 2 : 3;
        sweepCells[0] = c;
        sweepCells[1] = Step(c, rk);
        sweepCells[2] = Step(c, (rk + 2) & 3);
        for (var i = 0; i < 3; i++)
        for (var j = 0; j < 4; j++)
        {
            var a = sweepCells[i];
            var b = Step(a, j);
            if (cells.Edge(a, b) != EdgeKind.Door) continue;
            if (SweepHits(rect, a, b, cells.HingeHigh(a, b))) return false;
        }
        return true;
    }

    /// <summary>A door's two quarter discs (radius DoorWidth + SweepMargin at the hinge, between the shut leaf and either side) meet the rect.</summary>
    public static bool SweepHits(Rect rect, GridCoord a, GridCoord b, bool hingeHigh)
    {
        EdgeFrame(a, b, out _, out var start, out var axis);
        var w = ModuleUnits.DoorWidth;
        var cs = MapGrid.CellSize;
        var hinge = start + axis * (cs * .5f + (hingeHigh ? w * .5f : -w * .5f));
        var u = hingeHigh ? -axis : axis;
        var radius = w + SweepMargin;
        for (var side = -1; side <= 1; side += 2)
        {
            var s = new Vector2(-axis.y, axis.x) * side;
            // The rect's corners in the quarter disc.
            for (var q = 0; q < 4; q++)
            {
                var p = new Vector2(q % 2 == 0 ? rect.xMin : rect.xMax, q < 2 ? rect.yMin : rect.yMax) - hinge;
                if (p.sqrMagnitude <= radius * radius && Vector2.Dot(p, u) >= 0f && Vector2.Dot(p, s) >= 0f) return true;
            }
            // The quarter disc's points in the rect (every 0.125 m out, every 7.5 degrees round).
            for (var ri = 1; ri <= 8; ri++)
            for (var ai = 0; ai <= 12; ai++)
            {
                var ang = ai * 7.5f * Mathf.Deg2Rad;
                var p = hinge + (u * Mathf.Cos(ang) + s * Mathf.Sin(ang)) * (radius * ri / 8f);
                if (p.x > rect.xMin && p.x < rect.xMax && p.y > rect.yMin && p.y < rect.yMax) return true;
            }
        }
        return false;
    }

    /// <summary>
    /// Every candidate spot in order: the predicted opening's room first (rank 0), then the other openings by score. `refusals`
    /// counts each room's refusal (tools and the "none fits" line).
    /// </summary>
    public static void Candidates(ICells cells, List<Opening> openings, int predicted, List<Spot> into, Dictionary<string, int> refusals)
    {
        into.Clear();
        if (predicted < 0) return;
        var rank = 0;
        Room(cells, openings[predicted], rank++, into, refusals);
        for (var i = 0; i < openings.Count; i++)
            if (i != predicted) Room(cells, openings[i], rank++, into, refusals);
    }

    static void Room(ICells cells, Opening o, int rank, List<Spot> into, Dictionary<string, int> refusals)
    {
        var why = Walls(cells, o, rank, into);
        if (why == null || refusals == null) return;
        refusals.TryGetValue(why, out var n);
        refusals[why] = n + 1;
    }

    // ---------- when ----------

    /// <summary>
    /// The seen latch (design 2.5): seen once the print is Ready, in view and within SeenMetres for SeenFrames frames in a row;
    /// for good after that. Glimpsed once it was ever in view after Ready (at any distance): a glimpsed sheet only goes out of sight.
    /// </summary>
    public sealed class Latch
    {
        public bool Seen { get; private set; }
        public bool Glimpsed { get; private set; }
        public int Frames { get; private set; }

        /// <summary>One frame; true on the frame it becomes seen.</summary>
        public bool Step(bool ready, bool inView, float metres)
        {
            if (Seen) return false;
            if (ready && inView) Glimpsed = true;
            if (ready && inView && metres <= SeenMetres) Frames++;
            else Frames = 0;
            if (Frames < SeenFrames) return false;
            Seen = true;
            return true;
        }
    }

    /// <summary>A sheet may be taken down (moved or withdrawn) only when no sample point is visible to the camera, and once
    /// glimpsed only when every point is behind architecture as well (it never vanishes where it was looked at).</summary>
    public static bool MayRemove(bool anyVisible, bool glimpsed, bool outOfSight) => !anyVisible && (!glimpsed || outOfSight);

    /// <summary>A move is due (design 2.6): unseen, not being withdrawn, under MaxMoves, MoveEvery since the last move, the player
    /// not in the sheet's room, and the predicted opening no longer the sheet's.</summary>
    public static bool MoveDue(bool seen, bool withdrawing, int moves, float sinceMove, bool playerInSheetRoom, bool predictionIsSheets) =>
        !seen && !withdrawing && moves < MaxMoves && sinceMove >= MoveEvery && !playerInSheetRoom && !predictionIsSheets;

    /// <summary>
    /// The cadence (design 2.1): the first sheet of a leg at stage 2; after a sheet is SEEN the next one NextSheetWalked lost
    /// metres later; never a second while one is live (unseen); a leg's end (stage 0) starts over. Lost metres are the watch's
    /// walk without a new best, summed across its resets.
    /// </summary>
    public sealed class Cadence
    {
        public float Lost { get; private set; }
        public int SeenThisLeg { get; private set; }
        float lastWalked, lostAtSeen;

        public void NewLeg()
        {
            Lost = lostAtSeen = lastWalked = 0f;
            SeenThisLeg = 0;
        }

        /// <summary>The watch's WalkedSinceProgress now (it drops to 0 on a new best).</summary>
        public void Walk(float walkedSinceProgress)
        {
            var w = Mathf.Max(0f, walkedSinceProgress);
            Lost += w >= lastWalked ? w - lastWalked : w;
            lastWalked = w;
        }

        public void Seen()
        {
            SeenThisLeg++;
            lostAtSeen = Lost;
        }

        public bool Due(int stage, bool live) => stage >= 2 && !live && (SeenThisLeg == 0 || Lost - lostAtSeen >= NextSheetWalked);
    }
}
