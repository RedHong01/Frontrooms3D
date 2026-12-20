using System;
using System.Collections.Generic;
using System.Linq;
using FrontRooms.Map;
using UnityEngine;

// ---------- OFFICE-PORT: the records and screens in the map's Office rooms (game visual's office_props_port, 2026-11-13 00:37) ----------
// FrontRoomsMapWorld.OfficeRecords (ON; -officeRecordsOff the rollback) sets FrontRoomsOfficeKit.MapRecords round each Office
// room's dressing call. OfficeRecordsRows runs, over several map seeds built with the switch off and on (MAP_GENERATION.md
// "Office records and screens"):
// OfficeRecordsSwitch (on by default; the kit's own default put back after every room; off = no records piece; every earlier
// piece the same node for node, on against off), OfficeRecordsWalk (1.0 m clear in front of every new piece inside the floor,
// 0.75 m for the one open drawer; 0.1 m off every keep-clear strip; every pair of strips joined through 1.0 m off stays joined
// on), OfficeRecordsColliders (files, carton stacks, the chair stack and the screens carry colliders), OfficeRecordsSight (the
// Relay's 1.6 m sight inside Office rooms, records against the tall spine panels), OfficeRecordsExit (no new piece hides the
// EXIT sign from a walkable spot 2-6 m away that saw it), and the LOD0 triangles the records add a room.
// Editor script: ASCII only, no tuples.
public static partial class FrontRoomsMapInteractionTests
{
    sealed class OfficeRoomShot
    {
        public Transform dressing;
        public Rect floor;
        public Rect[] clear;
        public Rect[] obstacles;
        public string key;
    }

    // A dressing piece in chunk-local metres: its low colliders' quads and its height range.
    sealed class DressPiece
    {
        public Transform t;
        public string name;
        public bool records;
        public List<Vector2[]> quads = new List<Vector2[]>();
        public List<bool> drawer = new List<bool>();   // the quad is the open drawer's (Kit_LateralFile_4_Open's front box)
        public List<Collider> colliders = new List<Collider>();
    }

    static readonly string[] RecordsPrefixes = { "Kit_LateralFile", "Kit_OpenShelfFile", "Kit_RecordsCarton", "Kit_StackChair_Stack6", "Kit_PanelFreestanding" };
    static readonly int[] RecordsSeeds = { 2554, 516574485, 20261001, 42, 1990, 31337, 7, 99, 777, 2026, 8080, 12345 };

    static bool RecordsPiece(string n)
    {
        foreach (var p in RecordsPrefixes) if (n.StartsWith(p, StringComparison.Ordinal)) return true;
        return false;
    }

    // Single cartons (on tops) and a lid have no collider by design.
    static bool RecordsSingleCarton(string n) => n.StartsWith("Kit_RecordsCarton", StringComparison.Ordinal) && !n.StartsWith("Kit_RecordsCarton_Stack", StringComparison.Ordinal)
        && !n.StartsWith("Kit_RecordsCarton_Sagging", StringComparison.Ordinal);

    static bool RecordsScreen(string n) => n.StartsWith("Kit_PanelFreestanding", StringComparison.Ordinal);

    static string RecordsKitName(string n)
    {
        var i = n.IndexOf(' ');
        var j = n.IndexOf('(');
        var cut = n.Length;
        if (i > 0) cut = Mathf.Min(cut, i);
        if (j > 0) cut = Mathf.Min(cut, j);
        return n.Substring(0, cut);
    }

    static FrontRoomsLevelProfile RecordsProfile(List<FrontRoomsLevelProfile> profiles, int seed)
    {
        var p = UnityEngine.Object.Instantiate(FrontRoomsLevelProfiles.Resolve());
        p.hideFlags = HideFlags.DontSave;
        p.generation = p.Generation(seed);
        profiles.Add(p);
        return p;
    }

    static FrontRoomsMapWorld RecordsWorld(List<GameObject> roots, List<FrontRoomsLevelProfile> profiles, int seed, bool on, float period, List<OfficeRoomShot> rooms)
    {
        var keep = FrontRoomsMapWorld.OfficeRecords;
        FrontRoomsMapWorld.OfficeRecords = on;
        FrontRoomsMapWorld.OfficeDressProbe = (d, f, c, o) =>
        {
            if (d == null || d.name != "office dressing") return;
            rooms.Add(new OfficeRoomShot { dressing = d, floor = f, clear = c ?? new Rect[0], obstacles = o ?? new Rect[0], key = ChunkKey(d.parent.name) + " " + f.ToString("F3") });
        };
        try
        {
            var w = World(roots, RecordsProfile(profiles, seed), period, "MAP INTERACTION TEST / office records " + seed + (on ? " on" : " off"));
            w.BuildForCapture();
            Physics.SyncTransforms();
            return w;
        }
        finally
        {
            FrontRoomsMapWorld.OfficeRecords = keep;
            FrontRoomsMapWorld.OfficeDressProbe = null;
        }
    }

    static void DropWorld(List<GameObject> roots, FrontRoomsMapWorld w)
    {
        if (w == null) return;
        var go = w.gameObject;
        roots.Remove(go);
        w.Release();
        UnityEngine.Object.DestroyImmediate(go);
    }

    static Vector2 Flat2(Transform frame, Vector3 world)
    {
        var l = frame.InverseTransformPoint(world);
        return new Vector2(l.x, l.z);
    }

