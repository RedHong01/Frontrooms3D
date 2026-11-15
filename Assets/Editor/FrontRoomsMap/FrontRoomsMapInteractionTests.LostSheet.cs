using System;
using System.Collections.Generic;
using System.Linq;
using FrontRooms.Map;
using UnityEngine;

// ---------- C, an evacuation plan of where you are (20_design.md section 8; Red 2026-11-12 "C+D"; MAP_GENERATION.md "Lost-player help") ----------
// The live sheet's placement and timing (FrontRoomsLostSheet.cs, FrontRoomsLostSheetDirector.cs, FrontRoomsMapWorld.LostSheet.cs,
// FrontRooms3DGame.LostSheet.cs). LostSheetRows runs:
// SheetSwitch (the profile's lostSheet off in a new profile, on in the shipped one),
// SheetWallPure (the wall rule on a plain grid: the wall facing the way in, never a side wall, the distance and cone, a door's
// sweep and an arch beside the frame move it, a window takes the wall, refused and unrouted rooms, the predicted opening by heading),
// SheetTimingPure (the seen latch, the removal rule, the move gate, the cadence, the prediction's hysteresis),
// SheetWorld (a held B-floor station map: every spot the director finds round the start, checked against the map as built - the room,
// the plain wall, the pose, the distance and cone from the crossing, the keep-clear box, the built doors' leaves, the fixtures, out of
// sight from the eye and in sight from its own cell; the input against the map and the field; the parent and a seen sheet hung again
// after its chunk is rebuilt, forgotten after a shift; the director's own hang at stage 2, held by the Relay, one at a time, withdrawn
// at the leg's end; the visual line's Hang on the input when their package is in the project). Editor script: ASCII only, no tuples.
public static partial class FrontRoomsMapInteractionTests
{
    static void LostSheetRows(List<GameObject> roots, FrontRoomsLevelProfile profile, List<BsFloor> floors, FloorStationTemplate waiting, FloorStationTemplate desk)
    {
        SheetSwitch(profile);
        SheetWallPure();
        SheetTimingPure();
        SheetWorld(roots, profile, floors, waiting, desk);
    }

    static void SheetSwitch(FrontRoomsLevelProfile profile)
    {
        var fresh = ScriptableObject.CreateInstance<FrontRoomsLevelProfile>();
        var off = !fresh.lostSheet;
        UnityEngine.Object.DestroyImmediate(fresh);
        Check(off && profile.lostSheet, "sheet switch: a new profile's lostSheet " + !off + ", the shipped profile's " + profile.lostSheet + " (on in Level 0)");
    }

    // ---------- a plain grid for the pure rows ----------

    sealed class SheetGrid : FrontRoomsLostSheet.ICells
    {
        public readonly HashSet<GridCoord> built = new HashSet<GridCoord>();
        public readonly Dictionary<long, EdgeKind> edges = new Dictionary<long, EdgeKind>();
        public readonly Dictionary<long, Vector2> spans = new Dictionary<long, Vector2>();
        public readonly HashSet<long> hingeHigh = new HashSet<long>();
        public readonly HashSet<GridCoord> excluded = new HashSet<GridCoord>(), unrouted = new HashSet<GridCoord>();
        public readonly List<List<GridCoord>> rooms = new List<List<GridCoord>>();

        public static long Key(GridCoord a, GridCoord b)
        {
            var lo = b.x < a.x || b.y < a.y ? b : a;
            var hi = lo == a ? b : a;
            return ((long)(lo.x + 100000) << 32) ^ ((long)(lo.y + 100000) << 2) ^ (hi.x > lo.x ? 1L : 2L);
        }

        public void Room(params GridCoord[] cells)
        {
            var r = new List<GridCoord>(cells);
            rooms.Add(r);
            foreach (var c in cells) built.Add(c);
        }

        List<GridCoord> RoomOf(GridCoord c)
        {
            foreach (var r in rooms) if (r.Contains(c)) return r;
            return null;
        }

        public int Seed => 20261112;
        public bool IsBuilt(GridCoord c) => built.Contains(c);

        public EdgeKind Edge(GridCoord a, GridCoord b)
        {
            if (edges.TryGetValue(Key(a, b), out var k)) return k;
            var r = RoomOf(a);
            return r != null && r.Contains(b) ? EdgeKind.Open : EdgeKind.Wall;
        }

        public bool Passable(GridCoord a, GridCoord b)
        {
            var k = Edge(a, b);
            return k == EdgeKind.Open || k == EdgeKind.Arch || k == EdgeKind.Door;
        }

        public string Excluded(GridCoord c) => excluded.Contains(c) ? "refused room" : null;

        public void Room(GridCoord c, List<GridCoord> into)
        {
            into.Clear();
            var r = RoomOf(c);
            if (r != null) into.AddRange(r);
            else if (built.Contains(c)) into.Add(c);
        }

        public Vector2 Crossing(GridCoord a, GridCoord b)
        {
            var lo = b.x < a.x || b.y < a.y ? b : a;
            var hi = lo == a ? b : a;
            var cs = MapGrid.CellSize;
            var at = spans.TryGetValue(Key(a, b), out var s) ? (s.x + s.y) * .5f : cs * .5f;
            return hi.x > lo.x ? new Vector2((lo.x + 1) * cs, lo.y * cs + at) : new Vector2(lo.x * cs + at, (lo.y + 1) * cs);
        }

