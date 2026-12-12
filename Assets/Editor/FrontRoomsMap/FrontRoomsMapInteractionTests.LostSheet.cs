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
// at the leg's end; the visual line's Hang on the input when their package is in the project),
// SheetKeyDoorRows (v2, 20_design.md section 10 item 3, Red 2026-12-09: on the held floor's every plain-walled cell side the lost
// sheet's input keeps a route that reaches the goal on the sheet, ends any other at the last door it crosses before it leaves the
// window, flagged as the drawer reads it, and leaves one with no such door to its MATCH LINE; EgressInput, the office terminals' page,
// unchanged; each kind seen on the run seed's floors; the drawer's own notes on key-door inputs; v3, the window moved: WindowFor's
// size and turn, YOU ARE HERE at least the game visual line's N = 2 cells in from every edge (SheetReaderInset pinned to it), the
// offset checked by brute force over every offset on the route without the field's dead end, a moved window that would end the route
// short with no door giving way to the centred one, a short end only where the centred window has one, its cells EgressInput's
// reading of the map; each end tallied under the moved window and under the centred one, the key doors on the reader's own cell
// counted),
// SheetSeenStore (v2: the run's own SheetSeen wiring; a seen sheet is in the phone's records under its close-up's key before any
// close-up, in a phone run with the phone present only, once, and still keyed so past MaxSnapshots). Editor script: ASCII only, no
// tuples.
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
            // v2's key door first, on the map as held (the rows below rebuild and shift its chunks)
            SheetKeyDoorRows(roots, profile, floors, waiting, desk, world, f, way);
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

        // 6. v2: a sheet seen goes into the phone's records on sight (away from the chunk row 3 shifted).
        SheetSeenStore(world, f, way, found, owner, label1);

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

    // ---------- v2 (20_design.md section 10 item 3; Red 2026-12-09, all as recommended): the key door, the store on sight ----------

    // A lost sheet's route: to the goal inside the window, to a key door, to the first cell outside the window (the MATCH LINE), or
    // short of the window's edge where the field stops, with no door to end at.
    const int SheetToGoal = 0, SheetKeyDoor = 1, SheetMatchLine = 2, SheetShort = 3;
    static readonly string[] SheetRouteKinds = { "to the goal", "to a key door", "to the match line", "short of the edge, no door" };

    // v3 (the window moved): the tallies over the sampled spots. Each end under the lost sheet's own window (kinds) and, from the same
    // spots, under the centred one (kindsCentred: the 19:01 sheet, EgressInput's window and walk, then its last door); the key doors on
    // an edge of the reader's own cell under each; how A's rule chose (byGoal: rule 1, the route held to the goal; byRun: rule 2, the
    // longest leading run); the windows moved and the most they moved across and deep (the reader's frame); the readers exactly
    // SheetAgreedInset from an edge; the spots where the brute force's fixed tie-break had to choose; the spots where A's window would
    // have ended the route short with no door (the field's dead end on the sheet) and the centred one was kept (keptCentred).
    sealed class SheetWindowTally
    {
        public readonly int[] kinds = new int[4], kindsCentred = new int[4];
        public int byGoal, byRun, ties, windowsMoved, maxAcross, maxDeep, atInset, adjacent, adjacentCentred, keptCentred;
    }

    // The game visual line's N (2026-12-11): YOU ARE HERE at least this many cells in from every edge of the lost sheet's window (ring,
    // halo and label keep-off). The checks read it, not FrontRoomsMapWorld.SheetReaderInset, and the row fails when the two differ, so
    // the map's constant is what is tested.
    const int SheetAgreedInset = 2;

    // The held floor first, on the map as held; then, while a kind is still missing, the same run seed's other floors (each held as
    // SheetWorld holds its floor, dropped after). Then the drawer's own notes on some of the key-door inputs.
    static void SheetKeyDoorRows(List<GameObject> roots, FrontRoomsLevelProfile profile, List<BsFloor> floors, FloorStationTemplate waiting, FloorStationTemplate desk,
        FrontRoomsMapWorld world, BsFloor f, FrontRoomsWayfinding way)
    {
        const string label = "sheet key door (v2): ";
        try { SheetKeyDoorSampled(roots, profile, floors, waiting, desk, world, f, way, label); }
        catch (Exception e) { Check(false, label + "exception: " + e.GetType().Name + " " + e.Message + "\n" + e.StackTrace); }
    }

    static void SheetKeyDoorSampled(List<GameObject> roots, FrontRoomsLevelProfile profile, List<BsFloor> floors, FloorStationTemplate waiting, FloorStationTemplate desk,
        FrontRoomsMapWorld world, BsFloor f, FrontRoomsWayfinding way, string label)
    {
        const int radius = 24;
        var tally = new SheetWindowTally();
        var counts = tally.kinds;
        var bad = new List<string>();
        var keyInputs = new List<FrontRoomsEgressSheet.Input>();
        var sampled = new List<string>();
        var watch = System.Diagnostics.Stopwatch.StartNew();
        // the map's N against the agreed one (read into a local: two constants compared would make a constant condition)
        var mapInset = FrontRoomsMapWorld.SheetReaderInset;
        if (mapInset != SheetAgreedInset) bad.Add("FrontRoomsMapWorld.SheetReaderInset is " + mapInset + ", the game visual line's N is " + SheetAgreedInset + " (2026-12-11)");
        sampled.Add(f.Tag + ": " + SheetKeyDoorSamples(world, f.floor, way, f.door, radius, f.Tag, tally, bad, keyInputs));
        var period = 761f;
        foreach (var other in floors)
        {
            if (counts[SheetToGoal] > 0 && counts[SheetKeyDoor] > 0 && counts[SheetMatchLine] > 0) break;
            if (other.runSeed != f.runSeed || other.floor == f.floor || period > 766f) continue;
            var w = BsWorld(roots, profile, other, waiting, desk, period, "sheet key door " + other.Tag, out _, out _, out _, out _);
            period += 2f;
            var driver = w.gameObject.AddComponent<FrontRoomsWayCueDriver>();
            try
            {
                driver.Bind(w, null);
                driver.TickForTools(Dt);
                sampled.Add(other.Tag + ": " + SheetKeyDoorSamples(w, other.floor, driver.Way, other.door, radius, other.Tag, tally, bad, keyInputs));
            }
            finally
            {
                driver.Unbind();
                DropWorld(roots, w);
            }
        }
        var each = counts[SheetToGoal] > 0 && counts[SheetKeyDoor] > 0 && counts[SheetMatchLine] > 0;
        // the moved window shows the goal at least wherever the centred one did, and the fixed tie-break never has to choose
        if (counts[SheetToGoal] < tally.kindsCentred[SheetToGoal]) bad.Add("the goal on the sheet " + counts[SheetToGoal] + " times, the centred window " + tally.kindsCentred[SheetToGoal]);
        if (tally.ties > 0) bad.Add("the brute force's tie-break chose at " + tally.ties + " spots (the map's clamp is unique: never)");
        var seed = f.runSeed == profile.generation.seed ? "the shipped seed " + f.runSeed : "run seed " + f.runSeed + " (the profile's is " + profile.generation.seed + ")";
        var moved = new List<string>();
        var centred = new List<string>();
        for (var k = 0; k < counts.Length; k++)
        {
            moved.Add(SheetRouteKinds[k] + " " + counts[k]);
            centred.Add(SheetRouteKinds[k] + " " + tally.kindsCentred[k]);
        }
        var beyondOnSheet = keyInputs.Count(ki => SheetInWindow(ki, ki.route[ki.routeCount - 1]));
        var inset = SheetAgreedInset;
        Check(bad.Count == 0 && each,
            label + seed + ", every plain-walled side of the built cells within " + radius + " of the door (" + string.Join(", ", sampled.ToArray()) + " samples, "
            + watch.Elapsed.TotalSeconds.ToString("0.0") + " s). v3, the window moved: WindowFor's size and turn, YOU ARE HERE at least " + inset + " cells in from every edge "
            + "(SheetReaderInset " + mapInset + ", the game visual line's N " + SheetAgreedInset + "), "
            + "at the offset A's rule gives by brute force over every offset on the calm route up to its last routed cell, the field's dead end left out (rule 1, the route held to the goal, at "
            + tally.byGoal + " spots, exactly those with the goal on the moved sheet; rule 2, the longest leading run, at "
            + tally.byRun + "; the fixed tie-break chose at " + tally.ties + "), the centred window kept where that one would end the route short with no door (the dead end on the sheet) at "
            + tally.keptCentred + "; moved at " + tally.windowsMoved + " (at most " + tally.maxAcross + " cells across, " + tally.maxDeep
            + " deep), YOU ARE HERE exactly " + inset + " from an edge at " + tally.atInset + ". Under the moved window: " + string.Join(", ", moved.ToArray()) + " ("
            + tally.adjacent + " of the key doors on an edge of the reader's own cell, " + beyondOnSheet + " with the cell beyond on the sheet); under the centred one, the same spots: "
            + string.Join(", ", centred.ToArray()) + " (" + tally.adjacentCentred + " on the reader's own cell). "
            + "Its cells are EgressInput's reading of the map over that window, its goal, pose and EXIT EgressInput's. A route that reaches the goal on the sheet is kept, flag false; "
            + "one that does not ends just past the last door (not the EXIT's) it crosses while its cells are on the sheet, flagged, every earlier cell inside the window, "
            + "the drawer's KeyDoorOf passing, no door after it before the edge, KeyDoorAtReader exactly when that door is the route's step 0, the phone's copy stopping at that door "
            + "when the cell beyond it is on the sheet and running on past the paper only from a door on the window's edge; one with no such door keeps its MATCH LINE (or "
            + "its short end), flag false, a short end only under the centred window where the centred sheet has one too (no centred MATCH LINE turned short); "
            + "whatever the centred window held to the goal the moved one holds, and a key door on the reader's cell only where the centred window had one; "
            + "EgressInput (the office terminals' FLOOR PLAN page) is WindowFor's centred window with the field's own walk and the flag false at every sample"
            + (each ? "" : "; a kind is MISSING: widen the sample") + (bad.Count > 0 ? ": " + string.Join("; ", bad.Take(6).ToArray()) : ""));
        SheetKeyDoorDrawn(keyInputs, label);
    }

    // Every plain-walled side of every built cell within `radius` of `around` (a sheet hangs on a plain wall), each checked by
    // SheetKeyDoorSample. Returns how many.
    static int SheetKeyDoorSamples(FrontRoomsMapWorld world, int floor, FrontRoomsWayfinding way, GridCoord around, int radius, string tag, SheetWindowTally tally, List<string> bad,
        List<FrontRoomsEgressSheet.Input> keyInputs)
    {
        GridCoord target = default;
        var hasTarget = way != null && way.TryGetTarget(out target, out _);
        var n = 0;
        for (var y = around.y - radius; y <= around.y + radius; y++)
        for (var x = around.x - radius; x <= around.x + radius; x++)
        {
            var cell = new GridCoord(x, y);
            if (!world.IsBuilt(cell)) continue;
            for (var dir = 0; dir < 4; dir++)
            {
                if (world.SheetEdge(cell, FrontRoomsLostSheet.Step(cell, dir)) != EdgeKind.Wall) continue;
                n++;
                var why = SheetKeyDoorSample(world, floor, way, cell, dir, hasTarget, target, tally, keyInputs);
                if (why != null && bad.Count < 12) bad.Add(tag + " " + cell + " " + "ENWS"[dir] + ": " + why);
            }
        }
        return n;
    }

    // One sheet cell and wall side, by its own reading of the map. EgressInput (the office terminals' page): WindowFor's centred window,
    // the field's own walk over it (to the goal, to the first cell outside the window, or as far as the field leads), the flag false.
    // LostSheetInput (v3): WindowFor's size, YOU ARE HERE at least SheetAgreedInset cells in from each edge, at the offset A's rule gives
    // by brute force (SheetWindowBrute, on the route without the field's dead end), unless the route over that window would end short
    // of its edge with no door (SheetRectEndKind, off the map alone), when it is the centred window; its cells EgressInput's reading of
    // the map over that window (SheetCellsWrong); over it, it keeps a route that reaches the goal, ends any other just past the LAST door
    // (by the map's SheetEdge, which the input's cells must carry for the drawer; not the EXIT door) it crosses while its cells are still
    // inside the window, flagged, and keeps one with no such door, short of the edge only under the centred window where the centred
    // sheet is short too. Each spot's end is tallied under the moved window and, for comparison, under the centred one. Null when right;
    // a key-door input goes into keyInputs.
    static string SheetKeyDoorSample(FrontRoomsMapWorld world, int floor, FrontRoomsWayfinding way, GridCoord cell, int dir, bool hasTarget, GridCoord target,
        SheetWindowTally tally, List<FrontRoomsEgressSheet.Input> keyInputs)
    {
        var centred = FrontRoomsEgressSheet.WindowFor(cell, dir);
        var plain = world.EgressInput(cell, dir, 0f, way, floor);
        var lost = world.LostSheetInput(cell, dir, 0f, way, floor);
        var plainWalk = SheetFieldWalk(way, cell, centred, hasTarget, target);
        if (plain.min != new GridCoord(centred.xMin, centred.yMin) || plain.width != centred.width || plain.height != centred.height || plain.endsAtKeyDoor
            || !SheetSameRoute(plain, plainWalk, plainWalk.Count))
            return "EgressInput is not WindowFor's centred window with the field's own walk (" + plain.routeCount + " cells for " + plainWalk.Count + "), or flagged";
        // A: the window, by brute force over every offset, on the calm route walked past any window up to its last routed cell
        bool reaches;
        var full = SheetFullWalk(way, cell, hasTarget, target, out reaches);
        bool byGoal, tie;
        var want = SheetWindowBrute(centred, cell, full, reaches, out byGoal, out tie);
        if (byGoal) tally.byGoal++;
        else tally.byRun++;
        if (tie) tally.ties++;
        // the dead-end guard: a moved window whose route would end short of its edge with no door (the field's dead end on the sheet, no
        // MATCH LINE) gives way to the centred one
        var keptCentred = false;
        if ((want.xMin != centred.xMin || want.yMin != centred.yMin)
            && SheetRectEndKind(world, want, plain.exitCell, SheetFieldWalk(way, cell, want, hasTarget, target), hasTarget, target) == SheetShort)
        {
            keptCentred = true;
            tally.keptCentred++;
            want = centred;
        }
        var inset = SheetAgreedInset;
        if (lost.width != centred.width || lost.height != centred.height)
            return "LostSheetInput's window is " + lost.width + " x " + lost.height + ", not WindowFor's " + centred.width + " x " + centred.height;
        var ix = cell.x - lost.min.x;
        var iy = cell.y - lost.min.y;
        var near = Mathf.Min(Mathf.Min(ix, lost.width - 1 - ix), Mathf.Min(iy, lost.height - 1 - iy));
        if (near < inset) return "YOU ARE HERE sits " + near + " cells from an edge of the window at " + lost.min + " (at least " + inset + " wanted)";
        if (lost.min.x != want.xMin || lost.min.y != want.yMin)
            return "the window is at " + lost.min + ", A's rule by brute force puts it at (" + want.xMin + ", " + want.yMin + ") (rule " + (byGoal ? "1, the route held to the goal" : "2, the longest leading run")
                + (keptCentred ? ", the centred window kept: the moved one would end the route short with no door" : "")
                + "; the centred min (" + centred.xMin + ", " + centred.yMin + "), the route " + full.Count + " cells" + (reaches ? " to the goal" : "") + ")";
        var dx = Mathf.Abs(lost.min.x - centred.xMin);
        var dy = Mathf.Abs(lost.min.y - centred.yMin);
        if (dx + dy > 0) tally.windowsMoved++;
        var acrossIsX = dir == 1 || dir == 3;
        tally.maxAcross = Mathf.Max(tally.maxAcross, acrossIsX ? dx : dy);
        tally.maxDeep = Mathf.Max(tally.maxDeep, acrossIsX ? dy : dx);
        if (near == inset) tally.atInset++;
        var cellsWrong = SheetCellsWrong(world, lost, plain);
        if (cellsWrong != null) return "LostSheetInput's " + cellsWrong;
        if (lost.goal != plain.goal || lost.goalCell != plain.goalCell || lost.sheetCell != cell || lost.wallDir != dir || lost.along != plain.along || lost.glowCell != plain.glowCell
            || lost.position != plain.position || lost.rotation != plain.rotation || lost.exitCell != plain.exitCell || lost.exitStair != plain.exitStair
            || lost.exitLocked != plain.exitLocked || lost.floor != plain.floor || lost.stationFloor != plain.stationFloor || lost.sheet != 0 || lost.matchSheet != 0)
            return "LostSheetInput's goal, reader, pose or EXIT are not EgressInput's";
        // the centred window, for comparison: EgressInput's own cells and walk, then its last door
        int doorCentred;
        string wrong;
        var kindCentred = SheetEndKind(world, plain, plainWalk, hasTarget, target, out doorCentred, out wrong);
        if (wrong != null) return "EgressInput: " + wrong;
        tally.kindsCentred[kindCentred]++;
        var adjacentCentred = kindCentred == SheetKeyDoor && doorCentred == 0;
        if (adjacentCentred) tally.adjacentCentred++;
        // the lost sheet's own window: the field's own walk over it, and its end
        var rect = new RectInt(lost.min.x, lost.min.y, lost.width, lost.height);
        var walk = SheetFieldWalk(way, cell, rect, hasTarget, target);
        var n = walk.Count;
        int door;
        var kind = SheetEndKind(world, lost, walk, hasTarget, target, out door, out wrong);
        if (wrong != null) return "LostSheetInput: " + wrong;
        tally.kinds[kind]++;
        // rule 1 applies exactly when the goal is on the moved sheet with the route reaching it
        if (byGoal != (kind == SheetToGoal)) return "rule 1 " + (byGoal ? "held the route to the goal" : "had no offset") + ", yet the moved window's route ends " + SheetRouteKinds[kind];
        if (kindCentred == SheetToGoal && kind != SheetToGoal) return "the centred window holds the route to the goal, the moved one does not";
        // a short end (the route stops in a cell on the sheet, the field's dead end, with no door and no MATCH LINE) only under the centred
        // window itself, where the centred sheet is short too: a centred MATCH LINE never becomes one
        if (kind == SheetShort && (kindCentred != SheetShort || lost.min.x != centred.xMin || lost.min.y != centred.yMin))
            return "the route ends short of the edge with no door under the window at " + lost.min + ", where the centred window's ends " + SheetRouteKinds[kindCentred];
        if (kind != SheetKeyDoor && FrontRoomsMapWorld.KeyDoorAtReader(lost)) return "KeyDoorAtReader with no key door";
        if (kind == SheetToGoal) return lost.endsAtKeyDoor || !SheetSameRoute(lost, walk, n) ? "the route reaches the goal on the sheet, yet it is cut or flagged" : null;
        if (kind != SheetKeyDoor) return lost.endsAtKeyDoor || !SheetSameRoute(lost, walk, n) ? "no door before the window's edge, yet the route is cut or flagged" : null;
        if (door == 0) tally.adjacent++;
        if (!lost.endsAtKeyDoor) return "the flag is false with the door " + walk[door] + "-" + walk[door + 1] + " on the route";
        if (!SheetSameRoute(lost, walk, door + 2)) return "the route is " + lost.routeCount + " cells, not the field's walk to just past the door (" + (door + 2) + ")";
        if (FrontRoomsMapWorld.KeyDoorAtReader(lost) != (door == 0)) return "KeyDoorAtReader is " + FrontRoomsMapWorld.KeyDoorAtReader(lost) + " for the door at step " + door;
        if (door == 0 && !adjacentCentred) return "a key door on the reader's own cell where the centred window had a later one or none";
        var drawer = SheetDrawerRefuses(lost);
        if (drawer != null) return "the drawer would refuse it: " + drawer;
        for (var k = lost.routeCount - 1; k + 1 < n && rect.Contains(new Vector2Int(walk[k].x, walk[k].y)); k++)
            if (world.SheetEdge(walk[k], walk[k + 1]) == EdgeKind.Door && !SheetExitStep(plain, walk[k], walk[k + 1])) return "a later door " + walk[k] + "-" + walk[k + 1] + " before the window's edge";
        // The phone's copy carries the cut route. It runs on (past the paper) only when the cell beyond the door is off the sheet (a
        // door on the window's edge) and not the goal's; with that cell on the sheet it stops at the door, as the paper does.
        var phone = FrontRoomsMapWorld.PhoneSheetPlan(floor, lost, "plan:" + floor + ":sheet:test");
        var end = lost.route[lost.routeCount - 1];
        var runsOn = end != lost.goalCell && !SheetInWindow(lost, end);
        if (phone.route == null || phone.route.Length != lost.routeCount || phone.route[phone.route.Length - 1] != end || phone.routeContinues != runsOn)
            return "the phone's copy of the cut route (runs on " + phone.routeContinues + ", wanted " + runsOn + ")";
        keyInputs.Add(lost);
        return null;
    }

    // The end of a lost sheet's route over its input's own window: to the goal on the sheet; to the last door (not the EXIT's) it
    // crosses while its cells are on the sheet (door: that step, 0 = on an edge of the reader's own cell), read off the map's SheetEdge,
    // which the input's cells must carry for the drawer; to the MATCH LINE; or short of the edge with no door. walk: the field's own walk
    // over that window (SheetFieldWalk). wrong: an input side that is not SheetEdge's (the kind is then -1).
    static int SheetEndKind(FrontRoomsMapWorld world, FrontRoomsEgressSheet.Input input, List<GridCoord> walk, bool hasTarget, GridCoord target, out int door, out string wrong)
    {
        door = -1;
        wrong = null;
        var n = walk.Count;
        var last = walk[n - 1];
        if (hasTarget && last == target && SheetInWindow(input, target)) return SheetToGoal;
        for (var k = 0; k + 1 < n && SheetInWindow(input, walk[k]); k++)
        {
            var kind = world.SheetEdge(walk[k], walk[k + 1]);
            if (kind != SheetSideKind(input, walk[k], walk[k + 1]))
            {
                wrong = "the input's side " + walk[k] + "-" + walk[k + 1] + " is not SheetEdge's " + kind;
                return -1;
            }
            if (kind == EdgeKind.Door && !SheetExitStep(input, walk[k], walk[k + 1])) door = k;
        }
        if (door >= 0) return SheetKeyDoor;
        return SheetInWindow(input, last) ? SheetShort : SheetMatchLine;
    }

    // The field's own calm route from a cell, as EgressInput walks it (before v2 and still): the cell, then each next cell up to the
    // goal, or up to and including the first cell outside the window, or as far as the field leads.
    static List<GridCoord> SheetFieldWalk(FrontRoomsWayfinding way, GridCoord from, RectInt rect, bool hasTarget, GridCoord target)
    {
        var path = new List<GridCoord> { from };
        if (!hasTarget) return path;
        var at = from;
        while (path.Count < FrontRoomsLostSheet.RouteMax && at != target && way.Route(at, out var d))
        {
            at = FrontRoomsLostSheet.Step(at, d);
            path.Add(at);
            if (!rect.Contains(new Vector2Int(at.x, at.y))) break;
        }
        return path;
    }

    // v3: the same calm route walked past any window, as the lost sheet's window is chosen by it: the field's own steps to the goal,
    // RouteMax cells, or as far as the field leads, up to its last cell with a route of its own or the goal (the field's dead end, the
    // unbuilt cell a frontier seed steps out into, is left out). reaches: it ends at the goal.
    static List<GridCoord> SheetFullWalk(FrontRoomsWayfinding way, GridCoord from, bool hasTarget, GridCoord target, out bool reaches)
    {
        var path = new List<GridCoord> { from };
        reaches = false;
        if (!hasTarget) return path;
        var at = from;
        while (path.Count < FrontRoomsLostSheet.RouteMax && at != target && way.Route(at, out var d))
        {
            var next = FrontRoomsLostSheet.Step(at, d);
            if (next != target && !way.Route(next, out _)) break;
            at = next;
            path.Add(at);
        }
        reaches = at == target;
        return path;
    }

    // v3, the dead-end guard: the end the field's own walk over a window gives, read off the map alone (SheetEdge; the EXIT door as the
    // drawer tells it), before any input is built over it: to the goal on the sheet; to a key door (a door, not the EXIT's, on a step
    // taken while its cells are on the sheet); to the MATCH LINE; or short of the edge with no door. walk: SheetFieldWalk over rect.
    static int SheetRectEndKind(FrontRoomsMapWorld world, RectInt rect, GridCoord exitCell, List<GridCoord> walk, bool hasTarget, GridCoord target)
    {
        var n = walk.Count;
        var last = walk[n - 1];
        if (hasTarget && last == target && rect.Contains(new Vector2Int(target.x, target.y))) return SheetToGoal;
        for (var k = 0; k + 1 < n && rect.Contains(new Vector2Int(walk[k].x, walk[k].y)); k++)
        {
            var a = walk[k];
            var b = walk[k + 1];
            var exitStep = a.x == exitCell.x && b.x == exitCell.x && Mathf.Min(a.y, b.y) == exitCell.y - 1 && Mathf.Max(a.y, b.y) == exitCell.y;
            if (world.SheetEdge(a, b) == EdgeKind.Door && !exitStep) return SheetKeyDoor;
        }
        return rect.Contains(new Vector2Int(last.x, last.y)) ? SheetShort : SheetMatchLine;
    }

    // v3, A's rule by brute force on the full calm route (SheetFullWalk; reaches: it ends at the goal): every offset of WindowFor's size
    // that keeps the reader's cell SheetAgreedInset cells in from each edge, each offset's leading run of route cells counted cell by
    // cell. Rule 1 on its own: the offsets whose run is the whole route to the goal, the least shift from the centred min (dx^2 + dy^2).
    // Rule 2 on its own: the offsets with the longest run, the least shift. Rule 1 when it has an offset (byGoal), else rule 2. The
    // offsets run min.y then min.x upward and a later one replaces the best only when strictly better, so the fixed tie-break is the
    // smaller min.y, then the smaller min.x; tie: the chosen rule's best was shared before that order (the map's clamp is unique: never).
    static RectInt SheetWindowBrute(RectInt centred, GridCoord reader, List<GridCoord> full, bool reaches, out bool byGoal, out bool tie)
    {
        var inset = SheetAgreedInset;
        int w = centred.width, h = centred.height;
        RectInt best1 = centred, best2 = centred;
        int shift1 = int.MaxValue, shift2 = int.MaxValue, run2 = -1;
        bool tie1 = false, tie2 = false;
        for (var my = reader.y - (h - 1 - inset); my <= reader.y - inset; my++)
        for (var mx = reader.x - (w - 1 - inset); mx <= reader.x - inset; mx++)
        {
            var r = new RectInt(mx, my, w, h);
            var run = 0;
            while (run < full.Count && r.Contains(new Vector2Int(full[run].x, full[run].y))) run++;
            var shift = (mx - centred.xMin) * (mx - centred.xMin) + (my - centred.yMin) * (my - centred.yMin);
            // rule 1: the whole route, to the goal
            if (reaches && run == full.Count)
            {
                if (shift < shift1)
                {
                    best1 = r;
                    shift1 = shift;
                    tie1 = false;
                }
                else if (shift == shift1) tie1 = true;
            }
            // rule 2: the longest leading run
            if (run > run2 || (run == run2 && shift < shift2))
            {
                best2 = r;
                run2 = run;
                shift2 = shift;
                tie2 = false;
            }
            else if (run == run2 && shift == shift2) tie2 = true;
        }
        byGoal = shift1 != int.MaxValue;
        tie = byGoal ? tie1 : tie2;
        return byGoal ? best1 : best2;
    }

    // v3: the input's cells over its own window as EgressInput reads the map: a cell inside the centred input's window is that input's
    // own (the same cell of the same map), any other the map's own reading (shown = built, or X with its chunk; each side SheetEdge where
    // the cell's chunk stands, else Wall; a door's bits EgressDoorBits; an arch's span ArchSpan). Null when right.
    static string SheetCellsWrong(FrontRoomsMapWorld world, FrontRoomsEgressSheet.Input input, FrontRoomsEgressSheet.Input centred)
    {
        if (input.cells == null || input.cells.Length != input.width * input.height) return "cells: " + (input.cells == null ? "none" : input.cells.Length + " for " + input.width * input.height);
        for (var j = 0; j < input.height; j++)
        for (var i = 0; i < input.width; i++)
        {
            var c = new GridCoord(input.min.x + i, input.min.y + j);
            var cell = input.cells[i + j * input.width];
            if (SheetInWindow(centred, c))
            {
                var o = centred.cells[(c.x - centred.min.x) + (c.y - centred.min.y) * centred.width];
                if (cell.flags != o.flags || !SameSide(cell.east, o.east) || !SameSide(cell.north, o.north) || !SameSide(cell.west, o.west) || !SameSide(cell.south, o.south))
                    return "cell " + c + " is not EgressInput's";
                continue;
            }
            var shown = world.IsBuilt(c) || (world.InExitArea(c) && world.IsChunkBuiltAt(c));
            if (cell.flags != (shown ? FrontRoomsEgressSheet.CellShown : (byte)0)) return "cell " + c + " shown " + cell.flags + ", the map's " + shown;
            var built = world.IsChunkBuiltAt(c);
            for (var k = 0; k < 4; k++)
            {
                var nb = FrontRoomsLostSheet.Step(c, k);
                var side = k == 0 ? cell.east : k == 1 ? cell.north : k == 2 ? cell.west : cell.south;
                var want = new FrontRoomsEgressSheet.Side { kind = built ? world.SheetEdge(c, nb) : EdgeKind.Wall };
                if (built && want.kind == EdgeKind.Door) want.door = world.EgressDoorBits(c, nb);
                else if (built && want.kind == EdgeKind.Arch && world.ArchSpan(c, nb, out var at, out var width))
                {
                    want.at = at;
                    want.width = width;
                }
                if (!SameSide(side, want)) return "cell " + c + " side " + "ENWS"[k] + " " + side.kind + " (door " + side.door + "), the map's " + want.kind + " (door " + want.door + ")";
            }
        }
        return null;
    }

    // The input's route is exactly the walk's first `count` cells.
    static bool SheetSameRoute(FrontRoomsEgressSheet.Input input, List<GridCoord> walk, int count)
    {
        if (input.route == null || input.routeCount != count || input.route.Length < count || walk.Count < count) return false;
        for (var i = 0; i < count; i++) if (input.route[i] != walk[i]) return false;
        return true;
    }

    static bool SheetInWindow(FrontRoomsEgressSheet.Input input, GridCoord c) =>
        c.x >= input.min.x && c.y >= input.min.y && c.x < input.min.x + input.width && c.y < input.min.y + input.height;

    // The side of cell a toward its neighbour b as the input's cells hold it, what the drawer reads (Wall outside the window).
    static EdgeKind SheetSideKind(FrontRoomsEgressSheet.Input input, GridCoord a, GridCoord b)
    {
        if (!SheetInWindow(input, a)) return EdgeKind.Wall;
        var cell = input.cells[(a.x - input.min.x) + (a.y - input.min.y) * input.width];
        return b.x > a.x ? cell.east.kind : b.y > a.y ? cell.north.kind : b.x < a.x ? cell.west.kind : cell.south.kind;
    }

    // The EXIT door as the drawer tells it: N's north edge into X.
    static bool SheetExitStep(FrontRoomsEgressSheet.Input input, GridCoord a, GridCoord b) =>
        a.x == input.exitCell.x && b.x == input.exitCell.x && Mathf.Min(a.y, b.y) == input.exitCell.y - 1 && Mathf.Max(a.y, b.y) == input.exitCell.y;

    // The drawer's own check of the flag (FrontRoomsEgressSheetDraw.KeyDoorOf), read off the input: a step at least, every step a
    // 4-neighbour one, every cell before the last inside the window, the last step's edge a door by its first cell's side, not the
    // EXIT door when the goal is the EXIT. Null when it would draw the key door.
    static string SheetDrawerRefuses(FrontRoomsEgressSheet.Input input)
    {
        var n = input.route != null ? Mathf.Clamp(input.routeCount, 0, input.route.Length) : 0;
        if (n < 2) return "the route has no step";
        for (var k = 0; k + 1 < n; k++)
        {
            var a = input.route[k];
            var b = input.route[k + 1];
            if (Mathf.Abs(a.x - b.x) + Mathf.Abs(a.y - b.y) != 1) return "cells " + k + " and " + (k + 1) + " are not neighbours";
            if (!SheetInWindow(input, a)) return "cell " + k + " is outside the window";
        }
        var p = input.route[n - 2];
        var q = input.route[n - 1];
        var kind = SheetSideKind(input, p, q);
        if (kind != EdgeKind.Door) return "its last step crosses " + kind + ", not a door";
        if (input.goal == FrontRoomsEgressSheet.GoalKind.Exit && SheetExitStep(input, p, q)) return "its last step is the EXIT door";
        return null;
    }

    // The visual line's drawer on up to three key-door inputs (when their package is in this project), drawn as Hang has it drawn: the
    // plan and the word atlas through FrontRoomsEgressSheet's own ToPlan and CachedAtlas, FrontRoomsEgressSheetDraw.Build at the 1024
    // tier (CPU only, so with or without a GPU). Its notes must say it drew that door ("key door: the edge ..."), ended the route there
    // and drew no match line; never "key door asked, none drawn".
    static void SheetKeyDoorDrawn(List<FrontRoomsEgressSheet.Input> keyInputs, string label)
    {
        if (keyInputs.Count == 0) return;
        if (Resources.Load<TextAsset>(FrontRoomsEgressSheet.LayoutPath) == null) { Check(true, label + "the drawer not tried: the visual line's words and layout are not in this project"); return; }
        const System.Reflection.BindingFlags Hidden = System.Reflection.BindingFlags.NonPublic | System.Reflection.BindingFlags.Static;
        var toPlan = typeof(FrontRoomsEgressSheet).GetMethod("ToPlan", Hidden);
        var cached = typeof(FrontRoomsEgressSheet).GetMethod("CachedAtlas", Hidden);
        if (toPlan == null || cached == null) { Check(false, label + "FrontRoomsEgressSheet's ToPlan or CachedAtlas is gone: this row reads the drawer through them"); return; }
        var atlasArgs = new object[] { null };
        var atlas = cached.Invoke(null, atlasArgs) as FrontRoomsEgressSheetDraw.Atlas;
        if (atlas == null) { Check(false, label + "the drawer not tried: no word atlas (" + atlasArgs[0] + ")"); return; }
        var bad = new List<string>();
        var drawn = new List<string>();
        var step = Mathf.Max(1, keyInputs.Count / 3);
        for (var i = 0; i < keyInputs.Count && drawn.Count + bad.Count < 3; i += step)
        {
            var input = keyInputs[i];
            var tag = input.sheetCell + " " + "ENWS"[input.wallDir];
            var planArgs = new object[] { input, null };
            string log;
            try
            {
                var plan = toPlan.Invoke(null, planArgs) as FrontRoomsEgressSheetDraw.Plan;
                if (plan == null) { bad.Add(tag + ": ToPlan refused it (" + planArgs[1] + ")"); continue; }
                var made = FrontRoomsEgressSheetDraw.Build(plan, atlas, 2, false);
                log = made != null && made.log != null ? made.log : "";
            }
            catch (Exception e)
            {
                var inner = e.InnerException ?? e;
                bad.Add(tag + ": the drawing threw " + inner.GetType().Name + " " + inner.Message);
                continue;
            }
            var a = input.route[input.routeCount - 2];
            var b = input.route[input.routeCount - 1];
            var edge = "key door: the edge " + (a.y == b.y ? "east" : "north") + " of " + Mathf.Min(a.x, b.x) + "," + Mathf.Min(a.y, b.y);
            if (!log.Contains(edge) || !log.Contains("route: ends at the key door") || !log.Contains("match none") || log.Contains("key door asked"))
                bad.Add(tag + ": wanted \"" + edge + "\"; the notes: " + SheetDrawerNotes(log));
            else drawn.Add(tag + " (" + edge.Substring("key door: ".Length) + ", route " + input.routeCount + " cells)");
        }
        Check(bad.Count == 0 && drawn.Count > 0,
            label + "the visual line's drawer (FrontRoomsEgressSheetDraw.Build, 1024 tier) drew the door marked, the route ending at it and no match line for " + drawn.Count
            + " key-door inputs: " + string.Join("; ", drawn.ToArray()) + (bad.Count > 0 ? "; WRONG: " + string.Join("; ", bad.ToArray()) : ""));
    }

    // The drawer's notes on the layout and the route's end, on one line.
    static string SheetDrawerNotes(string log)
    {
        var lines = new List<string>();
        foreach (var line in log.Split('\n'))
            if (line.StartsWith("key door", StringComparison.Ordinal) || line.StartsWith("route:", StringComparison.Ordinal) || line.StartsWith("layout:", StringComparison.Ordinal))
                lines.Add(line.Trim());
        return lines.Count > 0 ? string.Join(" | ", lines.ToArray()) : "(none)";
    }

    // A stand-in phone for the store on sight (FrontRoomsPhoneLink.Phone): present, it keeps the plans it is handed, nothing else.
    sealed class SheetPhone : FrontRoomsPhoneLink.IPhone
    {
        public readonly List<FrontRoomsPhoneLink.Plan> plans = new List<FrontRoomsPhoneLink.Plan>();
        public bool Active => true;
        public bool Raised => false;
        public bool Up => false;
        public bool Docked => false;
        public bool HasCharger => false;
        public bool CanDock => false;
        public bool Dead => false;
        public bool ReaderOpen => false;
        public float Charge01 => 1f;
        public Vector3 DockPoint => Vector3.zero;
        public Vector3 DockNormal => Vector3.forward;
        public float Lift => 0f;
        public Rect BodyRect => default(Rect);
        public string KeyName => "TAB";
        public string PadName => "RB";
        public void GiveCharger() { }
        public void Dock(Vector3 point, Vector3 normal) { }
        public void Grab() { }
        public void StorePlan(FrontRoomsPhoneLink.Plan p) { plans.Add(p); }
        public void EnterRoom(int floor, GridCoord room, string name, FrontRoomsPhoneLink.Cell[] cells) { }
        public void AddMark(int floor, FrontRoomsPhoneLink.Mark kind, GridCoord cell) { }
        public void FileDocument(FrontRoomsPhoneLink.Document d) { }
        public void Happened(string condition) { }
        public void PlayEvent(FrontRoomsPhoneLink.PhoneEvent e, float seconds, string text) { }
        public void SetRoomDark(bool dark) { }
        public void RaiseOnMap(int floor) { }
    }

    // A frame for the seen latch from 0.9 m in front of a hung sheet at its centre's height: the viewport puts it mid-screen, the
    // player stands in its cell, and the hold keeps the director from hanging or moving anything (the seen test runs whatever holds).
    static FrontRoomsLostSheetDirector.Frame SheetSeenFrame(FrontRoomsLostSheetDirector.Sheet s, float now)
    {
        return new FrontRoomsLostSheetDirector.Frame
        {
            now = now, stage = 2, walked = 0f, hold = "the test", player = s.spot.cell,
            eye = s.input.position + s.input.rotation * Vector3.forward * .9f,
            heading = s.input.rotation * Vector3.back,
            viewport = p => new Vector3(.5f, .5f, 1f),
        };
    }

    // A READ target under a hung sheet, as the close-up's FrontRoomsInspect.Current is under the real frame (PlanKey finds its sheet by it).
    static FrontRoomsInspectable SheetProbe(GameObject root)
    {
        if (root == null) return null;
        var go = new GameObject("LOST SHEET probe") { hideFlags = HideFlags.DontSave };
        go.transform.SetParent(root.transform, false);
        return go.AddComponent<FrontRoomsInspectable>();
    }

    // The store on sight (FrontRooms3DGame.Phone.cs, PhoneStoreSeenSheet) on a game that never woke (inactive before its component: no
    // Awake, no run, no OnDestroy; its map, floor, phone run and director set as a run sets them). The play wiring first: the game's
    // own LostSheetRunBegin (with C on) must hand its director the game's PhoneStoreSeenSheet as SheetSeen, and this row's director
    // takes that very listener, so a run that drops or miswires it stores nothing here. Then the director's real latch, run from in
    // front of a sheet hung at a found spot: with no phone present a seen sheet stores nothing; with the phone present but no phone run
    // (UpdatePhonePlans' rule) nothing either; in a phone run the next one is in the phone's records under the key its close-up would
    // use (PlanKey on a READ target under it) before any close-up, one plan and one Event row; a second latch and a re-hang of the chunk
    // store nothing more and keep that key; seen past MaxSnapshots, its close-up still keys as stored, and a print the director does
    // not hold never takes a sheet's number key.
    static void SheetSeenStore(FrontRoomsMapWorld world, BsFloor f, FrontRoomsWayfinding way, List<FrontRoomsLostSheet.Spot> found, GridCoord avoid, string label1)
    {
        const System.Reflection.BindingFlags Hidden = System.Reflection.BindingFlags.NonPublic | System.Reflection.BindingFlags.Instance;
        var type = typeof(FrontRooms3DGame);
        var sessionField = type.GetField("eventsSession", System.Reflection.BindingFlags.NonPublic | System.Reflection.BindingFlags.Static);
        var session = sessionField != null ? (int)sessionField.GetValue(null) : 1;
        var keepPhone = FrontRoomsPhoneLink.Phone;
        var phone = new SheetPhone();
        var bad = new List<string>();
        var gameRoot = new GameObject("MAP INTERACTION TEST / sheet seen store game") { hideFlags = HideFlags.DontSave };
        gameRoot.SetActive(false);
        var director = new FrontRoomsLostSheetDirector(world, () => way, () => f.floor, null)
        {
            Hang = SheetStandIn,
            Ready = r => r != null,
            Ignore = c => world.Player != null && c.transform.IsChildOf(world.Player),
        };
        // C on for the run's own wiring (LostSheetRunBegin reads the profile's switch only).
        var switchOn = ScriptableObject.CreateInstance<FrontRoomsLevelProfile>();
        switchOn.lostSheet = true;
        FrontRoomsLostSheetDirector runDirector = null;
        var sheets = new List<FrontRoomsLostSheetDirector.Sheet>();
        string key = null;
        var number = 0;
        var rehung = 0;
        var spot = default(FrontRoomsLostSheet.Spot);
        try
        {
            var game = gameRoot.AddComponent<FrontRooms3DGame>();
            Action<string, object> set = (name, value) => type.GetField(name, Hidden).SetValue(game, value);
            // The rows' session number is set here, so Event never reads or writes PlayerPrefs (put back below).
            if (sessionField != null && session <= 0) sessionField.SetValue(null, 1);
            set("map", world);
            set("floor", f.floor);
            // The play wiring: LostSheetRunBegin (LostHelpRunBegin at a run's start) builds the run's director; its SheetSeen must be the
            // game's own PhoneStoreSeenSheet. That director is read and disposed; this row's director takes its listener.
            type.GetMethod("LostSheetRunBegin", Hidden).Invoke(game, new object[] { switchOn });
            runDirector = (FrontRoomsLostSheetDirector)type.GetField("sheetDirector", Hidden).GetValue(game);
            var wired = runDirector != null ? runDirector.SheetSeen : null;
            if (runDirector != null) runDirector.Dispose();
            if (wired == null || !ReferenceEquals(wired.Target, game) || wired.Method.Name != "PhoneStoreSeenSheet")
            {
                bad.Add("LostSheetRunBegin's director does not tell the game's PhoneStoreSeenSheet ("
                    + (runDirector == null ? "no director; -lostSheetOff given?" : wired == null ? "SheetSeen unset" : "it tells " + wired.Method.Name) + ")");
                return;
            }
            set("phoneRun", true);
            set("sheetDirector", director);
            director.SheetSeen = wired;
            var store = type.GetMethod("PhoneStoreSeenSheet", Hidden);
            var planKey = type.GetMethod("PlanKey", Hidden);
            var stored = (HashSet<string>)type.GetField("phonePlanStored", Hidden).GetValue(game);
            var events = (List<string>)type.GetField("events", Hidden).GetValue(game);
            Physics.SyncTransforms();
            foreach (var s in found)
            {
                var wall = FrontRoomsLostSheet.Step(s.cell, s.dir);
                var o = FrontRoomsMapWorld.WallOwnerChunk(s.cell, wall);
                if (o == avoid || MapGrid.ChunkOf(s.cell) == avoid || world.ChunkRoot(o) == null) continue;
                if (world.SheetEdge(s.cell, wall) != EdgeKind.Wall || director.Physical(s) != null) continue;
                spot = s;
                break;
            }
            if (!spot.valid) { bad.Add("no found spot off chunk " + avoid + " still on its wall with its box empty"); return; }
            // No phone: the latch holds, nothing is stored.
            FrontRoomsPhoneLink.Phone = null;
            var first = director.HangAt(spot, 0f);
            if (first == null) { bad.Add("no hang: " + director.LastRefusals); return; }
            sheets.Add(first);
            var seen0 = director.SeenCount;
            for (var i = 0; i < FrontRoomsLostSheet.SeenFrames; i++) director.Tick(SheetSeenFrame(first, 300f + i * Dt));
            if (director.SeenCount != seen0 + 1 || director.Live != null) bad.Add("the latch never held the first sheet (" + director.SeenCount + " seen)");
            if (stored.Count != 0 || phone.plans.Count != 0) bad.Add("stored with no phone present");
            // The phone present but no phone run (UpdatePhonePlans' rule): the latch holds, nothing is stored.
            FrontRoomsPhoneLink.Phone = phone;
            set("phoneRun", false);
            var offRun = director.HangAt(spot, 0f);
            if (offRun == null) { bad.Add("no hang off the phone run: " + director.LastRefusals); return; }
            sheets.Add(offRun);
            for (var i = 0; i < FrontRoomsLostSheet.SeenFrames; i++) director.Tick(SheetSeenFrame(offRun, 305f + i * Dt));
            if (director.SeenCount != seen0 + 2 || director.Live != null) bad.Add("the latch never held the sheet off the phone run");
            if (stored.Count != 0 || phone.plans.Count != 0) bad.Add("stored outside a phone run");
            set("phoneRun", true);
            // A phone run with the phone present: the next sheet seen is stored once, under its close-up's key, before any close-up.
            var second = director.HangAt(spot, 0f);
            if (second == null) { bad.Add("no second hang: " + director.LastRefusals); return; }
            sheets.Add(second);
            number = second.number;
            key = "plan:" + f.floor + ":sheet:" + second.number;
            var eventsBefore = events.Count;
            for (var i = 0; i < FrontRoomsLostSheet.SeenFrames; i++) director.Tick(SheetSeenFrame(second, 310f + i * Dt));
            if (director.SeenCount != seen0 + 3) bad.Add("the latch never held the second sheet");
            var closeUpKey = (string)planKey.Invoke(game, new object[] { "sheet", "placard_live_0", SheetProbe(second.root) });
            if (phone.plans.Count != 1) bad.Add(phone.plans.Count + " plans stored on sight");
            else
            {
                var p = phone.plans[0];
                if (p.id != key || closeUpKey != key) bad.Add("keys: stored " + p.id + ", the close-up's " + closeUpKey + ", wanted " + key);
                if (p.kind != FrontRoomsPhoneLink.PlanKind.LostSheet || p.floor != f.floor || !p.hasYouAreHere || p.youAreHere != spot.cell) bad.Add("the plan's kind, floor or YOU ARE HERE");
                if (p.route == null || p.route.Length != second.input.routeCount || (second.input.routeCount > 0 && p.route[0] != spot.cell)) bad.Add("the plan's route is not the sheet's");
            }
            if (stored.Count != 1 || !stored.Contains(key)) bad.Add("phonePlanStored holds " + string.Join(", ", stored.ToArray()));
            var rows = events.Skip(eventsBefore).Count(e => e.Contains("plan stored on floor") && e.Contains(key) && e.Contains("on sight"));
            if (rows != 1) bad.Add(rows + " Event rows for the store");
            // A second latch (the listener told again) and more frames: nothing more.
            store.Invoke(game, new object[] { second });
            for (var i = 0; i < 3; i++) director.Tick(SheetSeenFrame(second, 320f + i * Dt));
            if (phone.plans.Count != 1 || stored.Count != 1) bad.Add("stored again on a second latch");
            // Its chunk built again: the three sheets hang again (snapshots), nothing more is stored, the key stays.
            var owner = FrontRoomsMapWorld.WallOwnerChunk(spot.cell, FrontRoomsLostSheet.Step(spot.cell, spot.dir));
            var rehungBefore = director.Rehung;
            world.RebuildChunk(owner);
            rehung = director.Rehung - rehungBefore;
            var probe = SheetProbe(second.root);
            var rehungKey = probe != null ? (string)planKey.Invoke(game, new object[] { "sheet", "placard_live_1", probe }) : null;
            if (rehung != 3 || second.root == null || second.root.transform.parent != world.ChunkRoot(owner).transform) bad.Add(rehung + " re-hung");
            if (phone.plans.Count != 1 || stored.Count != 1) bad.Add("a re-hang stored");
            if (rehungKey != key) bad.Add("the re-hung sheet's key is " + rehungKey);
            // Seen past MaxSnapshots (no phone now): the three are no longer hung again, yet their frames stand, so the stored one's
            // close-up still keys as stored (SheetOf finds it); a print the director does not hold keys apart from every sheet number.
            FrontRoomsPhoneLink.Phone = null;
            for (var i = 0; i < FrontRoomsLostSheet.MaxSnapshots; i++)
            {
                var more = director.HangAt(spot, 0f);
                if (more == null) { bad.Add("no hang past the snapshots: " + director.LastRefusals); break; }
                sheets.Add(more);
                director.MarkSeenForTools(0f);
            }
            var droppedProbe = SheetProbe(second.root);
            var droppedKey = droppedProbe != null ? (string)planKey.Invoke(game, new object[] { "sheet", "placard_live_0", droppedProbe }) : null;
            if (director.SnapshotCount != FrontRoomsLostSheet.MaxSnapshots || droppedKey != key)
                bad.Add("past MaxSnapshots (" + director.SnapshotCount + " snapshots) the stored sheet's close-up keys " + droppedKey);
            var orphanKey = (string)planKey.Invoke(game, new object[] { "sheet", "placard_live_" + number, null });
            if (orphanKey == key) bad.Add("a print the director does not hold keys as sheet #" + number + ": " + orphanKey);
            if (phone.plans.Count != 1 || stored.Count != 1) bad.Add("stored with no phone present past the snapshots");
        }
        catch (Exception e)
        {
            // A reflected call wraps its exception: report the cause.
            var cause = e is System.Reflection.TargetInvocationException && e.InnerException != null ? e.InnerException : e;
            bad.Add(cause.GetType().Name + " " + cause.Message);
        }
        finally
        {
            FrontRoomsPhoneLink.Phone = keepPhone;
            if (sessionField != null && session <= 0) sessionField.SetValue(null, session);
            if (runDirector != null) runDirector.Dispose();
            var hung = new List<GameObject>();
            director.SnapshotRoots(hung);
            director.Dispose();
            foreach (var s in sheets) if (s != null && s.root != null) hung.Add(s.root);
            foreach (var h in hung) if (h != null) UnityEngine.Object.DestroyImmediate(h);
            UnityEngine.Object.DestroyImmediate(gameRoot);
            UnityEngine.Object.DestroyImmediate(switchOn);
            Check(bad.Count == 0,
                label1 + "stored on sight (v2) at " + spot + ": LostSheetRunBegin hands its director the game's PhoneStoreSeenSheet; a sheet seen (the director's latch) with no "
                + "phone present stores nothing, nor with the phone present outside a phone run; in a phone run the next one seen (#"
                + number + ") is in the phone's records as " + key + ", the key its close-up uses (PlanKey), before any close-up (PH3 then offers the phone at once): one plan, "
                + "its route the sheet's, one Event row; a second latch and its chunk's rebuild (" + rehung + " sheets re-hung) store nothing more and keep the key; seen past "
                + FrontRoomsLostSheet.MaxSnapshots + " snapshots its close-up still keys as stored, and a print the director does not hold keys apart"
                + (bad.Count > 0 ? ": " + string.Join("; ", bad.ToArray()) : ""));
        }
    }
}