    static Vector2[] RectQuad(Rect r) => new[] { new Vector2(r.xMin, r.yMin), new Vector2(r.xMax, r.yMin), new Vector2(r.xMax, r.yMax), new Vector2(r.xMin, r.yMax) };

    // A collider's floor footprint in the frame's XZ: a box's turned rectangle, else its world bounds.
    static Vector2[] ColliderQuad(Collider c, Transform frame)
    {
        var box = c as BoxCollider;
        if (box != null)
        {
            var t = box.transform;
            var e = box.size * .5f;
            var k = box.center;
            return new[]
            {
                Flat2(frame, t.TransformPoint(k + new Vector3(-e.x, 0f, -e.z))), Flat2(frame, t.TransformPoint(k + new Vector3(e.x, 0f, -e.z))),
                Flat2(frame, t.TransformPoint(k + new Vector3(e.x, 0f, e.z))), Flat2(frame, t.TransformPoint(k + new Vector3(-e.x, 0f, e.z))),
            };
        }
        var b = c.bounds;
        var lo = frame.InverseTransformPoint(b.min);
        var hi = frame.InverseTransformPoint(b.max);
        return RectQuad(Rect.MinMaxRect(Mathf.Min(lo.x, hi.x), Mathf.Min(lo.z, hi.z), Mathf.Max(lo.x, hi.x), Mathf.Max(lo.z, hi.z)));
    }

    static bool QuadsSeparated(Vector2[] a, Vector2[] b, float tol)
    {
        for (var i = 0; i < a.Length; i++)
        {
            var e = a[(i + 1) % a.Length] - a[i];
            var n = new Vector2(-e.y, e.x);
            var len = n.magnitude;
            if (len < 1e-6f) continue;
            n /= len;
            float a0 = float.MaxValue, a1 = float.MinValue, b0 = float.MaxValue, b1 = float.MinValue;
            foreach (var p in a) { var d = Vector2.Dot(p, n); a0 = Mathf.Min(a0, d); a1 = Mathf.Max(a1, d); }
            foreach (var p in b) { var d = Vector2.Dot(p, n); b0 = Mathf.Min(b0, d); b1 = Mathf.Max(b1, d); }
            if (a1 - tol <= b0 || b1 - tol <= a0) return true;
        }
        return false;
    }

    // The largest gap between two convex quads along their edge normals (negative: they overlap by that much on every axis).
    static float QuadsGap(Vector2[] a, Vector2[] b)
    {
        var best = float.MinValue;
        foreach (var poly in new[] { a, b })
            for (var i = 0; i < poly.Length; i++)
            {
                var e = poly[(i + 1) % poly.Length] - poly[i];
                var n = new Vector2(-e.y, e.x);
                var len = n.magnitude;
                if (len < 1e-6f) continue;
                n /= len;
                float a0 = float.MaxValue, a1 = float.MinValue, b0 = float.MaxValue, b1 = float.MinValue;
                foreach (var p in a) { var d = Vector2.Dot(p, n); a0 = Mathf.Min(a0, d); a1 = Mathf.Max(a1, d); }
                foreach (var p in b) { var d = Vector2.Dot(p, n); b0 = Mathf.Min(b0, d); b1 = Mathf.Max(b1, d); }
                best = Mathf.Max(best, Mathf.Max(b0 - a1, a0 - b1));
            }
        return best;
    }

    // Two convex quads overlap by more than tol.
    static bool QuadsOverlap(Vector2[] a, Vector2[] b, float tol) => !QuadsSeparated(a, b, tol) && !QuadsSeparated(b, a, tol);

    static bool InQuad(Vector2[] q, Vector2 p)
    {
        var sign = 0;
        for (var i = 0; i < q.Length; i++)
        {
            var a = q[i];
            var b = q[(i + 1) % q.Length];
            var cr = (b.x - a.x) * (p.y - a.y) - (b.y - a.y) * (p.x - a.x);
            var s = cr > 0f ? 1 : cr < 0f ? -1 : 0;
            if (s == 0) continue;
            if (sign == 0) sign = s;
            else if (s != sign) return false;
        }
        return true;
    }

    // The room's dressing as pieces (its top-level children), each with its low colliders (bottom at most RelayHeight).
    static List<DressPiece> RecordsPieces(Transform dressing)
    {
        var frame = dressing.parent;
        var list = new List<DressPiece>();
        foreach (Transform child in dressing)
        {
            var p = new DressPiece { t = child, name = child.name, records = RecordsPiece(child.name) };
            foreach (var c in child.GetComponentsInChildren<Collider>(true))
            {
                if (c == null || !c.enabled || c.isTrigger) continue;
                p.colliders.Add(c);
                var b = c.bounds;
                var y0 = b.min.y - frame.position.y;
                var y1 = b.max.y - frame.position.y;
                if (y0 > ModuleUnits.RelayHeight || y1 < .05f) continue;
                p.quads.Add(ColliderQuad(c, frame));
                p.drawer.Add(p.name.StartsWith("Kit_LateralFile_4_Open", StringComparison.Ordinal) && child.InverseTransformPoint(b.center).z > .25f);
            }
            list.Add(p);
        }
        return list;
    }