        public bool Opening(GridCoord a, GridCoord b, out float from, out float to)
        {
            if (spans.TryGetValue(Key(a, b), out var s)) { from = s.x; to = s.y; return true; }
            var cs = MapGrid.CellSize;
            var w = Edge(a, b) == EdgeKind.Door ? ModuleUnits.DoorWidth : ModuleUnits.WindowWidth;
            from = cs * .5f - w * .5f;
            to = cs * .5f + w * .5f;
            return Edge(a, b) != EdgeKind.Wall && Edge(a, b) != EdgeKind.Open;
        }

        public bool HingeHigh(GridCoord a, GridCoord b) => hingeHigh.Contains(Key(a, b));
        public bool Routed(GridCoord c) => !unrouted.Contains(c);
    }

    // The corridor cell A (1,1) with a door north into the room B of (0,2), (1,2), (2,2); the player in A walking north.
    static SheetGrid SheetBaseGrid()
    {
        var g = new SheetGrid();
        g.Room(new GridCoord(1, 1));
        g.Room(new GridCoord(0, 2), new GridCoord(1, 2), new GridCoord(2, 2));
        g.edges[SheetGrid.Key(new GridCoord(1, 1), new GridCoord(1, 2))] = EdgeKind.Door;
        return g;
    }

    static List<FrontRoomsLostSheet.Spot> SheetSpots(SheetGrid g, Vector2 heading, Dictionary<string, int> refusals)
    {
        var a = new GridCoord(1, 1);
        var openings = new List<FrontRoomsLostSheet.Opening>();
        FrontRoomsLostSheet.Openings(g, a, FrontRoomsLostSheet.CellCentre(a), heading, openings);
        var spots = new List<FrontRoomsLostSheet.Spot>();
        FrontRoomsLostSheet.Candidates(g, openings, openings.Count > 0 ? 0 : -1, spots, refusals);
        return spots;
    }

    static void SheetWallPure()
    {
        const string label = "sheet wall rule (pure): ";
        var bad = new List<string>();
        var b1 = new GridCoord(1, 2);
        // 1. The plain wall straight ahead of the way in, centred; every spot faces the way in (no side wall), in range and cone.
        var g = SheetBaseGrid();
        var spots = SheetSpots(g, new Vector2(0f, 1f), null);
        if (spots.Count == 0 || spots[0].cell != b1 || spots[0].dir != 1 || Mathf.Abs(spots[0].along) > .01f) bad.Add("base best " + (spots.Count > 0 ? spots[0].ToString() : "none"));
        foreach (var s in spots)
        {
            if (s.dir != 1) bad.Add("a side wall " + s);
            if (s.metres < FrontRoomsLostSheet.MinMetres - 1e-4f || s.metres > FrontRoomsLostSheet.MaxMetres + 1e-4f || s.degrees > FrontRoomsLostSheet.ConeDegrees + 1e-3f) bad.Add("out of range " + s + " " + s.metres + " m " + s.degrees + " deg");
        }
        var baseCount = spots.Count;
        var baseMetres = spots.Count > 0 ? spots[0].metres : 0f;
        // 2. A door on B1's east side edge hinged at its north jamb: its leaf sweeps the box at along 0 and +0.5; the frame moves west.
        g = SheetBaseGrid();
        var side = SheetGrid.Key(b1, new GridCoord(2, 2));
        g.edges[side] = EdgeKind.Door;
        g.hingeHigh.Add(side);
        spots = SheetSpots(g, new Vector2(0f, 1f), null);
        var b1Spots = spots.Where(s => s.cell == b1).ToList();
        if (spots.Count == 0 || spots[0].cell != b1 || Mathf.Abs(spots[0].along + .5f) > .01f || b1Spots.Any(s => s.along > -.4f)) bad.Add("door sweep: " + string.Join(", ", b1Spots.Select(s => s.ToString()).ToArray()));
        // The same door hinged at its south jamb sweeps short of the box: the centre stays.
        g.hingeHigh.Clear();
        spots = SheetSpots(g, new Vector2(0f, 1f), null);
        if (spots.Count == 0 || spots[0].cell != b1 || Mathf.Abs(spots[0].along) > .01f) bad.Add("door hinged south: " + (spots.Count > 0 ? spots[0].ToString() : "none"));
        // 3. An arch on the wall line 0.1 m past B1's east corner: the frame's +0.5 spot is within 1 m of it, the centre is not.
        g = SheetBaseGrid();
        var arch = SheetGrid.Key(new GridCoord(2, 2), new GridCoord(2, 3));
        g.edges[arch] = EdgeKind.Arch;
        g.spans[arch] = new Vector2(.1f, 1.2f);
        spots = SheetSpots(g, new Vector2(0f, 1f), null);
        if (spots.Any(s => s.cell == b1 && s.along > .4f) || !spots.Any(s => s.cell == b1 && Mathf.Abs(s.along) < .01f)) bad.Add("arch beside: " + string.Join(", ", spots.Where(s => s.cell == b1).Select(s => s.ToString()).ToArray()));
        // 4. Glass in B1's north wall: no frame on it; the next best is a neighbour's wall shifted toward the middle (the reader faces north,
        // so + along is east), still in the cone.
        g = SheetBaseGrid();
        g.edges[SheetGrid.Key(b1, new GridCoord(1, 3))] = EdgeKind.Window;
        spots = SheetSpots(g, new Vector2(0f, 1f), null);
        if (spots.Count == 0 || spots.Any(s => s.cell == b1) || Mathf.Abs(Mathf.Abs(spots[0].along) - .5f) > .01f || Mathf.Sign(spots[0].along) != Mathf.Sign(b1.x - spots[0].cell.x)) bad.Add("window: " + (spots.Count > 0 ? spots[0].ToString() : "none"));
        // 5. A refused room (the station, X, the start area, a pool, a module room) and an unrouted cell.
        g = SheetBaseGrid();
        g.excluded.Add(new GridCoord(2, 2));
        var refusals = new Dictionary<string, int>();
        spots = SheetSpots(g, new Vector2(0f, 1f), refusals);
        if (spots.Count != 0 || !refusals.ContainsKey("refused room")) bad.Add("refused room gave " + spots.Count);
        g = SheetBaseGrid();
        g.unrouted.Add(b1);
        spots = SheetSpots(g, new Vector2(0f, 1f), null);
        if (spots.Any(s => s.cell == b1)) bad.Add("unrouted cell kept");
        // 6. Two openings: the heading picks the room ahead (the east one when walking east).
        g = SheetBaseGrid();
        g.Room(new GridCoord(2, 1), new GridCoord(3, 1));
        g.edges[SheetGrid.Key(new GridCoord(1, 1), new GridCoord(2, 1))] = EdgeKind.Arch;
        var openings = new List<FrontRoomsLostSheet.Opening>();
        FrontRoomsLostSheet.Openings(g, new GridCoord(1, 1), FrontRoomsLostSheet.CellCentre(new GridCoord(1, 1)), new Vector2(1f, 0f), openings);
        var eastFirst = openings.Count == 2 && openings[0].b == new GridCoord(2, 1) && openings[0].ahead && !openings[1].ahead;
        FrontRoomsLostSheet.Openings(g, new GridCoord(1, 1), FrontRoomsLostSheet.CellCentre(new GridCoord(1, 1)), new Vector2(0f, 1f), openings);
        var northFirst = openings.Count == 2 && openings[0].b == b1;
        if (!eastFirst || !northFirst) bad.Add("prediction east " + eastFirst + " north " + northFirst);
        // 7. The same grid gives the same spots (the hash breaks ties the same way).
        var again = SheetSpots(SheetBaseGrid(), new Vector2(0f, 1f), null);
        if (again.Count != baseCount) bad.Add("not the same twice");
        Check(bad.Count == 0,
            label + "the wall ahead of the way in at " + baseMetres.ToString("0.00") + " m (" + baseCount + " spots, none on a side wall, all 1.5-4 m and within 45 deg); a door's sweep on the side edge moves it 0.5 m away, "
            + "hinged short of the box it stays; an arch 0.9 m from the frame refuses that spot; glass takes the wall; refused rooms and unrouted cells give none; the heading picks the room ahead"
            + (bad.Count > 0 ? ": " + string.Join("; ", bad.Take(6).ToArray()) : ""));
    }