    // Node for node: every transform under the dressing (depth first), the records' own subtrees left out when asked.
    static List<string> RecordsNodes(Transform dressing, bool skipRecords)
    {
        var list = new List<string>();
        var stack = new Stack<Transform>();
        for (var i = dressing.childCount - 1; i >= 0; i--) stack.Push(dressing.GetChild(i));
        while (stack.Count > 0)
        {
            var t = stack.Pop();
            if (skipRecords && t.parent == dressing && RecordsPiece(t.name)) continue;
            var p = t.localPosition;
            var r = t.localRotation;
            list.Add(t.name + " " + p.x.ToString("F4") + "," + p.y.ToString("F4") + "," + p.z.ToString("F4") + " " + r.x.ToString("F4") + "," + r.y.ToString("F4") + "," + r.z.ToString("F4") + "," + r.w.ToString("F4"));
            for (var i = t.childCount - 1; i >= 0; i--) stack.Push(t.GetChild(i));
        }
        return list;
    }

    // The band in front of a piece (its yaw snapped to the room's axes): from its front (the kit's bounds or its colliders, the
    // farther) aisle metres out, 5 cm narrower each side. back: the band behind it instead (screens).
    static Vector2[] RecordsBand(DressPiece p, Transform frame, float aisle, bool back)
    {
        var yaw = Quaternion.Inverse(frame.rotation) * p.t.rotation;
        var ys = Mathf.Round(yaw.eulerAngles.y / 90f) * 90f * Mathf.Deg2Rad;
        var f = new Vector2(Mathf.Sin(ys), Mathf.Cos(ys));
        var r = new Vector2(Mathf.Cos(ys), -Mathf.Sin(ys));
        var o = Flat2(frame, p.t.position);
        float u0 = float.MaxValue, u1 = float.MinValue, v0 = float.MaxValue, v1 = float.MinValue;
        foreach (var q in p.quads)
            foreach (var c in q)
            {
                var d = c - o;
                var u = Vector2.Dot(d, r);
                var v = Vector2.Dot(d, f);
                u0 = Mathf.Min(u0, u); u1 = Mathf.Max(u1, u); v0 = Mathf.Min(v0, v); v1 = Mathf.Max(v1, v);
            }
        var info = FrontRoomsKitLibrary.GetInfo(RecordsKitName(p.name));
        if (info != null)
        {
            u0 = Mathf.Min(u0, info.Min.x); u1 = Mathf.Max(u1, info.Max.x);
            v0 = Mathf.Min(v0, info.Min.z); v1 = Mathf.Max(v1, info.Max.z);
        }
        float a, b;
        if (back) { a = v0 - aisle; b = v0 - .01f; }
        else { a = v1 + .01f; b = v1 + aisle; }
        var ua = u0 + .05f;
        var ub = u1 - .05f;
        return new[] { o + r * ua + f * a, o + r * ub + f * a, o + r * ub + f * b, o + r * ua + f * b };
    }

    static bool BandFree(Vector2[] band, DressPiece self, List<DressPiece> pieces, Rect[] obstacles, Rect floor, out string why)
    {
        why = null;
        foreach (var c in band)
            if (c.x < floor.xMin - .01f || c.x > floor.xMax + .01f || c.y < floor.yMin - .01f || c.y > floor.yMax + .01f) { why = "past the floor's edge"; return false; }
        foreach (var o in obstacles)
            if (QuadsOverlap(band, RectQuad(o), .01f)) { why = "a column or module prop"; return false; }
        foreach (var p in pieces)
        {
            if (p == self) continue;
            foreach (var q in p.quads)
                if (QuadsOverlap(band, q, .01f)) { why = RecordsKitName(p.name); return false; }
        }
        return true;
    }