    static void SheetTimingPure()
    {
        const string label = "sheet timing (pure): ";
        var bad = new List<string>();
        // The seen latch: Ready, in view and within 6 m for 3 frames in a row; then for good.
        var l = new FrontRoomsLostSheet.Latch();
        for (var i = 0; i < 5; i++) if (l.Step(false, true, 1f)) bad.Add("seen before Ready");
        for (var i = 0; i < 5; i++) if (l.Step(true, true, 7f)) bad.Add("seen at 7 m");
        if (!l.Glimpsed) bad.Add("not glimpsed at 7 m");
        l.Step(true, true, 5f); l.Step(true, true, 5f); l.Step(true, false, 5f); l.Step(true, true, 5f); l.Step(true, true, 5f);
        if (l.Seen) bad.Add("seen with a broken run");
        if (!l.Step(true, true, 5f) || !l.Seen) bad.Add("not seen on the third frame");
        if (l.Step(true, true, 5f) || !l.Seen || (l.Step(false, false, 50f) || !l.Seen)) bad.Add("the latch let go");
        // Removal: never while a point is visible; a glimpsed sheet only out of sight.
        if (FrontRoomsLostSheet.MayRemove(true, false, true) || !FrontRoomsLostSheet.MayRemove(false, false, false) || FrontRoomsLostSheet.MayRemove(false, true, false) || !FrontRoomsLostSheet.MayRemove(false, true, true)) bad.Add("MayRemove");
        // The move gate.
        if (!FrontRoomsLostSheet.MoveDue(false, false, 0, 2f, false, false)) bad.Add("a due move refused");
        if (FrontRoomsLostSheet.MoveDue(true, false, 0, 2f, false, false)) bad.Add("a seen sheet moved");
        if (FrontRoomsLostSheet.MoveDue(false, true, 0, 2f, false, false)) bad.Add("a withdrawing sheet moved");
        if (FrontRoomsLostSheet.MoveDue(false, false, FrontRoomsLostSheet.MaxMoves, 2f, false, false)) bad.Add("past MaxMoves");
        if (FrontRoomsLostSheet.MoveDue(false, false, 0, 1f, false, false)) bad.Add("under MoveEvery");
        if (FrontRoomsLostSheet.MoveDue(false, false, 0, 2f, true, false)) bad.Add("the player in its room");
        if (FrontRoomsLostSheet.MoveDue(false, false, 0, 2f, false, true)) bad.Add("the prediction still its room");
        // The cadence: stage 2 first; never two live; 360 lost metres after a seen one (summed across the watch's resets); a new leg.
        var c = new FrontRoomsLostSheet.Cadence();
        c.NewLeg();
        if (c.Due(1, false) || !c.Due(2, false) || c.Due(2, true)) bad.Add("first sheet");
        c.Walk(360f);
        c.Seen();
        c.Walk(500f);
        if (c.Due(3, false)) bad.Add("due 140 m after a seen one");
        c.Walk(0f);
        c.Walk(219f);
        if (c.Due(3, false)) bad.Add("due at 359 m");
        c.Walk(221f);
        if (!c.Due(3, false) || c.Due(3, true)) bad.Add("not due at 361 m (lost " + c.Lost + ")");
        c.NewLeg();
        if (!c.Due(2, false) || c.Lost != 0f) bad.Add("a new leg");
        // The prediction's hysteresis: a challenger must win by 0.15 for 0.5 s.
        var p = new FrontRoomsLostSheet.Predictor();
        var n = new FrontRoomsLostSheet.Opening { a = new GridCoord(0, 0), b = new GridCoord(0, 1), ahead = true, score = .9f };
        var e = new FrontRoomsLostSheet.Opening { a = new GridCoord(0, 0), b = new GridCoord(1, 0), ahead = true, score = .5f };
        var list = new List<FrontRoomsLostSheet.Opening> { n, e };
        p.Update(list, 0f);
        n.score = .5f; e.score = .6f;
        var small = new List<FrontRoomsLostSheet.Opening> { e, n };
        for (var t = .25f; t < 2f; t += .25f) if (small[p.Update(small, t)].b != n.b) { bad.Add("switched on a win of 0.1"); break; }
        n.score = .3f; e.score = .9f;
        var big = new List<FrontRoomsLostSheet.Opening> { e, n };
        var at25 = big[p.Update(big, 2.25f)].b;
        var at50 = big[p.Update(big, 2.5f)].b;
        var at80 = big[p.Update(big, 2.8f)].b;
        if (at25 != n.b || at50 != n.b || at80 != e.b) bad.Add("hysteresis " + at25 + " " + at50 + " " + at80);
        Check(bad.Count == 0,
            label + "seen only Ready, in view, within 6 m for 3 frames in a row, then for good; removal never in view, once glimpsed only out of sight; moves gated (seen, withdrawing, 12, 1.5 s, the player in its room, "
            + "the prediction unchanged); the first sheet at stage 2, never two live, the next 360 lost metres after a seen one across the watch's resets, a new leg starts over; a new predicted room after 0.5 s winning by 0.15"
            + (bad.Count > 0 ? ": " + string.Join("; ", bad.Take(6).ToArray()) : ""));
    }

    // ---------- the live map ----------

    static GameObject SheetStandIn(FrontRoomsEgressSheet.Input input, Transform parent)
    {
        var go = new GameObject("LOST SHEET stand-in") { hideFlags = HideFlags.DontSave };
        go.transform.SetParent(parent, false);
        go.transform.SetPositionAndRotation(input.position, input.rotation);
        return go;
    }

    static int SheetStandIns(GameObject root)
    {
        if (root == null) return 0;
        var n = 0;
        foreach (var t in root.GetComponentsInChildren<Transform>(true)) if (t.name == "LOST SHEET stand-in") n++;
        return n;
    }

    static FrontRoomsLostSheetDirector.Frame SheetFrame(FrontRoomsMapWorld world, GridCoord cell, Vector2 heading, float now, int stage)
    {
        var eye = world.CellCenter(cell) + world.transform.up * ModuleUnits.PlayerEye;
        return new FrontRoomsLostSheetDirector.Frame
        {
            now = now, stage = stage, walked = 0f, hold = null, eye = eye, player = cell, viewport = null,
            heading = world.transform.TransformDirection(new Vector3(heading.x, 0f, heading.y)),
        };
    }

    // The keep-clear rect in the frame's terms: along within +-0.6 m, out from the face 0..1 m.
    static bool InClearRect(Vector3 p, Vector3 face, Vector3 right, Vector3 outward)
    {
        var d = p - face;
        var a = Vector3.Dot(d, right);
        var o = Vector3.Dot(d, outward);
        return Mathf.Abs(a) < FrontRoomsLostSheet.ClearAlong * .5f && o > 0f && o < FrontRoomsLostSheet.ClearDeep;
    }