    // Every pair of keep-clear strips: joined through clearance on a 5 cm grid (cells at least clearance / 2 from every low
    // collider and obstacle, as the kit's own flood fill counts them). Returns, for each strip, the components it touches.
    static List<HashSet<int>> RecordsJoin(Rect floor, List<Vector2[]> quads, Rect[] clear, float clearance)
    {
        const float h = .05f;
        var nx = Mathf.Max(1, Mathf.CeilToInt(floor.width / h));
        var ny = Mathf.Max(1, Mathf.CeilToInt(floor.height / h));
        var solid = new bool[nx * ny];
        foreach (var q in quads)
        {
            float x0 = float.MaxValue, x1 = float.MinValue, z0 = float.MaxValue, z1 = float.MinValue;
            foreach (var c in q) { x0 = Mathf.Min(x0, c.x); x1 = Mathf.Max(x1, c.x); z0 = Mathf.Min(z0, c.y); z1 = Mathf.Max(z1, c.y); }
            var i0 = Mathf.Max(0, Mathf.FloorToInt((x0 - floor.xMin) / h)); var i1 = Mathf.Min(nx - 1, Mathf.CeilToInt((x1 - floor.xMin) / h));
            var j0 = Mathf.Max(0, Mathf.FloorToInt((z0 - floor.yMin) / h)); var j1 = Mathf.Min(ny - 1, Mathf.CeilToInt((z1 - floor.yMin) / h));
            for (var j = j0; j <= j1; j++)
                for (var i = i0; i <= i1; i++)
                    if (InQuad(q, new Vector2(floor.xMin + (i + .5f) * h, floor.yMin + (j + .5f) * h))) solid[i + j * nx] = true;
        }
        // Dilate the edge cells of the solid by the clearance's half (one cell of slack).
        var rad = Mathf.Max(0, Mathf.FloorToInt((clearance * .5f - h) / h));
        var offs = new List<int[]>();
        for (var dj = -rad; dj <= rad; dj++)
            for (var di = -rad; di <= rad; di++)
                if (di * di + dj * dj <= rad * rad) offs.Add(new[] { di, dj });
        var blocked = (bool[])solid.Clone();
        for (var j = 0; j < ny; j++)
            for (var i = 0; i < nx; i++)
            {
                if (!solid[i + j * nx]) continue;
                var edge = (i > 0 && !solid[i - 1 + j * nx]) || (i < nx - 1 && !solid[i + 1 + j * nx]) || (j > 0 && !solid[i + (j - 1) * nx]) || (j < ny - 1 && !solid[i + (j + 1) * nx]);
                if (!edge) continue;
                foreach (var o in offs)
                {
                    var a = i + o[0];
                    var b = j + o[1];
                    if (a >= 0 && a < nx && b >= 0 && b < ny) blocked[a + b * nx] = true;
                }
            }
        var label = new int[nx * ny];
        var next = 0;
        var queue = new Queue<int>();
        for (var s = 0; s < nx * ny; s++)
        {
            if (blocked[s] || label[s] != 0) continue;
            next++;
            label[s] = next;
            queue.Enqueue(s);
            while (queue.Count > 0)
            {
                var c = queue.Dequeue();
                var ci = c % nx;
                var cj = c / nx;
                if (ci > 0 && !blocked[c - 1] && label[c - 1] == 0) { label[c - 1] = next; queue.Enqueue(c - 1); }
                if (ci < nx - 1 && !blocked[c + 1] && label[c + 1] == 0) { label[c + 1] = next; queue.Enqueue(c + 1); }
                if (cj > 0 && !blocked[c - nx] && label[c - nx] == 0) { label[c - nx] = next; queue.Enqueue(c - nx); }
                if (cj < ny - 1 && !blocked[c + nx] && label[c + nx] == 0) { label[c + nx] = next; queue.Enqueue(c + nx); }
            }
        }
        var touch = new List<HashSet<int>>();
        foreach (var r in clear)
        {
            var set = new HashSet<int>();
            var x0 = Mathf.Max(r.xMin, floor.xMin); var x1 = Mathf.Min(r.xMax, floor.xMax);
            var z0 = Mathf.Max(r.yMin, floor.yMin); var z1 = Mathf.Min(r.yMax, floor.yMax);
            if (x1 > x0 && z1 > z0)
            {
                var i0 = Mathf.Max(0, Mathf.FloorToInt((x0 - floor.xMin) / h)); var i1 = Mathf.Min(nx - 1, Mathf.CeilToInt((x1 - floor.xMin) / h) - 1);
                var j0 = Mathf.Max(0, Mathf.FloorToInt((z0 - floor.yMin) / h)); var j1 = Mathf.Min(ny - 1, Mathf.CeilToInt((z1 - floor.yMin) / h) - 1);
                for (var j = j0; j <= j1; j++)
                    for (var i = i0; i <= i1; i++)
                        if (label[i + j * nx] != 0) set.Add(label[i + j * nx]);
            }
            touch.Add(set);
        }
        return touch;
    }

    static bool StripsJoined(List<HashSet<int>> t, int a, int b) => t[a].Overlaps(t[b]);