    static string SheetSpotWrong(FrontRoomsMapWorld world, FrontRoomsLostSheetDirector director, FrontRoomsLostSheet.Spot s, Vector3 eye)
    {
        var cs = MapGrid.CellSize;
        var wall = FrontRoomsLostSheet.Step(s.cell, s.dir);
        if (!world.IsBuilt(s.cell) || world.InStation(s.cell) || world.InExitArea(s.cell) || world.InStartArea(s.cell) || world.IsPoolCell(s.cell) || world.InModuleRoom(s.cell)) return "a refused cell " + s;
        if (world.EffectiveEdge(s.cell, wall) != EdgeKind.Wall) return "not a plain wall " + s;
        var wayIn = s.into.x > s.from.x ? 0 : s.into.y > s.from.y ? 1 : s.into.x < s.from.x ? 2 : 3;
        if (wayIn != s.dir) return "not facing the way in " + s;
        var room = new List<GridCoord>();
        FrontRoomsWayfinding.RoomSet(world, s.into, room);
        if (!room.Contains(s.cell)) return "not in the room behind the opening " + s;
        FrontRoomsLostSheet.Pose(world.transform, s.cell, s.dir, s.along, out var pos, out var rot);
        var local = world.transform.InverseTransformPoint(pos);
        var n = new Vector3(FrontRoomsLostSheet.DirX(s.dir), 0f, FrontRoomsLostSheet.DirY(s.dir));
        var centre = new Vector3((s.cell.x + .5f) * cs, 0f, (s.cell.y + .5f) * cs);
        var depth = Vector3.Dot(local - centre, n);
        // The test worlds stand hundreds of metres out (their periods): float round trips there are good to about a centimetre.
        if (Mathf.Abs(depth - (cs * .5f - ModuleUnits.WallHalf - FrontRoomsLostSheet.Proud)) > .02f || Mathf.Abs(local.y - FrontRoomsPlacard.CentreHeight) > .02f) return "pose off the face " + s + " (depth " + depth.ToString("0.0000") + ")";
        var o = world.CrossingPoint(s.from, s.into);
        var flat = Vector3.ProjectOnPlane(pos - o, world.transform.up);
        var nw = world.transform.TransformDirection(n);
        if (flat.magnitude < FrontRoomsLostSheet.MinMetres - .01f || flat.magnitude > FrontRoomsLostSheet.MaxMetres + .01f || Vector3.Angle(flat, nw) > FrontRoomsLostSheet.ConeDegrees + .1f) return "distance or cone " + s + " " + flat.magnitude.ToString("0.00") + " m";
        var outward = -nw;
        var r2 = FrontRoomsLostSheet.Right(s.dir);
        var right = world.transform.TransformDirection(new Vector3(r2.x, 0f, r2.y));
        var up = world.transform.up;
        // The box, a little smaller than the director's: nothing but glass in it.
        var boxCentre = pos + outward * .5f + up * (1.1f - FrontRoomsPlacard.CentreHeight);
        foreach (var c in Physics.OverlapBox(boxCentre, new Vector3(.58f, .95f, .44f), rot, Physics.DefaultRaycastLayers, QueryTriggerInteraction.Ignore))
        {
            if (world.IsWindowCollider(c)) continue;
            if (world.Player != null && c.transform.IsChildOf(world.Player)) continue;
            return "the keep-clear box holds " + c.name + " " + s;
        }
        // Every built door of the cell and its neighbours along the wall: its leaf swung either way never enters the rect.
        var cells = new[] { s.cell, s.cell + new GridCoord((int)r2.x, (int)r2.y), s.cell + new GridCoord(-(int)r2.x, -(int)r2.y) };
        foreach (var a in cells)
        foreach (var step in Steps)
        {
            var door = world.DoorBetween(a, a + step);
            if (door == null || door.hinge == null) continue;
            var parentRot = door.hinge.parent != null ? door.hinge.parent.rotation : Quaternion.identity;
            var leaf = parentRot * door.closed * Vector3.forward;
            for (var deg = -95; deg <= 95; deg += 5)
            for (var rr = 1; rr <= 10; rr++)
            {
                var p = door.hinge.position + Quaternion.AngleAxis(deg, up) * leaf * (ModuleUnits.DoorWidth * rr / 10f);
                if (InClearRect(p, pos, right, outward)) return "a door's leaf sweeps the box (" + door.a + "-" + door.b + ") " + s;
            }
        }
        // No outlet or switch within the margin of the frame.
        foreach (var coord in new[] { MapGrid.ChunkOf(s.cell), FrontRoomsMapWorld.WallOwnerChunk(s.cell, wall) })
        {
            var root = world.ChunkRoot(coord);
            if (root == null) continue;
            foreach (var set in root.GetComponentsInChildren<FrontRoomsWallFixtureSet>(true))
            foreach (var fx in set.fixtures)
            {
                if (fx.face < 0) continue;
                var d = set.transform.TransformPoint(fx.position) - pos;
                if (Mathf.Abs(Vector3.Dot(d, outward)) < .05f && Mathf.Abs(Vector3.Dot(d, right)) < FrontRoomsPlacard.FrameSize.x * .5f + .1f && Mathf.Abs(Vector3.Dot(d, up)) < FrontRoomsPlacard.FrameSize.y * .5f + .1f)
                    return "a fixture by the frame " + s;
            }
        }
        // Out of sight from the eye (each of the 9 points behind architecture); in sight from its own cell (the test can see).
        var size = FrontRoomsPlacard.FrameSize;
        for (var y = -1; y <= 1; y++)
        for (var x = -1; x <= 1; x++)
        {
            var p = pos + outward * .01f + right * (x * size.x * .5f) + up * (y * size.y * .5f);
            var d = p - eye;
            var hitWall = Physics.RaycastAll(eye, d.normalized, d.magnitude - .005f, Physics.DefaultRaycastLayers, QueryTriggerInteraction.Ignore)
                .Any(h => world.IsArchitecture(h.collider) && !world.IsWindowCollider(h.collider));
            if (!hitWall) return "a point in sight of the eye " + s;
        }
        var inside = world.CellCenter(s.cell) + up * ModuleUnits.PlayerEye + outward * -.2f;
        if (director.OutOfSight(inside, pos, rot)) return "out of sight even from its own cell " + s;
        var lo = wall.x < s.cell.x || wall.y < s.cell.y ? wall : s.cell;
        if (FrontRoomsMapWorld.WallOwnerChunk(s.cell, wall) != MapGrid.ChunkOf(lo)) return "owner chunk " + s;
        return null;
    }

    static void SheetWorld(List<GameObject> roots, FrontRoomsLevelProfile profile, List<BsFloor> floors, FloorStationTemplate waiting, FloorStationTemplate desk)
    {
        const string label = "sheet world: ";
        FrontRoomsMapWorld world = null;
        BsFloor f = null;
        var period = 741f;
        foreach (var candidate in floors)
        {
            if (period > 748f) break;
            var w = BsWorld(roots, profile, candidate, waiting, desk, period, "sheet " + candidate.Tag, out var plan, out var set, out _, out _);
            period += 2f;
            if (!set) continue;
            world = w;
            f = candidate;
            break;
        }
        if (world == null) { Check(false, label + "no B floor held a station in four tries"); return; }
        var label1 = label + f.Tag + ": ";
        var driver = world.gameObject.AddComponent<FrontRoomsWayCueDriver>();
        try
        {
            driver.Bind(world, null);
            driver.TickForTools(Dt);
            var way = driver.Way;
            var director = new FrontRoomsLostSheetDirector(world, () => way, () => f.floor, null) { Hang = SheetStandIn, Ready = r => r != null };
            try { SheetWorldRows(world, f, way, director, label1); }
            finally { director.Dispose(); }
        }
        finally { driver.Unbind(); }
    }

    static void SheetWorldRows(FrontRoomsMapWorld world, BsFloor f, FrontRoomsWayfinding way, FrontRoomsLostSheetDirector director, string label1)
    {
        // 1. Every spot the director finds round the start (built cells within 12 of the door, every other one, four headings).
        var found = new List<FrontRoomsLostSheet.Spot>();
        var eyes = new List<Vector3>();
        var wrong = new List<string>();
        var searched = 0;
        var none = 0;
        var refusals = new Dictionary<string, int>();
        var headings = new[] { new Vector2(1f, 0f), new Vector2(0f, 1f), new Vector2(-1f, 0f), new Vector2(0f, -1f) };
        var watch = System.Diagnostics.Stopwatch.StartNew();
        var msMax = 0f;
        for (var y = f.door.y - 12; y <= f.door.y + 12; y += 2)
        for (var x = f.door.x - 12; x <= f.door.x + 12; x += 2)
        {
            var cell = new GridCoord(x, y);
            if (!world.IsBuilt(cell)) continue;
            foreach (var h in headings)
            {
                director.ResetPrediction();
                var frame = SheetFrame(world, cell, h, 0f, 2);
                watch.Restart();
                var s = director.Best(frame);
                msMax = Mathf.Max(msMax, (float)watch.Elapsed.TotalMilliseconds);
                searched++;
                if (!s.valid)
                {
                    none++;
                    foreach (var part in director.LastRefusals.Split(';'))
                    {
                        var key = part.Trim();
                        var cut = key.LastIndexOf(" x", StringComparison.Ordinal);
                        if (cut > 0) key = key.Substring(0, cut);
                        if (key.Length == 0) continue;
                        refusals.TryGetValue(key, out var k);
                        refusals[key] = k + 1;
                    }
                    continue;
                }
                var why = SheetSpotWrong(world, director, s, frame.eye);
                if (why != null) wrong.Add(cell + " " + why);
                found.Add(s);
                eyes.Add(frame.eye);
            }
        }
        var distinct = found.Select(s => s.ToString()).Distinct().Count();
        Check(wrong.Count == 0 && distinct >= 8,
            label1 + searched + " searches from " + (searched / 4) + " cells: " + found.Count + " spots (" + distinct + " walls), " + none + " none fit ("
            + string.Join(", ", refusals.OrderByDescending(p => p.Value).Take(4).Select(p => p.Key + " " + p.Value).ToArray()) + "); every spot in an allowed room on a plain wall facing the way in, posed on its face at 1.56 m, "
            + "1.5-4 m and within 45 deg of the crossing, its box empty, no built door's leaf over it, no fixture by it, out of sight of the eye and in sight from its own cell, the owner chunk the west/south cell's; search max "
            + msMax.ToString("0.0") + " ms" + (wrong.Count > 0 ? ": " + string.Join("; ", wrong.Take(5).ToArray()) : ""));
        if (found.Count == 0) return;

        // 2. The input for the first spot, against the map and the field.
        var spot = found[0];
        var input = world.EgressInput(spot.cell, spot.dir, spot.along, way, f.floor);
        var bad = new List<string>();
        var rect = FrontRoomsEgressSheet.WindowFor(spot.cell, spot.dir);
        if (input.min.x != rect.xMin || input.min.y != rect.yMin || input.width != rect.width || input.height != rect.height || input.cells == null || input.cells.Length != rect.width * rect.height) bad.Add("window");
        var doors = 0;
        var arches = 0;
        var pairs = 0;
        var cs = MapGrid.CellSize;
        for (var j = 0; j < input.height && bad.Count < 6; j++)
        for (var i = 0; i < input.width; i++)
        {
            var c = new GridCoord(input.min.x + i, input.min.y + j);
            var cell = input.cells[i + j * input.width];
            var shown = (cell.flags & FrontRoomsEgressSheet.CellShown) != 0;
            if (shown != (world.IsBuilt(c) || (world.InExitArea(c) && world.IsChunkBuiltAt(c)))) bad.Add("shown " + c);
            if (!shown) continue;
            if (i + 1 < input.width && (input.cells[i + 1 + j * input.width].flags & FrontRoomsEgressSheet.CellShown) != 0)
            {
                pairs++;
                if (!SameSide(cell.east, input.cells[i + 1 + j * input.width].west)) bad.Add("east/west copies " + c);
            }
            if (j + 1 < input.height && (input.cells[i + (j + 1) * input.width].flags & FrontRoomsEgressSheet.CellShown) != 0)
            {
                pairs++;
                if (!SameSide(cell.north, input.cells[i + (j + 1) * input.width].south)) bad.Add("north/south copies " + c);
            }
            for (var k = 0; k < 2; k++)
            {
                var side = k == 0 ? cell.east : cell.north;
                var n = k == 0 ? new GridCoord(c.x + 1, c.y) : new GridCoord(c.x, c.y + 1);
                if (side.kind == EdgeKind.Door)
                {
                    var door = world.DoorBetween(c, n);
                    if (door == null || door.hinge == null || world.IsExitDoor(door)) continue;
                    doors++;
                    var hingeLocal = door.hinge.parent != null ? world.transform.InverseTransformPoint(door.hinge.position) : door.hinge.localPosition;
                    var highEnd = k == 0 ? new Vector3((c.x + 1) * cs, 0f, (c.y + 1) * cs) : new Vector3((c.x + 1) * cs, 0f, (c.y + 1) * cs);
                    var lowEnd = k == 0 ? new Vector3((c.x + 1) * cs, 0f, c.y * cs) : new Vector3(c.x * cs, 0f, (c.y + 1) * cs);
                    hingeLocal.y = 0f;
                    var high = (hingeLocal - highEnd).sqrMagnitude < (hingeLocal - lowEnd).sqrMagnitude;
                    if (((side.door & FrontRoomsEgressSheet.DoorHingeHigh) != 0) != high) bad.Add("hinge bit " + c + "-" + n);
                    var swingHigh = k == 0 ? door.swing < 0f : door.swing > 0f;
                    if (((side.door & FrontRoomsEgressSheet.DoorSwingHigh) != 0) != swingHigh) bad.Add("swing bit " + c + "-" + n);
                }
                else if (side.kind == EdgeKind.Arch)
                {
                    arches++;
                    world.ArchSpan(c, n, out var at, out var width);
                    if (Mathf.Abs(side.at - at) > 1e-4f || Mathf.Abs(side.width - width) > 1e-4f) bad.Add("arch span " + c + "-" + n);
                }
            }
        }
        // The route: the reader's cell first, then the field's own steps to the goal or the first cell outside the window.
        way.TryGetTarget(out var target, out var isStation);
        if (input.routeCount < 1 || input.route[0] != spot.cell) bad.Add("route start");
        for (var r = 1; r < input.routeCount; r++)
        {
            way.Route(input.route[r - 1], out var d);
            if (input.route[r] != FrontRoomsLostSheet.Step(input.route[r - 1], d)) { bad.Add("route step " + r); break; }
        }
        var last = input.routeCount > 0 ? input.route[input.routeCount - 1] : spot.cell;
        var routeEnds = last == target || !rect.Contains(new Vector2Int(last.x, last.y));
        if (!routeEnds) bad.Add("route ends at " + last);
        if (input.goal != (isStation ? FrontRoomsEgressSheet.GoalKind.Station : FrontRoomsEgressSheet.GoalKind.Exit) || input.goalCell != target) bad.Add("goal");
        if (input.exitCell != world.ExitCell || input.exitStair != world.ExitIsStair || input.exitLocked != world.ExitLocked || input.stationFloor != (world.FloorHasStation && world.ExitLocked) || input.floor != f.floor) bad.Add("EXIT or floor");
        if (input.sheetCell != spot.cell || input.wallDir != spot.dir || input.glowCell != spot.cell || input.sheet != 0 || input.matchSheet != 0) bad.Add("reader fields");
        Check(bad.Count == 0,
            label1 + "input at " + spot + ": the window is WindowFor's " + input.width + " x " + input.height + "; shown = built or X with its chunk; " + pairs + " shared edges agree from both cells, " + doors
            + " built doors' hinge and swing bits as built, " + arches + " arch spans as ArchSpan; the route (" + input.routeCount + " cells) is the field's own walk to " + (last == target ? "the goal" : "the match line")
            + "; goal " + input.goal + " " + input.goalCell + ", the EXIT, its lock and the floor as the map holds them" + (bad.Count > 0 ? ": " + string.Join("; ", bad.Take(6).ToArray()) : ""));

        // 3. The parent and the snapshots: an unseen sheet goes with its chunk; a seen one hangs again after a same-revision rebuild,
        // exactly once each time; another chunk's rebuild leaves it; a shift forgets it.
        var lifeBad = new List<string>();
        FrontRoomsLostSheet.Spot unpinned = default;
        foreach (var s in found)
        {
            var o = FrontRoomsMapWorld.WallOwnerChunk(s.cell, FrontRoomsLostSheet.Step(s.cell, s.dir));
            if (!world.Cache.IsPinned(o) && o != MapGrid.ChunkOf(world.ExitCell) && o != MapGrid.ChunkOf(f.door)) { unpinned = s; break; }
        }
        var lifeSpot = unpinned.valid ? unpinned : spot;
        var owner = FrontRoomsMapWorld.WallOwnerChunk(lifeSpot.cell, FrontRoomsLostSheet.Step(lifeSpot.cell, lifeSpot.dir));
        var sheet = director.HangAt(lifeSpot, 0f);
        if (sheet == null || sheet.root == null || sheet.root.transform.parent != world.ChunkRoot(owner).transform) lifeBad.Add("parent");
        world.RebuildChunk(owner);
        if (sheet != null && sheet.root != null) lifeBad.Add("an unseen sheet outlived its chunk");
        if (director.SnapshotCount != 0) lifeBad.Add("an unseen sheet kept");
        director.Forget();
        sheet = director.HangAt(lifeSpot, 0f);
        director.MarkSeenForTools(0f);
        for (var i = 0; i < 3; i++)
        {
            world.RebuildChunk(owner);
            var hung = SheetStandIns(world.ChunkRoot(owner));
            if (hung != 1) { lifeBad.Add("rebuild " + (i + 1) + ": " + hung + " sheets on the chunk"); break; }
        }
        var rehung = director.Rehung;
        var other = owner + new GridCoord(owner.x > MapGrid.ChunkOf(f.door).x ? -1 : 1, 0);
        var snapRoots = new List<GameObject>();
        director.SnapshotRoots(snapRoots);
        var before = snapRoots.Count > 0 ? snapRoots[0] : null;
        if (world.ChunkRoot(other) != null) world.RebuildChunk(other);
        director.SnapshotRoots(snapRoots);
        if (before == null || snapRoots.Count != 1 || snapRoots[0] != before) lifeBad.Add("another chunk's rebuild moved it");
        var shifted = false;
        if (unpinned.valid)
        {
            world.Cache.Shift(owner);
            world.RebuildChunk(owner);
            shifted = true;
            if (director.SnapshotCount != 0 || SheetStandIns(world.ChunkRoot(owner)) != 0) lifeBad.Add("a shift kept it");
        }
        Check(lifeBad.Count == 0 && rehung == 3,
            label1 + "parented to the root of chunk " + owner + " (the wall's west/south cell's); an unseen sheet goes with the chunk; a seen one hung again " + rehung + " times on 3 rebuilds, one each time; another chunk's rebuild leaves it"
            + (shifted ? "; a shift forgets it" : " (every spot's chunk is pinned: no shift tried)") + (lifeBad.Count > 0 ? ": " + string.Join("; ", lifeBad.ToArray()) : ""));

        // 4. The director's own timing on the map: nothing at stage 1; held by the Relay at stage 2; then one hung out of sight; never a
        // second while it is live; withdrawn at the leg's end (nothing in view: no camera).
        director.Forget();
        var timeBad = new List<string>();
        var eyeCell = world.CellOf(eyes[0] - world.transform.up * ModuleUnits.PlayerEye);
        var heading = new Vector2(FrontRoomsLostSheet.DirX(found[0].dir), FrontRoomsLostSheet.DirY(found[0].dir));
        var now = 100f;
        var fr = SheetFrame(world, eyeCell, heading, now, 1);
        director.Tick(fr);
        if (director.Live != null) timeBad.Add("hung at stage 1");
        now += 1f;
        fr = SheetFrame(world, eyeCell, heading, now, 2);
        fr.hold = "the Relay";
        director.Tick(fr);
        if (director.Live != null) timeBad.Add("hung while the Relay held it");
        now += 1f;
        fr = SheetFrame(world, eyeCell, heading, now, 2);
        director.Tick(fr);
        var live = director.Live;
        if (live == null) timeBad.Add("none hung at stage 2: " + director.LastRefusals);
        else if (!director.OutOfSight(fr.eye, live.input.position, live.input.rotation, live.root)) timeBad.Add("hung in sight");
        var hungCount = director.Hung;
        for (var i = 0; i < 4; i++)
        {
            now += 1f;
            director.Tick(SheetFrame(world, eyeCell, heading, now, 3));
        }
        if (director.Hung != hungCount) timeBad.Add("a second sheet while one was live");
        now += 1f;
        director.Tick(SheetFrame(world, eyeCell, heading, now, 0));
        now += 1f;
        director.Tick(SheetFrame(world, eyeCell, heading, now, 0));
        if (live != null && (director.Live != null || director.Withdrawn != 1 || live.root != null)) timeBad.Add("not withdrawn at the leg's end");
        Check(timeBad.Count == 0,
            label1 + "from " + eyeCell + ": nothing at stage 1, held by the Relay, then sheet #" + (live != null ? live.number.ToString() : "-") + " at " + (live != null ? live.spot.ToString() : "-") + " hung out of sight at stage 2 ("
            + director.LastHangMs.ToString("0.0") + " ms), no second while it was live, withdrawn unseen at the leg's end" + (timeBad.Count > 0 ? ": " + string.Join("; ", timeBad.ToArray()) : ""));

        // 5. The visual line's own Hang takes the input (when their package is in this project).
        if (Resources.Load<TextAsset>(FrontRoomsEgressSheet.LayoutPath) == null)
        {
            Check(true, label1 + "the visual line's Hang not tried: their words and layout are not in this project");
            return;
        }
        var keepTier = FrontRoomsEgressSheet.ForceTier;
        GameObject real = null;
        try
        {
            FrontRoomsEgressSheet.ForceTier = 2;
            var parent = world.ChunkRoot(FrontRoomsMapWorld.WallOwnerChunk(spot.cell, FrontRoomsLostSheet.Step(spot.cell, spot.dir)));
            input = world.EgressInput(spot.cell, spot.dir, spot.along, way, f.floor);
            real = FrontRoomsEgressSheet.Hang(world, null, input, parent != null ? parent.transform : null);
            var sheetComp = FrontRoomsEgressSheet.Of(real);
            Check(real != null && sheetComp != null && parent != null && real.transform.parent == parent.transform && sheetComp.Frame != null,
                label1 + "the visual line's FrontRoomsEgressSheet.Hang took the input at " + spot + ": root " + (real != null) + ", component " + (sheetComp != null) + ", under the wall's chunk root, frame "
                + (sheetComp != null && sheetComp.Frame != null));
        }
        finally
        {
            FrontRoomsEgressSheet.ForceTier = keepTier;
            if (real != null) UnityEngine.Object.DestroyImmediate(real);
        }
    }

    static bool SameSide(FrontRoomsEgressSheet.Side a, FrontRoomsEgressSheet.Side b) =>
        a.kind == b.kind && a.door == b.door && Mathf.Abs(a.at - b.at) < 1e-4f && Mathf.Abs(a.width - b.width) < 1e-4f;
}