    static void OfficeRecordsRows(List<GameObject> roots, List<FrontRoomsLevelProfile> profiles)
    {
        const string label = "office records: ";
        var kitDefault = FrontRoomsOfficeKit.MapRecords;
        Check(FrontRoomsMapWorld.OfficeRecords && !kitDefault,
            label + "the map's switch FrontRoomsMapWorld.OfficeRecords is " + FrontRoomsMapWorld.OfficeRecords + " by default (no -officeRecordsOff), the kit's own MapRecords " + kitDefault
            + " (the map sets it round each Office room's call)");

        int rooms = 0, roomsWithRecords = 0, pieces = 0, nodeRooms = 0, nodeBad = 0, offRecords = 0, kitLeft = 0;
        int drawerChecked = 0, drawerNear = 0;
        var drawerMinGap = float.MaxValue;
        int bandsChecked = 0, drawerBands = 0, keepChecked = 0, pairsOff = 0, pairsKept = 0, pairsKeptDrawer = 0, collidersOk = 0, collidersNeeded = 0;
        long trisSum = 0, trisMax = 0;
        var trisMaxRoom = "";
        var family = new SortedDictionary<string, int>();
        var bandBad = new List<string>();
        var keepBad = new List<string>();
        var joinBad = new List<string>();
        var nodeWhy = new List<string>();
        var colliderBad = new List<string>();
        // Relay sight (1.6 m), pairs of free floor points 1 m apart in each Office room.
        long sightPairs = 0, sightOpen = 0, sightOff = 0, sightOn = 0, lost1650 = 0, lostFiles = 0, lostOther = 0;
        int sightPoints = 0, areaLostNew = 0, areaLostTall = 0, sightRooms = 0, tallPanels = 0;
        var tallSeen = new HashSet<Transform>();
        float period = -211f;
        foreach (var seed in RecordsSeeds)
        {
            var offRooms = new List<OfficeRoomShot>();
            var onRooms = new List<OfficeRoomShot>();
            var off = RecordsWorld(roots, profiles, seed, false, period, offRooms);
            if (FrontRoomsOfficeKit.MapRecords != kitDefault) kitLeft++;
            var on = RecordsWorld(roots, profiles, seed, true, period - 2f, onRooms);
            if (FrontRoomsOfficeKit.MapRecords != kitDefault) kitLeft++;
            period -= 4f;
            var offByKey = new Dictionary<string, OfficeRoomShot>();
            foreach (var r in offRooms) if (r.dressing != null) offByKey[r.key] = r;
            foreach (var r in offRooms)
                if (r.dressing != null)
                    foreach (Transform c in r.dressing) if (RecordsPiece(c.name)) offRecords++;

            // Collider to category for the sight rays: 1 tall spine panel or post, 2 screen 1.65 m, 3 screen 1.35 m, 4 file unit,
            // 5 carton stack or chairs, 6 any other dressing piece; 0 (not listed) the room's shell, columns and the rest.
            var cat = new Dictionary<Collider, int>();
            foreach (var r in onRooms)
            {
                if (r.dressing == null) continue;
                foreach (var c in r.dressing.GetComponentsInChildren<Collider>(true))
                {
                    // The nearest kit above the collider (pods group their panels).
                    // Pod pieces carry their labels as names ("spine panel", "panel post"): a spine panel the 1.6 m ray can hit is a tall one.
                    var spine = false;
                    for (var a = c.transform; a != null && a != r.dressing; a = a.parent)
                        if (a.name == "spine panel" || a.name == "panel post") spine = true;
                    var t = c.transform;
                    while (t != null && t != r.dressing && !t.name.StartsWith("Kit_", StringComparison.Ordinal) && t.name != "spine panel" && t.name != "panel post") t = t.parent;
                    var n = t != null && t != r.dressing ? t.name : "";
                    var k = spine && c.bounds.max.y - r.dressing.position.y >= ModuleUnits.RelayEye ? 1
                        : n.StartsWith("Kit_CubiclePanelTall", StringComparison.Ordinal) || n.StartsWith("Kit_PanelPostTall", StringComparison.Ordinal) ? 1
                        : n.StartsWith("Kit_PanelFreestanding_1650", StringComparison.Ordinal) ? 2
                        : n.StartsWith("Kit_PanelFreestanding", StringComparison.Ordinal) ? 3
                        : n.StartsWith("Kit_LateralFile", StringComparison.Ordinal) || n.StartsWith("Kit_OpenShelfFile", StringComparison.Ordinal) ? 4
                        : RecordsPiece(n) ? 5 : 6;
                    cat[c] = k;
                    if (k == 1 && t != null && tallSeen.Add(t)) tallPanels++;
                }
            }
            const int newMask = (1 << 2) | (1 << 3) | (1 << 4) | (1 << 5);
            const int tallMask = 1 << 1;

            foreach (var r in onRooms)
            {
                if (r.dressing == null) continue;
                rooms++;
                var frame = r.dressing.parent;
                var all = RecordsPieces(r.dressing);
                var recs = all.Where(p => p.records).ToList();
                if (recs.Count > 0) roomsWithRecords++;
                long tris = 0;
                foreach (var p in recs)
                {
                    pieces++;
                    var kn = RecordsKitName(p.name);
                    family[kn] = family.TryGetValue(kn, out var fc) ? fc + 1 : 1;
                    var info = FrontRoomsKitLibrary.GetInfo(kn);
                    if (info != null) tris += info.triangles;
                    if (!RecordsSingleCarton(kn))
                    {
                        collidersNeeded++;
                        if (p.colliders.Count > 0 && p.quads.Count > 0) collidersOk++;
                        else if (colliderBad.Count < 6) colliderBad.Add(kn + " in " + r.key);
                    }
                }
                trisSum += tris;
                if (tris > trisMax) { trisMax = tris; trisMaxRoom = r.key; }

                // 1. Node for node against the room built with the switch off.
                if (offByKey.TryGetValue(r.key, out var twin))
                {
                    nodeRooms++;
                    var a = RecordsNodes(twin.dressing, false);
                    var b = RecordsNodes(r.dressing, true);
                    if (a.Count != b.Count || !a.SequenceEqual(b))
                    {
                        nodeBad++;
                        if (nodeWhy.Count < 3)
                        {
                            var i = 0;
                            while (i < a.Count && i < b.Count && a[i] == b[i]) i++;
                            nodeWhy.Add(r.key + " (" + a.Count + " / " + b.Count + " nodes, first difference at " + i + ": " + (i < a.Count ? a[i] : "-") + " | " + (i < b.Count ? b[i] : "-") + ")");
                        }
                    }
                }
                else { nodeBad++; if (nodeWhy.Count < 3) nodeWhy.Add(r.key + " has no twin in the off build"); }

                // 2. The walk in front of every new piece (screens: on one side, the aisle's), and the keep-clear strips.
                foreach (var p in recs)
                {
                    if (p.quads.Count == 0) continue;
                    var kn = RecordsKitName(p.name);
                    var open = kn == "Kit_LateralFile_4_Open";
                    bandsChecked++;
                    if (open) drawerBands++;
                    string why;
                    bool ok;
                    if (RecordsScreen(kn))
                    {
                        string why2;
                        ok = BandFree(RecordsBand(p, frame, FrontRoomsOfficeKit.MinAisle, false), p, all, r.obstacles, r.floor, out why)
                            | BandFree(RecordsBand(p, frame, FrontRoomsOfficeKit.MinAisle, true), p, all, r.obstacles, r.floor, out why2);
                        if (!ok) why = why + " / " + why2;
                    }
                    else ok = BandFree(RecordsBand(p, frame, open ? .75f : FrontRoomsOfficeKit.MinAisle, false), p, all, r.obstacles, r.floor, out why);
                    if (!ok && bandBad.Count < 8) bandBad.Add(kn + " in " + r.key + " at " + Flat2(frame, p.t.position).ToString("F2") + ": " + why);
                    for (var qi = 0; qi < p.quads.Count; qi++)
                        foreach (var c in r.clear)
                        {
                            var q = p.quads[qi];
                            if (p.drawer[qi])
                            {
                                // The open drawer: the kit keeps it out of every strip (its TouchesClear(dr, clear)), with no 0.1 m margin.
                                drawerChecked++;
                                var g = QuadsGap(q, RectQuad(c));
                                if (g < .1f) { drawerNear++; drawerMinGap = Mathf.Min(drawerMinGap, g); }
                                if (g < -.02f && keepBad.Count < 8) keepBad.Add(kn + "'s open drawer in " + r.key + " inside strip " + c.ToString("F2"));
                                continue;
                            }
                            keepChecked++;
                            var e = new Rect(c.xMin - .1f, c.yMin - .1f, c.width + .2f, c.height + .2f);
                            if (QuadsOverlap(q, RectQuad(e), .02f) && keepBad.Count < 8) keepBad.Add(kn + " in " + r.key + " within 0.1 m of strip " + c.ToString("F2"));
                        }
                }

                // 3. Every pair of strips joined through 1.0 m with the switch off stays joined on (0.75 m where the room's one
                //    drawer is out).
                if (r.clear.Length > 1)
                {
                    var offQuads = new List<Vector2[]>();
                    var onQuads = new List<Vector2[]>();
                    foreach (var o in r.obstacles) { offQuads.Add(RectQuad(o)); onQuads.Add(RectQuad(o)); }
                    foreach (var p in all) { onQuads.AddRange(p.quads); if (!p.records) offQuads.AddRange(p.quads); }
                    var tOff = RecordsJoin(r.floor, offQuads, r.clear, FrontRoomsOfficeKit.MinAisle);
                    var tOn = RecordsJoin(r.floor, onQuads, r.clear, FrontRoomsOfficeKit.MinAisle);
                    List<HashSet<int>> tDrawer = null;
                    var drawer = recs.Any(p => RecordsKitName(p.name) == "Kit_LateralFile_4_Open");
                    for (var i = 0; i < r.clear.Length; i++)
                        for (var j = i + 1; j < r.clear.Length; j++)
                        {
                            if (!StripsJoined(tOff, i, j)) continue;
                            pairsOff++;
                            if (StripsJoined(tOn, i, j)) { pairsKept++; continue; }
                            if (drawer)
                            {
                                if (tDrawer == null) tDrawer = RecordsJoin(r.floor, onQuads, r.clear, .75f);
                                if (StripsJoined(tDrawer, i, j)) { pairsKeptDrawer++; continue; }
                            }
                            if (joinBad.Count < 6) joinBad.Add(r.key + " strips " + r.clear[i].ToString("F2") + " - " + r.clear[j].ToString("F2"));
                        }
                }

                // 4. The Relay's sight at 1.6 m between free floor points 1 m apart (the same points on and off).
                var pts = new List<Vector3>();
                for (var z = r.floor.yMin + .5f; z <= r.floor.yMax - .5f; z += 1f)
                    for (var x = r.floor.xMin + .5f; x <= r.floor.xMax - .5f; x += 1f)
                    {
                        var wp = frame.TransformPoint(new Vector3(x, 0f, z));
                        if (Physics.CheckCapsule(wp + Vector3.up * .45f, wp + Vector3.up * 1.7f, .25f, ~0, QueryTriggerInteraction.Ignore)) continue;
                        pts.Add(wp + Vector3.up * ModuleUnits.RelayEye);
                    }
                if (pts.Count < 2) continue;
                sightRooms++;
                sightPoints += pts.Count;
                var seenOpen = new int[pts.Count];
                var seenOff = new int[pts.Count];
                var seenOn = new int[pts.Count];
                for (var i = 0; i < pts.Count; i++)
                    for (var j = i + 1; j < pts.Count; j++)
                    {
                        var d = pts[j] - pts[i];
                        var flags = 0;
                        foreach (var hit in Physics.RaycastAll(pts[i], d.normalized, d.magnitude, ~0, QueryTriggerInteraction.Ignore))
                            flags |= 1 << (cat.TryGetValue(hit.collider, out var k) ? k : 0);
                        sightPairs++;
                        var vOn = flags == 0;
                        var vOff = (flags & ~newMask) == 0;
                        var vOpen = (flags & ~(newMask | tallMask)) == 0;
                        if (vOpen) { sightOpen++; seenOpen[i]++; seenOpen[j]++; }
                        if (vOff) { sightOff++; seenOff[i]++; seenOff[j]++; }
                        if (vOn) { sightOn++; seenOn[i]++; seenOn[j]++; }
                        if (vOff && !vOn)
                        {
                            if ((flags & (1 << 2)) != 0) lost1650++;
                            else if ((flags & (1 << 4)) != 0) lostFiles++;
                            else lostOther++;
                        }
                    }
                var others = pts.Count - 1f;
                for (var i = 0; i < pts.Count; i++)
                {
                    if ((seenOff[i] - seenOn[i]) / others >= .1f) areaLostNew++;
                    if ((seenOpen[i] - seenOff[i]) / others >= .1f) areaLostTall++;
                }
            }
            DropWorld(roots, off);
            DropWorld(roots, on);
        }

        Check(kitLeft == 0 && offRecords == 0 && nodeRooms > 0 && nodeBad == 0,
            label + "off builds no records piece (" + offRecords + "); the kit's MapRecords is back at its default after every build (" + kitLeft + " left changed); on against off, every earlier piece of "
            + nodeRooms + " Office rooms over " + RecordsSeeds.Length + " seeds is the same node for node (" + nodeBad + " differ" + (nodeWhy.Count > 0 ? ": " + string.Join("; ", nodeWhy) : "") + ")");
        Check(roomsWithRecords * 2 >= rooms && pieces > 0,
            label + roomsWithRecords + " of " + rooms + " Office rooms got records (" + pieces + " pieces: " + string.Join(", ", family.Select(kv => kv.Key + " " + kv.Value)) + ")");
        Check(bandsChecked > 0 && bandBad.Count == 0,
            label + "walk: " + bandsChecked + " new pieces keep 1.0 m clear in front inside the floor (screens on their aisle side; the open drawer 0.75 m, " + drawerBands + " of them)"
            + (bandBad.Count > 0 ? "; " + string.Join("; ", bandBad) : ""));
        Check(keepChecked > 0 && keepBad.Count == 0,
            label + "walk: every new collider keeps 0.1 m off every keep-clear strip (doorways, arches, windows, the key, the Relay's entries, the start's strips; " + keepChecked + " pairs); "
            + "the open drawers' fronts stay out of every strip (" + drawerChecked + " pairs; the kit gives the drawer no 0.1 m margin: " + drawerNear + " within 0.1 m"
            + (drawerNear > 0 ? ", the closest " + drawerMinGap.ToString("0.000") + " m" : "") + ")" + (keepBad.Count > 0 ? "; " + string.Join("; ", keepBad) : ""));
        Check(pairsOff > 0 && joinBad.Count == 0,
            label + "walk: every pair of keep-clear strips joined through 1.0 m with the switch off stays joined on (" + pairsKept + " of " + pairsOff + " pairs at 1.0 m, "
            + pairsKeptDrawer + " at 0.75 m past the one open drawer)" + (joinBad.Count > 0 ? "; " + string.Join("; ", joinBad) : ""));
        Check(collidersNeeded > 0 && collidersOk == collidersNeeded,
            label + "colliders: " + collidersOk + " of " + collidersNeeded + " files, carton stacks, chair stacks and screens carry a low collider (single cartons on tops have none by design)"
            + (colliderBad.Count > 0 ? "; missing: " + string.Join(", ", colliderBad) : ""));
        var avg = rooms > 0 ? trisSum / (double)rooms : 0;
        var avgRec = roomsWithRecords > 0 ? trisSum / (double)roomsWithRecords : 0;
        Check(rooms > 0 && trisMax <= 90000,
            label + "cost: the records add " + (avg / 1000.0).ToString("0.0") + " k LOD0 triangles an Office room on average (" + (avgRec / 1000.0).ToString("0.0") + " k a room that has them), "
            + (trisMax / 1000.0).ToString("0.0") + " k at most (" + trisMaxRoom + "; the kits' sidecar counts; cap 90 k)");

        // The Relay's sight: the share of point pairs the 1.6 m ray joins, without the tall spine panels, off and on. The records may
        // take at most half as much again as the tall spine panels already take (2026-11-13: 1.77 points against 1.99, all of it
        // the 1.65 m screens), else the map asks for 1.35 m screens only.
        double P(long n) => sightPairs > 0 ? 100.0 * n / sightPairs : 0;
        var lossTall = P(sightOpen - sightOff);
        var lossNew = P(sightOff - sightOn);
        Check(sightPairs > 0 && lossNew <= Mathf.Max(1f, 1.5f * (float)lossTall),
            label + "Relay sight at 1.6 m over " + sightRooms + " Office rooms (" + sightPoints + " free points 1 m apart, " + sightPairs + " pairs): joined " + P(sightOpen).ToString("0.00")
            + " % without the " + tallPanels + " tall spine panels and posts, " + P(sightOff).ToString("0.00") + " % off (the tall panels take " + lossTall.ToString("0.00") + " points), " + P(sightOn).ToString("0.00")
            + " % on (the records take " + lossNew.ToString("0.00") + " points: 1.65 m screens " + P(lost1650).ToString("0.00") + ", 5-drawer and open-shelf files " + P(lostFiles).ToString("0.00")
            + ", other " + P(lostOther).ToString("0.00") + "); floor that loses sight of 10 % or more of its room: " + areaLostNew + " m2 to the records, " + areaLostTall + " m2 to the tall panels (of "
            + sightPoints + " m2)");

        OfficeRecordsExit(roots, profiles, label);
        OfficeRecordsRollback(roots, profiles, label);
    }

    // No new piece hides the EXIT sign from a walkable spot 2-6 m away that saw it (eye 1.62 m, the sign's centre).
    static void OfficeRecordsExit(List<GameObject> roots, List<FrontRoomsLevelProfile> profiles, string label)
    {
        var keep = FrontRoomsMapWorld.OfficeRecords;
        FrontRoomsMapWorld.OfficeRecords = true;
        try
        {
            var profile = FrontRoomsLevelProfiles.Resolve();
            var world = World(roots, profile, -241f, "MAP INTERACTION TEST / office records exit");
            world.BuildForCapture();
            var eye = world.Player;
            var seed = world.Seed;
            var start = world.CellOf(eye.position);
            var none = new CellRect(0, 0, 0, 0);
            int floors = 0, spots = 0, saw = 0, hidden = 0, near = 0, scanned = 0;
            var bad = new List<string>();
            for (var k = 0; k < 400 && floors < 24; k++)
            {
                var s = FrontRoomsExitPlanner.FloorSeed(seed, 9, k);
                world.NextFloor(s, 1, new RectInt(0, 0, 0, 0), default(GridCoord));
                var p = FrontRoomsExitPlanner.ChooseExit(world.Cache, none, start, s, FrontRoomsExitPlanner.Floor1BandMin, FrontRoomsExitPlanner.Floor1BandMax);
                if (!p.found) continue;
                scanned++;
                var n = p.frontCell;
                var office = false;
                for (var dy = -2; dy <= 2 && !office; dy++)
                    for (var dx = -2; dx <= 2 && !office; dx++)
                        if (world.Cache.ZoneOf(new GridCoord(n.x + dx, n.y + dy)).theme == ZoneTheme.Office) office = true;
                if (!office) continue;
                world.SetExitArea(p.exitCell);
                eye.position = world.CellCenter(n) + Vector3.up * .05f;
                world.Begin(eye, true);
                Physics.SyncTransforms();
                var sign = world.ExitSign;
                if (sign == null) continue;
                floors++;
                var signCols = new HashSet<Collider>(sign.GetComponentsInChildren<Collider>(true));
                var rs = sign.GetComponentsInChildren<Renderer>(true);
                if (rs.Length == 0) continue;
                var bounds = rs[0].bounds;
                foreach (var r in rs) bounds.Encapsulate(r.bounds);
                var target = bounds.center;
                var recordCols = new HashSet<Collider>();
                foreach (var d in world.GetComponentsInChildren<Transform>(true).Where(t => t.name == "office dressing"))
                    foreach (Transform child in d)
                        if (RecordsPiece(child.name))
                        {
                            var cs = child.GetComponentsInChildren<Collider>(true);
                            foreach (var c in cs) recordCols.Add(c);
                            var dp = child.position - target;
                            if (new Vector2(dp.x, dp.z).magnitude <= 9f) near++;
                        }
                var floorY = world.transform.position.y;
                for (var z = -6f; z <= 6f; z += .25f)
                    for (var x = -6f; x <= 6f; x += .25f)
                    {
                        var dist = Mathf.Sqrt(x * x + z * z);
                        if (dist < 2f || dist > 6f) continue;
                        var fp = new Vector3(target.x + x, floorY, target.z + z);
                        if (!world.IsBuilt(world.CellOf(fp))) continue;
                        if (Physics.CheckCapsule(fp + Vector3.up * .35f, fp + Vector3.up * 1.5f, .25f, ~0, QueryTriggerInteraction.Ignore)) continue;
                        // Something to stand on: the floor under the spot.
                        if (!Physics.Raycast(fp + Vector3.up * .3f, Vector3.down, .6f, ~0, QueryTriggerInteraction.Ignore)) continue;
                        spots++;
                        var from = fp + Vector3.up * ModuleUnits.PlayerEye;
                        var dv = target - from;
                        var before = true;
                        var byRecord = false;
                        foreach (var hit in Physics.RaycastAll(from, dv.normalized, dv.magnitude - .02f, ~0, QueryTriggerInteraction.Ignore))
                        {
                            if (signCols.Contains(hit.collider)) continue;
                            if (recordCols.Contains(hit.collider)) byRecord = true;
                            else before = false;
                        }
                        if (!before) continue;
                        saw++;
                        if (byRecord)
                        {
                            hidden++;
                            if (bad.Count < 6) bad.Add("seed " + s + " X " + p.exitCell + " from " + fp.ToString("F2"));
                        }
                    }
            }
            Check(floors > 0 && near > 0 && hidden == 0,
                label + "EXIT sign: over " + floors + " floors whose N has Office within 2 cells (" + scanned + " EXITs planned), " + near + " records pieces within 9 m of the sign (none in the 12 x 6 m before it, FrontRoomsMapWorld.ExitSignFloor); of "
                + spots + " walkable spots 2-6 m from it, " + saw + " see its centre from 1.62 m with the records left out and " + hidden + " lose it to a records piece"
                + (bad.Count > 0 ? " (" + string.Join("; ", bad) + ")" : ""));
            DropWorld(roots, world);
        }
        finally { FrontRoomsMapWorld.OfficeRecords = keep; }
    }

    // The rollback: OfficeRecords false builds every Office room without a records piece, as before the switch.
    static void OfficeRecordsRollback(List<GameObject> roots, List<FrontRoomsLevelProfile> profiles, string label)
    {
        var rooms = new List<OfficeRoomShot>();
        var w = RecordsWorld(roots, profiles, RecordsSeeds[0], false, -251f, rooms);
        var n = 0;
        foreach (var r in rooms)
            if (r.dressing != null)
                foreach (Transform c in r.dressing) if (RecordsPiece(c.name)) n++;
        Check(rooms.Count > 0 && n == 0, label + "rollback: with OfficeRecords false (-officeRecordsOff) " + rooms.Count + " Office rooms carry " + n + " records pieces");
        DropWorld(roots, w);
    }
}
