using System;
using System.Collections.Generic;
using FrontRooms.Map;
using UnityEngine;

/// <summary>
/// Level transitions (production, 2026-10-22): the RENOVATION kit, on about 3 in 10 border crossings
/// (Red, 2026-10-21). The Office is a 1990 fit-out still being built into Level 0: within three paper
/// drops (3 x 0.75 m) of a renovated Office | Level 0 crossing, the Level 0 face steps from paper to
/// stripped, primed and freshly painted drywall; the carpet is cut back 0.6 m to the slab; ceiling tiles
/// are out, askew or new; a few work props stand against the walls; compound halos round renovated
/// doors, windows and arches.
///
/// The map decides which crossing is renovated (FrontRoomsMapWorld.BorderRenovated, a seeded hash with the
/// share from the level profile); this kit only draws it. Changes from the 10-08 pick
/// (code/pick/FrontRoomsTransitionRenovationKit.cs.txt):
///  - no corner rule of its own: posts stay the map's (B0.1 today, codex C3 later); the kit builds only
///    the skins of band faces (ChunkBuild.Piece) on the map's own extents;
///  - Paper_Scrap and Paper_Peel are today's Level 0 print (L0_Wallpaper's print sandwich, mesh UVs);
///  - A12: nothing taller than 0.012 m in a door leaf's sweep (r 0.98 m + 0.05 m, both faces); tile stacks
///    keep out of the 1.2 m door keep-clear strip; halos sized from the DA casing;
///  - no floor props inside a room Furnish dresses or a module room, nor in another chunk's rooms;
///  - the ceiling's tiles out, askew and new sit on Level 0's 2'x2' print (0.6 m grid on every cell line, Red
///    2026-10-31 route B; they were laid on the 2'x4' print's 0.6 x 1.2 m slots before);
///  - the reduced tier (WebGL; handhelds under LOW or Low Power Mode): 12 mm tears, no props, scraps, tape,
///    islands or hanging strips, a straight carpet cut;
///  - the phone tier (iPhone / iPad, 2026-10-31): every desktop piece in the desktop's layout, paper and fray
///    sampled at PhoneStepMm (FrontRoomsTransitionKit.PhoneTier).
/// Render-only: nothing here changes zones, edges, doors or collision.
/// </summary>
public static partial class FrontRoomsTransitionKit
{
    public delegate void ArchFn(GridCoord a, bool alongX, out float width, out float centre);

    public static class RenoKit
    {
        /// <summary>Tools: a different pattern draw (salt 811 + RunSalt). 0 in the game.</summary>
        public static int RunSalt = 0;
        /// <summary>Counters for the report (reset by tools).</summary>
        public static readonly Dictionary<string, float> Stats = new Dictionary<string, float>();
        /// <summary>When set (tools only), every band box, slab strip, tear and prop is logged here in world metres.</summary>
        public static List<string> DebugLog;
        static string F(float v) => v.ToString("0.###", System.Globalization.CultureInfo.InvariantCulture);

        public enum Stage : byte { Paper, Stripped, Primer, Fresh }

        public const float Drop = .75f;
        const float Cell = MapGrid.CellSize, Half = ModuleUnits.WallHalf, Thick = ModuleUnits.WallThickness;
        const float StripDepth = .6f, SlabDrop = .007f, CutIn = .05f;
        // Stand-offs of the layers laid on a wall face (iteration 3). The map sits ~5.8 km from the
        // origin in captures (root 4992 m), where a float32 world coordinate is only good to ~0.5 mm,
        // so sub-millimetre layers z-fight in wedges at oblique views. Every layer keeps >= 2 ulp.
        const float PrintOff = .0022f, LipOff = .0010f, CoatOff = .0016f, TapeOff = .0026f;
        static readonly Stage[][] Patterns =
        {
            new[] { Stage.Fresh, Stage.Primer, Stage.Stripped },
            new[] { Stage.Stripped, Stage.Stripped },
            new[] { Stage.Stripped },
        };

        // ------------------------------------------------------------------ inputs

        /// <summary>A face key (cell a, the edge's axis, the side): a struct, no tuple.</summary>
        public struct FaceKey : IEquatable<FaceKey>
        {
            public int x, y, flags;
            public FaceKey(GridCoord a, bool alongX, bool sideB) { x = a.x; y = a.y; flags = (alongX ? 2 : 0) | (sideB ? 1 : 0); }
            public bool Equals(FaceKey o) => x == o.x && y == o.y && flags == o.flags;
            public override bool Equals(object o) => o is FaceKey k && Equals(k);
            public override int GetHashCode() => unchecked((x * 73856093) ^ (y * 19349663) ^ (flags * 83492791));
        }

        /// <summary>Where the kit's output goes (ChunkBuild): boxes and raw meshes per block (-1 = loose), props.</summary>
        public interface IOut
        {
            void Box(int block, Material mat, Vector3 centre, Vector3 size, float repeat = 1.2f);
            RawCmd Raw(int block, Material mat);
            /// <summary>A render-only prop; rect and height are its chunk-local keep-out for the wall fixtures.</summary>
            void Prop(string asset, Vector3 position, Quaternion rotation, Rect rect, float height);
        }

        /// <summary>What the kit asks the map (through the view), and where its output goes. One per chunk build.</summary>
        public sealed class Context
        {
            public Func<GridCoord, ZoneTheme> theme;
            public Func<GridCoord, float> ceiling;
            public Func<GridCoord, GridCoord, EdgeKind> edge;
            public ArchFn arch;
            public Func<GridCoord, bool> excluded;
            /// <summary>The map's BorderRenovated: the one decision which crossing is under renovation.</summary>
            public Func<GridCoord, GridCoord, bool> renovated;
            /// <summary>A cell of a room Furnish dresses (or a module room) in this chunk, or a cell of another chunk: no floor props there.</summary>
            public Func<GridCoord, bool> furnished;
            public int seed;
            public Mats mats;
            public bool reduced;
            /// <summary>The phone tier (FrontRoomsTransitionKit.PhoneTier): the desktop's pieces and layout, PhoneStepMm sampling.</summary>
            public bool phone;
            // Per chunk.
            public GridCoord cell0;          // map cell of chunk-local cell (0, 0)
            public Vector3 worldOrigin;      // world position of chunk-local (0, 0, 0)
            public IOut Out;
            public readonly Dictionary<FaceKey, Face> faces = new Dictionary<FaceKey, Face>();
            public readonly List<Rect> propRects = new List<Rect>();
            public readonly HashSet<FaceKey> extrasDone = new HashSet<FaceKey>();

            public void Begin(GridCoord chunkCell0, Vector3 chunkWorldOrigin)
            {
                cell0 = chunkCell0;
                worldOrigin = chunkWorldOrigin;
                faces.Clear();
                propRects.Clear();
                extrasDone.Clear();
                R = reduced;
                PhoneT = phone && !reduced;
            }

            public Vector3 Local(GridCoord cell) => new Vector3((cell.x - cell0.x) * Cell, 0f, (cell.y - cell0.y) * Cell);

            public bool Renovated(GridCoord p, GridCoord q) => renovated != null && renovated(p, q);

            // ---- A12: the leaf of every map door is double-acting and sweeps both faces (r 0.98 m about the
            // hinge, 0-95 degrees either way). Nothing taller than 0.012 m stands in the sweep + 0.05 m.

            /// <summary>Chunk-local hinge points of the map doors on the edges round cell (cx, cy) (map cells), with the leaf's closed direction.</summary>
            void Doors(int cx, int cy, List<Vector4> into)
            {
                for (var dy = -2; dy <= 2; dy++)
                    for (var dx = -2; dx <= 2; dx++)
                    {
                        var p = new GridCoord(cx + dx, cy + dy);
                        var e = new GridCoord(p.x + 1, p.y);
                        var n = new GridCoord(p.x, p.y + 1);
                        // The map's hinge: start + along * (Cell / 2 - DoorWidth / 2); the leaf runs on along +along.
                        if (edge(p, e) == EdgeKind.Door) into.Add(new Vector4((p.x + 1 - cell0.x) * Cell, (p.y - cell0.y) * Cell + (Cell - ModuleUnits.DoorWidth) * .5f, 0f, 1f));
                        if (edge(p, n) == EdgeKind.Door) into.Add(new Vector4((p.x - cell0.x) * Cell + (Cell - ModuleUnits.DoorWidth) * .5f, (p.y + 1 - cell0.y) * Cell, 1f, 0f));
                    }
            }

            readonly List<Vector4> doorScratch = new List<Vector4>();

            /// <summary>True when any point of the chunk-local XZ rect lies in a door leaf's swept sector (+ pad).</summary>
            public bool RectNearDoor(Rect r, float pad = SweepPad)
            {
                doorScratch.Clear();
                var cx = Mathf.FloorToInt(r.center.x / Cell) + cell0.x;
                var cy = Mathf.FloorToInt(r.center.y / Cell) + cell0.y;
                Doors(cx, cy, doorScratch);
                foreach (var d in doorScratch)
                {
                    var h = new Vector2(d.x, d.y);
                    var dir = new Vector2(d.z, d.w);
                    const int n = 6;
                    for (var i = 0; i <= n; i++)
                        for (var j = 0; j <= n; j++)
                        {
                            var p = new Vector2(Mathf.Lerp(r.xMin, r.xMax, i / (float)n), Mathf.Lerp(r.yMin, r.yMax, j / (float)n)) - h;
                            var m = p.magnitude;
                            if (m > SweepRadius + pad) continue;
                            // In the swept sector: within 95 degrees (+ 5) of the closed leaf's direction, or right at the hinge.
                            if (m < .05f || Vector2.Dot(p / m, dir) >= Mathf.Cos(100f * Mathf.Deg2Rad)) return true;
                        }
                }
                return false;
            }

            public bool NearDoor(Vector3 local, float radius) =>
                RectNearDoor(Rect.MinMaxRect(local.x - radius, local.z - radius, local.x + radius, local.z + radius));

            /// <summary>True when the rect enters a door's 1.2 m keep-clear strip on either face (the map's DoorClearDepth).</summary>
            public bool InDoorClear(Rect r)
            {
                doorScratch.Clear();
                var cx = Mathf.FloorToInt(r.center.x / Cell) + cell0.x;
                var cy = Mathf.FloorToInt(r.center.y / Cell) + cell0.y;
                Doors(cx, cy, doorScratch);
                foreach (var d in doorScratch)
                {
                    var alongX = d.z > .5f;
                    var depth = ModuleUnits.DoorClearDepth + Half;
                    var lo = (alongX ? d.x : d.y) - FrameKit.CasingReturn;
                    var hi = (alongX ? d.x : d.y) + ModuleUnits.DoorWidth + FrameKit.CasingReturn;
                    var line = alongX ? d.y : d.x;
                    var strip = alongX ? Rect.MinMaxRect(lo, line - depth, hi, line + depth) : Rect.MinMaxRect(line - depth, lo, line + depth, hi);
                    if (strip.Overlaps(r)) return true;
                }
                return false;
            }
        }

        /// <summary>Leaf sweep radius about the hinge (D1.6 / A12: 0.98 m) and the clearance round it.</summary>
        public const float SweepRadius = .98f, SweepPad = .05f;

        /// <summary>The reduced tier for the chunk being built (set by Context.Begin): coarser sampling, fewer details.</summary>
        static bool R;
        /// <summary>
        /// Tools only (measuring): the desktop's finest sampling step for torn and cut paper, remnants and fray, in metres
        /// (-transitionDetailMm N). 0 keeps the hero spec (4-4.5 mm). The game never sets it.
        /// </summary>
        public static float DetailStep = FloatArgMm("-transitionDetailMm");
        /// <summary>The phone tier for the chunk being built (set by Context.Begin; never with R): every desktop piece, PhoneStepMm sampling.</summary>
        static bool PhoneT;
        static float S(float desktop) => R ? Mathf.Max(desktop, .012f) : PhoneT ? Mathf.Max(desktop, PhoneStepMm * .001f) : DetailStep > 0f ? Mathf.Max(desktop, DetailStep) : desktop;

        static float FloatArgMm(string name)
        {
            try
            {
                var a = Environment.GetCommandLineArgs();
                for (var i = 0; i + 1 < a.Length; i++)
                    if (a[i] == name && float.TryParse(a[i + 1], System.Globalization.NumberStyles.Float, System.Globalization.CultureInfo.InvariantCulture, out var v)) return v * .001f;
            }
            catch { }
            return 0f;
        }

        /// <summary>
        /// The renovation's materials, each loaded on first use: the 94 MB of textures load with the first renovated
        /// crossing that is built, not at map start (a chunk with no renovated crossing loads none).
        /// </summary>
        public sealed class Mats
        {
            Material _fresh, _cutIn, _primer, _stripped, _compound, _slab, _backing, _scrap, _ceilingNew, _ceilingLoose, _carpetLoose,
                _plenum, _chalk, _tbar, _metal, _cable, _tape, _peel;
            public Material level0Ceiling;

            static Material M(ref Material slot, string n, Color fallback)
            {
                if (slot != null) return slot;
                return slot = FrontRoomsSurfaces.TryGet(n) ?? FrontRoomsSurfaces.Lit("Transition / " + n, fallback, .2f);
            }

            public Material fresh => M(ref _fresh, "Office_Wall_Fresh", new Color(.74f, .72f, .66f));
            public Material cutIn => M(ref _cutIn, "Office_Wall_CutIn", new Color(.75f, .73f, .67f));
            public Material primer => M(ref _primer, "Wall_Primer", new Color(.88f, .86f, .80f));
            public Material stripped => M(ref _stripped, "Wall_Stripped", new Color(.74f, .70f, .62f));
            public Material compound => M(ref _compound, "Wall_Compound", new Color(.90f, .89f, .86f));
            public Material slab => M(ref _slab, "Slab_Adhesive", new Color(.50f, .47f, .42f));
            public Material backing => M(ref _backing, "Paper_Backing", new Color(.88f, .86f, .80f));
            // The torn paper scraps and peeled strips are today's Level 0 print (L0_Wallpaper's sandwich, mesh UVs).
            public Material scrap => M(ref _scrap, "Paper_Scrap", new Color(.75f, .68f, .40f));
            public Material ceilingNew => M(ref _ceilingNew, "Office_Ceiling_New", new Color(.86f, .85f, .82f));
            public Material ceilingLoose => M(ref _ceilingLoose, "L0_CeilingTile_Loose", new Color(.80f, .78f, .71f));
            public Material carpetLoose => M(ref _carpetLoose, "Office_CarpetTile_Loose", new Color(.33f, .36f, .39f));
            public Material plenum => M(ref _plenum, "Plenum_Dark", new Color(.05f, .05f, .045f));
            public Material chalk => M(ref _chalk, "Chalk_Blue", new Color(.35f, .46f, .62f));
            public Material tbar => M(ref _tbar, "Painted_Metal", new Color(.85f, .84f, .80f));
            public Material metal => M(ref _metal, "Prop_Aluminium", new Color(.7f, .7f, .7f));
            public Material cable => M(ref _cable, "Prop_PlasticGrey", new Color(.22f, .22f, .22f));
            public Material tape => M(ref _tape, "Prop_TapeBeige", new Color(.80f, .72f, .57f));
            public Material peel => M(ref _peel, "Paper_Peel", new Color(.75f, .68f, .40f));

            static Mats cached;

            public static Mats Load(Material level0Ceiling)
            {
                if (cached != null && cached.level0Ceiling == level0Ceiling) return cached;
                return cached = new Mats { level0Ceiling = level0Ceiling };
            }

            public Material Of(Stage s, Material paper) =>
                s == Stage.Fresh ? fresh : s == Stage.Primer ? primer : s == Stage.Stripped ? stripped : paper;

            static readonly HashSet<string> GrimedNames = new HashSet<string> { "Office_Wall_Fresh", "Office_Wall_CutIn", "Wall_Primer", "Wall_Stripped", "Wall_Compound", "Paper_Peel" };

            /// <summary>The stage materials whose grime band reads the ceiling (one instance per ceiling height, no property block). By name, so asking loads nothing.</summary>
            public bool Grimed(Material m) => m != null && GrimedNames.Contains(m.name);
        }

        /// <summary>One wall edge as the map builds it (chunk-local metres).</summary>
        public struct Edge
        {
            public EdgeKind kind;
            public GridCoord a, b;           // map cells: a west/south, b east/north
            public bool alongX;              // true: a north edge (the wall runs along X)
            public Vector3 start, along, across;
            public float height;             // wall top
            public float lo, hi, top, sill;  // opening (metres along the edge), its top, window sill
            public Material wallA, wallB;
            public int blockA, blockB;
            public bool mayExtendStart, mayExtendEnd;
        }

        // ------------------------------------------------------------------ outputs

        public sealed class RawCmd
        {
            public int block;
            public Material mat;
            public readonly List<Vector3> v = new List<Vector3>();
            public readonly List<Vector3> n = new List<Vector3>();
            public readonly List<Vector2> uv = new List<Vector2>();
            public readonly List<int> t = new List<int>();

            public int Tris => t.Count / 3;
        }

        static void Count(string key, float add = 1f)
        {
            Stats.TryGetValue(key, out var v);
            Stats[key] = v + add;
        }

        // ------------------------------------------------------------------ hashing

        static uint Mix(uint h)
        {
            unchecked
            {
                h ^= h >> 16; h *= 0x7feb352du;
                h ^= h >> 15; h *= 0x846ca68bu;
                h ^= h >> 16;
                return h;
            }
        }

        static uint Hash(int a, int b, int c, int d)
        {
            unchecked
            {
                var h = Mix((uint)a ^ 0x9e3779b9u);
                h = Mix(h ^ (uint)b * 0x85ebca6bu);
                h = Mix(h ^ (uint)c * 0xc2b2ae35u);
                return Mix(h ^ (uint)d * 0x27d4eb2fu);
            }
        }

        static float Unit(uint h) => (h >> 8) * (1f / 16777216f);

        sealed class Rng
        {
            uint s;
            public Rng(uint seed) { s = seed | 1u; }
            public float Next() { s = Mix(s + 0x6d2b79f5u); return Unit(s); }
            public float Range(float a, float b) => a + (b - a) * Next();
            public int Int(int a, int bExclusive) => Mathf.Min(bExclusive - 1, a + (int)(Next() * (bExclusive - a)));
        }

        /// <summary>Smooth 1-D value noise in [-1, 1].</summary>
        static float Noise(uint seed, float x)
        {
            var i = Mathf.FloorToInt(x);
            var f = x - i;
            var a = Unit(Hash((int)seed, i, 0, 5)) * 2f - 1f;
            var b = Unit(Hash((int)seed, i + 1, 0, 5)) * 2f - 1f;
            f = f * f * (3f - 2f * f);
            return a + (b - a) * f;
        }

        /// <summary>The per-crossing pattern hash (60 % full / 25 % stripped only / 15 % one drop; prop and tile choices), salt 811.
        /// A separate draw from the map's BorderRenovated (salt 977), so the share never re-rolls a crossing's pattern.</summary>
        public static uint CrossingHash(Context c, GridCoord p, GridCoord q)
        {
            EdgeKey(p, q, out var ex, out var ey);
            return Hash(c.seed, ex * 31 + ey, 0, 811 + RunSalt);
        }

        static GridCoord Step(bool alongX) => alongX ? new GridCoord(1, 0) : new GridCoord(0, 1);
        static GridCoord Add(GridCoord a, GridCoord d, int k = 1) => new GridCoord(a.x + d.x * k, a.y + d.y * k);
        static bool Passable(EdgeKind k) => k == EdgeKind.Open || k == EdgeKind.Arch;
        public static void EdgeKey(GridCoord p, GridCoord q, out int ex, out int ey)
        {
            if (q.x < p.x || q.y < p.y) { var t = p; p = q; q = t; }
            ex = p.x * 2 + (q.x > p.x ? 1 : 0);
            ey = p.y;
        }

        static int EK1(GridCoord p, GridCoord q) { EdgeKey(p, q, out var ex, out _); return ex; }
        static int EK2(GridCoord p, GridCoord q) { EdgeKey(p, q, out _, out var ey); return ey; }

        // ------------------------------------------------------------------ the band

        /// <summary>One wall face: the stage of each drop (k = -1..4, metres [0.75k, 0.75k + 0.75] along the edge).</summary>
        public sealed class Face
        {
            public bool level0, band;
            public GridCoord room, other;
            public readonly Stage[] stage = new Stage[6];
            public readonly int[] n = { 99, 99, 99, 99, 99, 99 };
            public readonly List<Vector2> keepOut = new List<Vector2>();   // opening intervals (u), for props
            public bool continuesStart, continuesEnd, cornerStart, cornerEnd;
            public uint hash;
            public int pattern = -1;
            public Stage At(int k) => stage[Mathf.Clamp(k + 1, 0, 5)];
            public int N(int k) => n[Mathf.Clamp(k + 1, 0, 5)];
        }

        struct Event { public float lo, hi; public int pattern; public uint hash; }

        static int DropDistance(int k, in Event e)
        {
            if (Mathf.Abs(e.hi - e.lo) < 1e-4f)
            {
                var m = Mathf.RoundToInt(e.lo / Drop);
                return k < m ? m - 1 - k : k - m;
            }
            var kL = Mathf.FloorToInt((e.lo - 1e-4f) / Drop);
            var kR = Mathf.FloorToInt((e.hi + 1e-4f) / Drop);
            if (k <= kL) return kL - k;
            if (k >= kR) return k - kR;
            return 0;
        }

        public static Face FaceOf(Context c, GridCoord a, GridCoord b, bool alongX, bool sideB)
        {
            var key = new FaceKey(a, alongX, sideB);
            if (c.faces.TryGetValue(key, out var face)) return face;
            face = new Face { room = sideB ? b : a, other = sideB ? a : b };
            c.faces[key] = face;
            var R = face.room;
            var O = face.other;
            face.level0 = c.theme(R) == ZoneTheme.Level0;
            var step = Step(alongX);
            // Does the face run on straight past each post (a collinear wall piece there, and no wall across our side)?
            for (var d = -1; d <= 1; d += 2)
            {
                var collinear = c.edge(Add(a, step, d), Add(b, step, d)) != EdgeKind.Open;
                var across = c.edge(R, Add(R, step, d));
                var cont = collinear && Passable(across);
                if (d < 0) { face.continuesStart = cont; face.cornerStart = across != EdgeKind.Open; }
                else { face.continuesEnd = cont; face.cornerEnd = across != EdgeKind.Open; }
            }
            if (!face.level0 || (c.excluded != null && (c.excluded(R) || c.excluded(O)))) return face;

            var events = new List<Event>(4);
            void AddEvent(float lo, float hi, GridCoord p, GridCoord q)
            {
                // One stage pattern per border crossing (iteration 2): every face round one opening
                // shows the same state of the work, so a doorway never mixes "painted" and "only stripped".
                if (!c.Renovated(p, q)) return;
                var h = CrossingHash(c, p, q);
                var u = Unit(h);
                events.Add(new Event { lo = lo, hi = hi, hash = h, pattern = u < .60f ? 0 : u < .85f ? 1 : 2 });
            }
            // 1. The run crosses the border on its own side (open or arch crossing at a post).
            for (var d = -1; d <= 1; d += 2)
            {
                var R2 = Add(R, step, d);
                if (c.theme(R2) == ZoneTheme.Office && Passable(c.edge(R, R2))) AddEvent(d < 0 ? 0f : Cell, d < 0 ? 0f : Cell, R, R2);
            }
            var kind = c.edge(a, b);
            // 2. A border arch in this wall.
            if (c.theme(O) == ZoneTheme.Office && kind == EdgeKind.Arch)
            {
                c.arch(a, alongX, out var w, out var ctr);
                AddEvent(ctr - w * .5f, ctr + w * .5f, a, b);
                face.keepOut.Add(new Vector2(ctr - w * .5f, ctr + w * .5f));
            }
            if (kind == EdgeKind.Door) face.keepOut.Add(new Vector2((Cell - ModuleUnits.DoorWidth) * .5f, (Cell + ModuleUnits.DoorWidth) * .5f));
            if (kind == EdgeKind.Window) face.keepOut.Add(new Vector2((Cell - ModuleUnits.WindowWidth) * .5f, (Cell + ModuleUnits.WindowWidth) * .5f));
            // 3. A border opening (open or arch) in the collinear edge before or after, while the face runs on.
            for (var d = -1; d <= 1; d += 2)
            {
                var Rn = Add(R, step, d);
                var On = Add(O, step, d);
                if (c.theme(Rn) != ZoneTheme.Level0 || c.theme(On) != ZoneTheme.Office || !Passable(c.edge(R, Rn))) continue;
                var an = Add(a, step, d);
                var bn = Add(b, step, d);
                var k2 = c.edge(an, bn);
                if (k2 == EdgeKind.Open) { AddEvent(d * Cell, d * Cell + Cell, an, bn); face.keepOut.Add(new Vector2(d * Cell, d * Cell + Cell)); }
                else if (k2 == EdgeKind.Arch)
                {
                    c.arch(an, alongX, out var w2, out var c2);
                    AddEvent(c2 - w2 * .5f + d * Cell, c2 + w2 * .5f + d * Cell, an, bn);
                    face.keepOut.Add(new Vector2(c2 - w2 * .5f + d * Cell, c2 + w2 * .5f + d * Cell));
                }
            }
            foreach (var e in events) if (Mathf.Abs(e.hi - e.lo) < 1e-4f) face.keepOut.Add(new Vector2(e.lo, e.lo));
            if (events.Count == 0) return face;

            var best = 99;
            for (var k = -1; k <= 4; k++)
            {
                var s = Stage.Paper;
                var nMin = 99;
                foreach (var e in events)
                {
                    var nk = DropDistance(k, e);
                    var p = Patterns[e.pattern];
                    var se = nk < p.Length ? p[nk] : Stage.Paper;
                    if (se > s) s = se;
                    if (nk < nMin) nMin = nk;
                    if (nk < best) { best = nk; face.hash = e.hash; face.pattern = e.pattern; }
                }
                face.stage[k + 1] = s;
                face.n[k + 1] = nMin;
                if (s != Stage.Paper && k >= 0 && k <= 3) face.band = true;
            }
            return face;
        }

        // ------------------------------------------------------------------ walls

        struct Patch { public float u0, u1, y0, y1; public Material mat; }

        /// <summary>Door or window on a border, seen from its Level 0 face: the compound halo width (0.08-0.20 m past the trim).</summary>
        internal static bool Halo(Context c, in Edge e, Face face, bool sideB, out float hw)
        {
            hw = 0f;
            if (!face.level0 || (e.kind != EdgeKind.Door && e.kind != EdgeKind.Window && e.kind != EdgeKind.Arch)) return false;
            if (c.theme(face.other) != ZoneTheme.Office) return false;
            if (!c.Renovated(e.a, e.b)) return false;   // the frame kit owns undressed openings
            var r = Unit(Hash(c.seed, EK1(e.a, e.b), EK2(e.a, e.b), 907));
            // Doors and windows: 0.08-0.20 m of compound past the trim. Arches: the bead flange
            // (32 mm) and its first coat, 0.06-0.10 m, not yet cut in by the painter.
            hw = e.kind == EdgeKind.Arch ? .06f + .04f * r : .08f + .12f * r;
            return true;
        }

        internal static void Skin(Context c, in Edge e, Face face, bool sideB, Material paper, int block, float f, float t, float bottom, float top,
            bool halo, float hw, bool atOpeningStart, bool atOpeningEnd, bool startAtPost, bool endAtPost)
        {
            var o = c.Out;
            var ceiling = c.ceiling(face.room);
            var visibleTop = Mathf.Min(top, ceiling);
            // Cut along u: drop lines, halo edges.
            var cuts = new List<float> { f, t };
            for (var m = Mathf.CeilToInt(f / Drop); m * Drop < t; m++) if (m * Drop > f + 1e-4f) cuts.Add(m * Drop);
            float hu0 = 0f, hu1 = 0f, hy0 = 0f, hy1 = 0f;
            if (halo)
            {
                // Doors: from the DA casing outline (0.0488 beyond each jamb, head 2.1488); windows: from the map's trim line.
                var e2 = (e.kind == EdgeKind.Arch ? 0f : e.kind == EdgeKind.Door ? FrameKit.CasingReturn : ModuleUnits.TrimFace) + hw;
                hu0 = e.lo - e2; hu1 = e.hi + e2;
                hy0 = e.kind == EdgeKind.Window ? Mathf.Max(0f, e.sill - e2) : 0f;
                hy1 = Mathf.Min(e.top + e2, ceiling - .03f);
                if (hu0 > f + 1e-4f && hu0 < t - 1e-4f) cuts.Add(hu0);
                if (hu1 > f + 1e-4f && hu1 < t - 1e-4f) cuts.Add(hu1);
            }
            cuts.Sort();
            var patches = new List<Patch>();
            for (var i = 0; i + 1 < cuts.Count; i++)
            {
                var u0 = cuts[i];
                var u1 = cuts[i + 1];
                if (u1 - u0 < 1e-4f) continue;
                // Over the post (B0 reach) a skin keeps the stage of its own drop next to the post: its finish in the band-post rule.
                var k = Mathf.Clamp(Mathf.FloorToInt((u0 + u1) * .5f / Drop), 0, 3);
                var stage = face.level0 ? face.At(k) : Stage.Paper;
                var mat = face.level0 ? c.mats.Of(stage, paper) : paper;
                // Compound round a border opening: on any stage at arches (the bead is not cut in yet), on all but fresh paint at doors and windows.
                var inHalo = halo && (e.kind == EdgeKind.Arch || stage != Stage.Fresh) && (u0 + u1) * .5f > hu0 && (u0 + u1) * .5f < hu1;
                if (inHalo)
                {
                    // Compound inside the halo band, paper above and below it.
                    AddPatch(patches, u0, u1, bottom, top, mat, hy0, hy1, c.mats.compound);
                }
                else if (stage == Stage.Fresh)
                {
                    // The painter's brushed cut-in: 0.05 m under the ceiling and beside corners and jambs.
                    var cin0 = u0 <= f + 1e-4f && ((startAtPost && face.cornerStart) || atOpeningStart);
                    var cin1 = u1 >= t - 1e-4f && ((endAtPost && face.cornerEnd) || atOpeningEnd);
                    var a0 = cin0 ? Mathf.Min(u0 + CutIn, u1) : u0;
                    var a1 = cin1 ? Mathf.Max(u1 - CutIn, a0) : u1;
                    if (cin0) patches.Add(new Patch { u0 = u0, u1 = a0, y0 = bottom, y1 = top, mat = c.mats.cutIn });
                    if (cin1) patches.Add(new Patch { u0 = a1, u1 = u1, y0 = bottom, y1 = top, mat = c.mats.cutIn });
                    if (a1 - a0 > 1e-4f) AddPatch(patches, a0, a1, bottom, top, mat, visibleTop - CutIn, visibleTop, c.mats.cutIn);
                }
                else patches.Add(new Patch { u0 = u0, u1 = u1, y0 = bottom, y1 = top, mat = mat });
            }
            // Merge neighbours of one material and one height range.
            var merged = new List<Patch>();
            foreach (var p in patches)
            {
                var last = merged.Count - 1;
                if (last >= 0 && merged[last].mat == p.mat && Mathf.Abs(merged[last].y0 - p.y0) < 1e-4f && Mathf.Abs(merged[last].y1 - p.y1) < 1e-4f && Mathf.Abs(merged[last].u1 - p.u0) < 1e-4f)
                {
                    var m = merged[last]; m.u1 = p.u1; merged[last] = m;
                }
                else merged.Add(p);
            }
            var side = sideB ? 1f : -1f;
            foreach (var p in merged)
            {
                if (p.u1 - p.u0 < 1e-4f || p.y1 - p.y0 < 1e-4f) continue;
                var centre = e.start + e.along * ((p.u0 + p.u1) * .5f) + Vector3.up * ((p.y0 + p.y1) * .5f) + e.across * (side * Thick * .25f);
                o.Box(block, p.mat, centre, Abs(e.along * (p.u1 - p.u0) + e.across * (Thick * .5f) + Vector3.up * (p.y1 - p.y0)));
                if (p.mat != paper) Count("band m2 " + p.mat.name, (p.u1 - p.u0) * Mathf.Max(0f, Mathf.Min(p.y1, visibleTop) - p.y0));
                if (DebugLog != null && p.mat != paper) { var w = c.worldOrigin + centre; var sz = Abs(e.along * (p.u1 - p.u0) + e.across * (Thick * .5f)); DebugLog.Add("wall " + p.mat.name + " " + F(w.x - sz.x * .5f) + " " + F(w.z - sz.z * .5f) + " " + F(w.x + sz.x * .5f) + " " + F(w.z + sz.z * .5f) + " " + F(p.y0) + " " + F(p.y1)); }
            }
            if (!face.level0) return;

            // Torn paper edge on every paper | stripped drop line in this piece.
            var plane = e.start + e.across * (side * Half);
            var nrm = e.across * side;
            for (var m = Mathf.CeilToInt((f - 1e-4f) / Drop); m * Drop < t - 1e-4f; m++)
            {
                var ub = m * Drop;
                if (ub < -1e-4f || ub > Cell - 1e-4f) continue;
                if (ub <= f + 1e-4f && !(ub <= 1e-4f && f <= 1e-4f && face.continuesStart)) continue;
                var s0 = face.At(m - 1);
                var s1 = face.At(m);
                if ((s0 == Stage.Paper) == (s1 == Stage.Paper)) continue;
                var dir = s0 == Stage.Paper ? e.along : -e.along;
                var y1 = Mathf.Min(top, ceiling);
                if (y1 - bottom < .05f) continue;
                // Remnants stay inside the stripped drop and this piece (never into the next drop or an opening).
                var room = (s0 == Stage.Paper ? Mathf.Min(ub + Drop, t) - ub : ub - Mathf.Max(ub - Drop, f)) - .10f;   // clear of the next drop's roller edge
                if (halo) room = Mathf.Min(room, s0 == Stage.Paper ? hu0 - ub - .02f : ub - hu1 - .02f);
                var seed = Hash(c.seed, EK1(face.room, face.other) * 8 + m, EK2(face.room, face.other), sideB ? 61 : 67);
                Tear(c, block, plane + e.along * ub, dir, nrm, bottom, y1, seed, top >= ceiling - 1e-3f, bottom <= 1e-3f, room, paper);
                if (DebugLog != null) { var w = c.worldOrigin + plane + e.along * ub; DebugLog.Add("tear " + F(w.x) + " " + F(w.z)); }
                Count("tear lines");
                Count("tear m", y1 - bottom);
            }
            // Printed paper the scraper has not reached yet, inside each stripped drop (iteration 3):
            // 1-3 islands mid-wall with a torn rim and the white base layer showing round it. They keep
            // clear of the seam's own tongues and remnants, of the drop edges and of any halo.
            for (var m = Mathf.FloorToInt((f + 1e-4f) / Drop); m * Drop < t - 1e-4f && !R; m++)
            {
                if (face.At(m) != Stage.Stripped) continue;
                var d0 = Mathf.Max(f, m * Drop); var d1 = Mathf.Min(t, (m + 1) * Drop);
                var paperBefore = face.At(m - 1) == Stage.Paper; var paperAfter = face.At(m + 1) == Stage.Paper;
                var lo = Mathf.Max(d0 + (paperBefore && d0 <= m * Drop + 1e-4f ? .26f : .07f), m * Drop + .07f);
                var hi = Mathf.Min(d1 - (paperAfter && d1 >= (m + 1) * Drop - 1e-4f ? .26f : .07f), (m + 1) * Drop - .07f);
                if (halo) { if (hu0 < hi && hu1 > lo) { if (hu0 - lo > hi - hu1) hi = Mathf.Min(hi, hu0 - .05f); else lo = Mathf.Max(lo, hu1 + .05f); } }
                var yLo = bottom + (bottom <= 1e-3f ? .95f : .10f);
                var yHi = Mathf.Min(top, ceiling) - (top >= ceiling - 1e-3f ? .40f : .10f);
                if (hi - lo < .08f || yHi - yLo < .12f) continue;
                var irng = new Rng(Hash(c.seed, EK1(face.room, face.other) * 8 + m, EK2(face.room, face.other), sideB ? 131 : 137));
                var count = 1 + irng.Int(0, 3);
                var placedI = new List<Vector4>();
                for (var q = 0; q < count * 3 && placedI.Count < count; q++)
                {
                    var rx = irng.Range(.03f, Mathf.Min(.13f, (hi - lo) * .5f));
                    var ry = rx * irng.Range(.7f, 2.2f);
                    ry = Mathf.Min(ry, (yHi - yLo) * .5f);
                    var cu = irng.Range(lo + rx, hi - rx);
                    var cy = irng.Range(yLo + ry, yHi - ry);
                    if (hi - lo < 2f * rx || yHi - yLo < 2f * ry) continue;
                    var clash = false;
                    foreach (var pi in placedI) if (Mathf.Abs(pi.x - cu) < pi.z + rx + .03f && Mathf.Abs(pi.y - cy) < pi.w + ry + .03f) clash = true;
                    if (clash) continue;
                    placedI.Add(new Vector4(cu, cy, rx * 1.25f, ry * 1.25f));
                    Island(c, block, plane + e.along * cu + Vector3.up * cy, e.along, nrm, rx, ry, Hash(c.seed, m * 17 + q, EK1(face.room, face.other), EK2(face.room, face.other)), paper);
                    if (DebugLog != null) { var w = c.worldOrigin + plane + e.along * cu; DebugLog.Add("island " + F(w.x) + " " + F(w.z) + " " + F(cy) + " " + F(rx) + " " + F(ry)); }
                    Count("islands");
                }
            }
            // The primer roller's edge where it stopped short of a stripped drop: soft, uneven, 10-70 mm over.
            for (var m = Mathf.CeilToInt((f - 1e-4f) / Drop); m * Drop < t - 1e-4f; m++)
            {
                var ub = m * Drop;
                if (ub <= f + 1e-4f || ub > Cell - 1e-4f) continue;
                var s0 = face.At(m - 1);
                var s1 = face.At(m);
                if (!((s0 == Stage.Primer && s1 == Stage.Stripped) || (s0 == Stage.Stripped && s1 == Stage.Primer))) continue;
                var y1 = Mathf.Min(top, ceiling);
                if (y1 - bottom < .05f) continue;
                var into = s0 == Stage.Primer ? e.along : -e.along;
                var rs = Hash(c.seed, EK1(face.room, face.other) * 8 + m, EK2(face.room, face.other), sideB ? 83 : 89);
                RaggedOver(c.Out.Raw(block, c.mats.primer), plane + e.along * ub + Vector3.up * bottom, Vector3.up, into, nrm, y1 - bottom, rs, .035f, .028f, .30f);
                Count("roller edges");
            }
            if (!halo) return;
            var hseed = Hash(c.seed, EK1(e.a, e.b), EK2(e.a, e.b), sideB ? 71 : 73);
            if (e.kind == EdgeKind.Arch)
            {
                // Arches: the first coat of compound feathers 5-35 mm past the halo onto whatever stage is there.
                var fr = c.Out.Raw(block, c.mats.compound);
                var y0h = Mathf.Max(bottom, hy0);
                var y1h = Mathf.Min(top, hy1);
                if (hu0 > f + 1e-4f && hu0 < t - 1e-4f && y1h > y0h + .01f) Feather(fr, plane + e.along * hu0 + Vector3.up * y0h, Vector3.up, -e.along, nrm, y1h - y0h, hseed);
                if (hu1 > f + 1e-4f && hu1 < t - 1e-4f && y1h > y0h + .01f) Feather(fr, plane + e.along * hu1 + Vector3.up * y0h, Vector3.up, e.along, nrm, y1h - y0h, hseed + 1);
                if (hy1 > bottom + 1e-3f && hy1 < top - 1e-3f)
                {
                    var a = Mathf.Max(f, hu0);
                    var b = Mathf.Min(t, hu1);
                    if (b - a > .01f) Feather(fr, plane + e.along * a + Vector3.up * hy1, e.along, Vector3.up, nrm, b - a, hseed + 2);
                }
                Count("arch halos");
                return;
            }
            // Doors and windows: knife-cut paper round the new frame, where the drop outside the halo is still paper.
            if (hu0 > f + 1e-4f && hu0 < t - 1e-4f && face.At(Mathf.FloorToInt((hu0 - .01f) / Drop)) == Stage.Paper)
                CutLine(c, block, plane + e.along * hu0 + Vector3.up * Mathf.Max(bottom, hy0), Vector3.up, e.along, nrm, Mathf.Min(top, hy1) - Mathf.Max(bottom, hy0), hseed, paper);
            if (hu1 > f + 1e-4f && hu1 < t - 1e-4f && face.At(Mathf.FloorToInt((hu1 + .01f) / Drop)) == Stage.Paper)
                CutLine(c, block, plane + e.along * hu1 + Vector3.up * Mathf.Max(bottom, hy0), Vector3.up, -e.along, nrm, Mathf.Min(top, hy1) - Mathf.Max(bottom, hy0), hseed + 1, paper);
            if (hy1 > bottom + 1e-3f && hy1 < top - 1e-3f)
            {
                var a = Mathf.Max(f, hu0);
                var b = Mathf.Min(t, hu1);
                if (b - a > .01f && face.At(Mathf.FloorToInt((a + b) * .5f / Drop)) == Stage.Paper)
                    CutLine(c, block, plane + e.along * a + Vector3.up * hy1, e.along, Vector3.down, nrm, b - a, hseed + 2, paper);
            }
            if (e.kind == EdgeKind.Window && hy0 > bottom + 1e-3f && hy0 < top - 1e-3f)
            {
                var a = Mathf.Max(f, hu0);
                var b = Mathf.Min(t, hu1);
                if (b - a > .01f && face.At(Mathf.FloorToInt((a + b) * .5f / Drop)) == Stage.Paper)
                    CutLine(c, block, plane + e.along * a + Vector3.up * hy0, e.along, Vector3.up, nrm, b - a, hseed + 3, paper);
            }
            // Compound wiped past the cut onto the paper by the knife: 1-3 short smears per side (iteration 3).
            {
                var srng = new Rng(hseed + 11);
                var cmp = c.Out.Raw(block, c.mats.compound);
                void Smears(Vector3 p0, Vector3 run, Vector3 away, float len)
                {
                    if (len < .15f) return;
                    var k = 1 + srng.Int(0, 3);
                    for (var i = 0; i < k; i++)
                    {
                        var l = srng.Range(.06f, Mathf.Min(.30f, len * .5f));
                        var s0 = srng.Range(0f, len - l);
                        Smear(cmp, p0 + run * s0, run, away, nrm, l, srng.Range(.006f, .030f), Hash((int)hseed, i, 5, 77));
                        Count("compound smears");
                    }
                }
                var y0s = Mathf.Max(bottom, hy0); var y1s = Mathf.Min(top, hy1);
                if (hu0 > f + 1e-4f && hu0 < t - 1e-4f && y1s - y0s > .1f && face.At(Mathf.FloorToInt((hu0 - .01f) / Drop)) == Stage.Paper) Smears(plane + e.along * hu0 + Vector3.up * y0s, Vector3.up, -e.along, y1s - y0s);
                if (hu1 > f + 1e-4f && hu1 < t - 1e-4f && y1s - y0s > .1f && face.At(Mathf.FloorToInt((hu1 + .01f) / Drop)) == Stage.Paper) Smears(plane + e.along * hu1 + Vector3.up * y0s, Vector3.up, e.along, y1s - y0s);
                if (hy1 > bottom + 1e-3f && hy1 < top - 1e-3f)
                {
                    var a = Mathf.Max(f, hu0); var b = Mathf.Min(t, hu1);
                    if (b - a > .1f && face.At(Mathf.FloorToInt((a + b) * .5f / Drop)) == Stage.Paper) Smears(plane + e.along * a + Vector3.up * hy1, e.along, Vector3.up, b - a);
                }
            }
        }

        static void AddPatch(List<Patch> patches, float u0, float u1, float bottom, float top, Material mat, float y0, float y1, Material inner)
        {
            y0 = Mathf.Clamp(y0, bottom, top);
            y1 = Mathf.Clamp(y1, bottom, top);
            if (y0 > bottom + 1e-4f) patches.Add(new Patch { u0 = u0, u1 = u1, y0 = bottom, y1 = y0, mat = mat });
            if (y1 > y0 + 1e-4f) patches.Add(new Patch { u0 = u0, u1 = u1, y0 = y0, y1 = y1, mat = inner });
            if (top > y1 + 1e-4f) patches.Add(new Patch { u0 = u0, u1 = u1, y0 = y1, y1 = top, mat = mat });
        }

        // ------------------------------------------------------------------ paper geometry

        /// <summary>Wall frame of one tear: p0 on the seam at y = 0, dir from the paper into the stripped drop, nrm out of the wall.</summary>
        readonly struct Frame
        {
            public readonly Vector3 p0, dir, nrm;
            public Frame(Vector3 p0, Vector3 dir, Vector3 nrm) { this.p0 = p0; this.dir = dir; this.nrm = nrm; }
            public Vector3 W(float u, float y, float off) => p0 + dir * u + Vector3.up * y + nrm * off;
        }

        /// <summary>The white base layer's feathered band: 2.5-8 mm, thinner where vinyl and base tore together.</summary>
        static float LipWidth(uint seed, float s) => Mathf.Lerp(.0025f, .008f, .5f + .5f * Noise(seed, s / .03f)) * (Noise(seed + 5, s / .09f) < -.55f ? .3f : 1f);

        /// <summary>
        /// A torn paper edge on the seam between an intact drop and a stripped one:
        ///  - the seam tear: the print runs 3 mm back over the intact drop and 8-25 mm out over the
        ///    stripped one, with 2-3 tongues reaching 40-150 mm further (steep where the strip
        ///    snapped, a long tail below);
        ///  - remnants the scraper has not reached: a ragged patch at the floor (0.25-0.85 m high, up
        ///    to 0.55 m into the drop) and one under the ceiling (0.06-0.30 m);
        ///  - the white base layer in a 2.5-8 mm feathered lip outside every torn contour;
        ///  - the top 0.10 m of the seam curls 15-25 mm off the wall, its white back showing;
        ///  - a strip peeled down from the ceiling remnant hangs off the wall, its foot rolled.
        /// The print is the wall's own world-projected material, so it continues the drop exactly.
        /// 2.5-6 mm steps. No alpha, no shader noise.
        /// </summary>
        static void Tear(Context c, int block, Vector3 p0, Vector3 dir, Vector3 nrm, float y0, float y1, uint seed, bool atCeiling, bool atFloor, float room, Material paper)
        {
            var rng = new Rng(seed);
            var fr = new Frame(p0, dir, nrm);
            var len = y1 - y0;
            room = Mathf.Max(.012f, room);
            var tongues = 2 + rng.Int(0, 2);
            var tc = new float[tongues]; var tw = new float[tongues]; var ta = new float[tongues];
            for (var i = 0; i < tongues; i++) { tc[i] = rng.Range(.15f, Mathf.Max(.2f, len - .25f)); tw[i] = rng.Range(.03f, .08f); ta[i] = rng.Range(.04f, .15f); }
            var curl = atCeiling ? rng.Range(.015f, .025f) : 0f;
            float Depth(float s)
            {
                var d = .014f + .008f * Noise(seed, s / .17f) + .004f * Noise(seed + 11, s / .045f) + .0015f * Noise(seed + 23, s / .011f);
                for (var i = 0; i < tongues; i++)
                {
                    var x = (s - tc[i]) / tw[i];
                    d += ta[i] * (x > 0f ? Mathf.Exp(-x * x * 2.2f) : Mathf.Exp(-x * x * .30f));
                }
                return Mathf.Clamp(d, .005f, room);
            }
            float Lift(float s, float across)
            {
                if (curl <= 0f) return 0f;
                var z = s - (len - .10f);
                if (z <= 0f) return 0f;
                var q = z / .10f;
                return curl * q * q * (.35f + .65f * Mathf.Clamp01(across / .03f));
            }
            var print = c.Out.Raw(block, paper);
            var lip = c.Out.Raw(block, c.mats.backing);
            var back = curl > 0f ? c.Out.Raw(block, c.mats.backing) : null;
            var steps = Mathf.Max(2, Mathf.CeilToInt(len / S(.0045f)));
            Vector3 pA = default, pB = default, pL0 = default, pL1 = default;
            for (var i = 0; i <= steps; i++)
            {
                var s = len * i / steps;
                var d = Depth(s);
                // Outward normal of the contour u = d(s), in (u, y): (1, -d'(s)) normalised.
                var dd = (Depth(Mathf.Min(len, s + .003f)) - Depth(Mathf.Max(0f, s - .003f))) / .006f;
                var nl = 1f / Mathf.Sqrt(1f + dd * dd);
                var nU = nl; var nY = -dd * nl;
                var lw = LipWidth(seed + 37, s);
                var y = y0 + s;
                var A = fr.W(-.003f, y, PrintOff + Lift(s, 0f));
                var B = fr.W(d, y, PrintOff + Lift(s, d));
                var L0 = fr.W(d - .0015f * nU, y - .0015f * nY, LipOff + Lift(s, d));
                var L1 = fr.W(d + lw * nU, y + lw * nY, LipOff + Lift(s, d + lw));
                if (i > 0)
                {
                    Strip(print, pA, pB, B, A, nrm, dir);
                    if (!R) Strip(lip, pL0, pL1, L1, L0, nrm, dir);   // the reduced tier draws no white lip
                    if (back != null && s > len - .11f) Strip(back, pB, pA, A, B, -nrm, -dir);
                }
                pA = A; pB = B; pL0 = L0; pL1 = L1;
            }
            // Remnants the scraper has not reached: at the floor and under the ceiling.
            if (atFloor && room > .08f && rng.Next() < .8f)
            {
                Remnant(print, lip, fr, nrm, 1f, y0, rng.Range(.25f, Mathf.Min(.85f, len * .4f)), Mathf.Min(room, rng.Range(.18f, .55f)), rng.Range(.7f, 2.2f), seed + 201, out _);
                Count("remnants");
            }
            if (atCeiling && room > .08f && rng.Next() < .65f)
            {
                // Iteration 3: the paper trimmed into the ceiling line is the last to come off, so it
                // often runs most of the drop as a strip 4-22 cm deep.
                var longStrip = rng.Next() < .6f;
                var wd = longStrip ? Mathf.Min(room, rng.Range(.45f, .70f)) : Mathf.Min(room, rng.Range(.14f, .42f));
                var H = Remnant(print, lip, fr, nrm, -1f, y1, longStrip ? rng.Range(.06f, .22f) : rng.Range(.07f, .30f), wd, longStrip ? rng.Range(2.2f, 4f) : rng.Range(.6f, 1.8f), seed + 211, out var ok);
                Count("remnants");
                // One strip in two peeled down from it, still hanging.
                if (ok && wd > .10f && rng.Next() < .6f && !R)
                {
                    var w = Mathf.Min(rng.Range(.05f, .10f), wd * .5f);
                    var ua = rng.Range(.01f, wd * .55f - w * .2f);
                    var ya = y1 - Mathf.Max(H(ua), H(ua + w)) + .006f;
                    if (ya < y1 - .02f && !c.NearDoor(fr.W(ua + w * .5f, ya, 0f), .35f)) Hang(c, fr, ua, ya, w, rng.Range(.10f, .30f), rng, Mathf.Max(.05f, ya - y0 - .05f));
                }
            }
        }

        /// <summary>
        /// A ragged paper patch along a baseline (the floor, sgn +1, or the ceiling, sgn -1): height
        /// hb at the seam, tapering to nothing at wd, contour noise 4-30 mm, white lip outside it.
        /// Returns its height function.
        /// </summary>
        static Func<float, float> Remnant(RawCmd print, RawCmd lip, Frame fr, Vector3 nrm, float sgn, float yb, float hb, float wd, float pw, uint sd, out bool ok)
        {
            float H(float u)
            {
                var q = Mathf.Clamp01(u / wd);
                var shape = 1f - Mathf.Pow(q, pw);
                var h = hb * shape + (.03f * Noise(sd, u / .11f) + .011f * Noise(sd + 3, u / .03f) + .004f * Noise(sd + 7, u / .008f)) * Mathf.Clamp01(shape * 4f);
                return Mathf.Max(0f, h);
            }
            ok = wd >= .03f && hb >= .02f;
            if (!ok) return H;
            var steps = Mathf.Max(4, Mathf.CeilToInt((wd + .003f) / S(.004f)));
            Vector3 qa = default, qb = default, la = default, lb = default;
            for (var i = 0; i <= steps; i++)
            {
                var u = -.003f + (wd + .003f) * i / steps;
                var h = H(u);
                var dh = (H(Mathf.Min(wd, u + .003f)) - H(Mathf.Max(0f, u - .003f))) / .006f;
                var nl = 1f / Mathf.Sqrt(1f + dh * dh);
                var nU = -dh * nl; var nY = sgn * nl;
                var lw = LipWidth(sd + 41, u) * Mathf.Clamp01(h / .01f);
                var y = yb + sgn * h;
                var A = fr.W(u, yb, PrintOff);
                var B = fr.W(u, y, PrintOff);
                var L0 = fr.W(u - .0015f * nU, y - .0015f * nY, LipOff);
                var L1 = fr.W(u + lw * nU, y + lw * nY, LipOff);
                if (i > 0)
                {
                    if (h > 1e-4f || (qb - qa).sqrMagnitude > 1e-8f) Strip(print, qa, A, B, qb, nrm, fr.dir);
                    if (lw > 1e-4f && !R) Strip(lip, la, L0, L1, lb, nrm, fr.dir);
                }
                qa = A; qb = B; la = L0; lb = L1;
            }
            return H;
        }

        /// <summary>
        /// A strip peeled down off a ceiling remnant and left hanging: attached along w at ya, it
        /// leaves the wall in a widening arc (15-40 deg at its end), bows 2-8 mm across, and its
        /// foot rolls outward through 130-200 deg so the white back shows. Print side in the wall
        /// paper with mesh UVs taken from where it lay (the pattern continues the wall), back in
        /// Paper_Backing. Render-only (block -1).
        /// </summary>
        static void Hang(Context c, Frame fr, float ua, float ya, float w, float len, Rng rng, float maxDrop)
        {
            var printR = c.Out.Raw(-1, c.mats.peel);
            var backR = c.Out.Raw(-1, c.mats.backing);
            var nrm = fr.nrm;
            var tWorld = new Vector3(nrm.z, 0f, -nrm.x);   // the shader's PlanarFrame tangent for this face
            len = Mathf.Min(len, maxDrop * .8f);
            if (len < .06f) return;
            var thMax = rng.Range(.26f, .70f);
            var rc = rng.Range(.010f, .017f);
            var roll = rng.Range(2.3f, 3.5f);
            var bow = rng.Range(.002f, .008f);
            var twist = rng.Range(-.35f, .35f);
            var total = len + rc * roll;
            const int nu = 6;
            var nv = Mathf.CeilToInt(total / .008f);
            var pts = new Vector3[nu + 1, nv + 1];
            var fn = new Vector3[nu + 1, nv + 1];
            var flat = new Vector3[nu + 1, nv + 1];
            for (var i = 0; i <= nu; i++)
            {
                var x = w * i / nu;
                var k = 1f + twist * (x / w - .5f);
                var pos = Vector3.zero;
                var prevP = 0f;
                for (var j = 0; j <= nv; j++)
                {
                    var p = total * j / nv;
                    // Integrate the centre line with the angle at the segment midpoint.
                    var pm = (p + prevP) * .5f;
                    float Th(float q) => q <= len ? thMax * k * Mathf.Pow(q / len, 1.6f) : thMax * k + (q - len) / rc;
                    var th = Th(pm);
                    if (j > 0) pos += (Vector3.down * Mathf.Cos(th) + nrm * Mathf.Sin(th)) * (p - prevP);
                    prevP = p;
                    var thp = Th(p);
                    var front = Vector3.up * Mathf.Sin(thp) + nrm * Mathf.Cos(thp);
                    var across = 4f * (x / w) * (1f - x / w);
                    pts[i, j] = fr.W(ua + x, ya, PrintOff + .0004f) + pos + front * (bow * across * Mathf.Clamp01(p / (len * .5f)));
                    fn[i, j] = front;
                    flat[i, j] = fr.W(ua + x, ya - p, 0f);
                }
            }
            var wo = c.worldOrigin;
            Vector2 UV(Vector3 f) => new Vector2(Vector3.Dot(f + wo, tWorld), f.y + wo.y);
            for (var j = 0; j < nv; j++)
                for (var i = 0; i < nu; i++)
                {
                    var a = pts[i, j]; var b = pts[i + 1, j]; var cc = pts[i + 1, j + 1]; var d = pts[i, j + 1];
                    var n = (fn[i, j] + fn[i + 1, j] + fn[i + 1, j + 1] + fn[i, j + 1]).normalized;
                    AddQuadOriented(printR, a + n * .0002f, b + n * .0002f, cc + n * .0002f, d + n * .0002f, n, UV(flat[i, j]), UV(flat[i + 1, j]), UV(flat[i + 1, j + 1]), UV(flat[i, j + 1]));
                    AddQuadOriented(backR, a - n * .0002f, b - n * .0002f, cc - n * .0002f, d - n * .0002f, -n, UV(flat[i, j]), UV(flat[i + 1, j]), UV(flat[i + 1, j + 1]), UV(flat[i, j + 1]));
                }
            // The torn foot and sides: a thin white edge band so the paper has a visible thickness.
            Count("hanging strips");
        }

        /// <summary>
        /// A closed island of printed paper still stuck mid-wall (iteration 3): a ragged contour
        /// (an ellipse rx x ry broken by three octaves of noise and one or two torn tongues), the
        /// print as a fan 0.6 mm proud, and the white base layer in a 2.5-8 mm lip round it.
        /// </summary>
        static void Island(Context c, int block, Vector3 centre, Vector3 along, Vector3 nrm, float rx, float ry, uint seed, Material paper)
        {
            var print = c.Out.Raw(block, paper);
            var lip = c.Out.Raw(block, c.mats.backing);
            var rng = new Rng(seed);
            const int n = 56;
            var tongues = 1 + rng.Int(0, 2);
            var ta = new float[tongues]; var tw = new float[tongues]; var tl = new float[tongues];
            for (var i = 0; i < tongues; i++) { ta[i] = rng.Range(0f, Mathf.PI * 2f); tw[i] = rng.Range(.12f, .35f); tl[i] = rng.Range(.25f, .7f); }
            var pts = new Vector3[n]; var outs = new Vector3[n]; var dirs = new Vector3[n];
            for (var i = 0; i < n; i++)
            {
                var th = Mathf.PI * 2f * i / n;
                var k = 1f + .22f * Noise(seed, th * 2.2f) + .09f * Noise(seed + 7, th * 7f) + .035f * Noise(seed + 13, th * 23f);
                for (var j = 0; j < tongues; j++)
                {
                    var dth = Mathf.DeltaAngle(th * Mathf.Rad2Deg, ta[j] * Mathf.Rad2Deg) * Mathf.Deg2Rad;
                    k += tl[j] * Mathf.Exp(-(dth / tw[j]) * (dth / tw[j]));
                }
                k = Mathf.Max(.35f, k);
                var dir = along * Mathf.Cos(th) * rx + Vector3.up * Mathf.Sin(th) * ry;
                pts[i] = centre + dir * k;
                dirs[i] = (along * Mathf.Cos(th) * ry + Vector3.up * Mathf.Sin(th) * rx).normalized;   // outward normal of the ellipse
            }
            for (var i = 0; i < n; i++)
            {
                var lw = LipWidth(seed + 37, i * .013f);
                outs[i] = pts[i] + dirs[i] * lw;
            }
            var cen = centre + nrm * PrintOff;
            for (var i = 0; i < n; i++)
            {
                var j = (i + 1) % n;
                Tri(print, cen, pts[i] + nrm * PrintOff, pts[j] + nrm * PrintOff, nrm);
                Strip(lip, pts[i] - dirs[i] * .0015f + nrm * LipOff, pts[j] - dirs[j] * .0015f + nrm * LipOff, outs[j] + nrm * LipOff, outs[i] + nrm * LipOff, nrm, along);
            }
        }

        static bool Finite(Vector3 v) => !(float.IsNaN(v.x) || float.IsNaN(v.y) || float.IsNaN(v.z) || float.IsInfinity(v.x) || float.IsInfinity(v.y) || float.IsInfinity(v.z));

        static void Tri(RawCmd r, Vector3 a, Vector3 b, Vector3 c2, Vector3 nrm)
        {
            if (!Finite(a) || !Finite(b) || !Finite(c2)) { Count("dropped non-finite"); return; }
            var i = r.v.Count;
            r.v.Add(a); r.v.Add(b); r.v.Add(c2);
            for (var k = 0; k < 3; k++) r.n.Add(nrm);
            r.uv.Add(new Vector2(a.x + a.z, a.y)); r.uv.Add(new Vector2(b.x + b.z, b.y)); r.uv.Add(new Vector2(c2.x + c2.z, c2.y));
            if (Vector3.Dot(Vector3.Cross(b - a, c2 - a), nrm) > 0f) { r.t.Add(i); r.t.Add(i + 1); r.t.Add(i + 2); }
            else { r.t.Add(i); r.t.Add(i + 2); r.t.Add(i + 1); }
        }

        /// <summary>Quad from four points (a, b along the bottom edge; c, d top), wound to face nrm.</summary>
        static void Strip(RawCmd r, Vector3 a, Vector3 b, Vector3 c2, Vector3 d, Vector3 nrm, Vector3 uDir)
        {
            if (!Finite(a) || !Finite(b) || !Finite(c2) || !Finite(d)) { Count("dropped non-finite"); return; }
            var face = Vector3.Cross(b - a, d - a);
            var nn = face.sqrMagnitude > 1e-12f ? FrontRoomsSurfaces.FaceNormal(face, nrm) : nrm;   // the lip's quads are 1 to 40 mm2
            if (Vector3.Dot(nn, nrm) < 0f) nn = -nn;
            var i = r.v.Count;
            r.v.Add(a); r.v.Add(b); r.v.Add(c2); r.v.Add(d);
            for (var k = 0; k < 4; k++) r.n.Add(nn);
            r.uv.Add(new Vector2(Vector3.Dot(a, uDir), a.y)); r.uv.Add(new Vector2(Vector3.Dot(b, uDir), b.y));
            r.uv.Add(new Vector2(Vector3.Dot(c2, uDir), c2.y)); r.uv.Add(new Vector2(Vector3.Dot(d, uDir), d.y));
            // Unity: a triangle faces n when Cross(p1 - p0, p2 - p0) points along n (MeshBuilder.Face does the same).
            var front = Vector3.Dot(Vector3.Cross(b - a, c2 - a), nn) > 0f;
            if (front) { r.t.Add(i); r.t.Add(i + 1); r.t.Add(i + 2); r.t.Add(i); r.t.Add(i + 2); r.t.Add(i + 3); }
            else { r.t.Add(i); r.t.Add(i + 2); r.t.Add(i + 1); r.t.Add(i); r.t.Add(i + 3); r.t.Add(i + 2); }
        }

        static void AddQuadOriented(RawCmd r, Vector3 a, Vector3 b, Vector3 c2, Vector3 d, Vector3 nrm, Vector2 ua, Vector2 ub, Vector2 uc, Vector2 ud)
        {
            if (!Finite(a) || !Finite(b) || !Finite(c2) || !Finite(d)) { Count("dropped non-finite"); return; }
            var i = r.v.Count;
            r.v.Add(a); r.v.Add(b); r.v.Add(c2); r.v.Add(d);
            for (var k = 0; k < 4; k++) r.n.Add(nrm);
            r.uv.Add(ua); r.uv.Add(ub); r.uv.Add(uc); r.uv.Add(ud);
            var front = Vector3.Dot(Vector3.Cross(b - a, c2 - a), nrm) > 0f;
            if (front) { r.t.Add(i); r.t.Add(i + 1); r.t.Add(i + 2); r.t.Add(i); r.t.Add(i + 2); r.t.Add(i + 3); }
            else { r.t.Add(i); r.t.Add(i + 2); r.t.Add(i + 1); r.t.Add(i); r.t.Add(i + 3); r.t.Add(i + 2); }
        }

        /// <summary>Knife-cut paper round a new frame: nearly straight, 2-8 mm over the compound, a few drag tears with a white lip.</summary>
        static void CutLine(Context c, int block, Vector3 p0, Vector3 run, Vector3 into, Vector3 nrm, float len, uint seed, Material paper)
        {
            if (len < .02f) return;
            var rng = new Rng(seed);
            // Iteration 3: the paper tore as the old board was cut out for the new frame, so the line
            // is ragged: 3-45 mm over the compound, with 2-4 tongues 15-40 mm long and the white
            // base layer showing in a 2.5-8 mm lip, like the torn drops.
            var nicks = 2 + rng.Int(0, 3);
            var nc = new float[nicks]; var nw = new float[nicks]; var na = new float[nicks];
            for (var i = 0; i < nicks; i++) { nc[i] = rng.Range(0f, len); nw[i] = rng.Range(.02f, .08f); na[i] = rng.Range(.015f, .040f); }
            var steps = Mathf.Max(2, Mathf.CeilToInt(len / S(.0045f)));
            var print = c.Out.Raw(block, paper);
            var lip = c.Out.Raw(block, c.mats.backing);
            Vector3 pa = default, pb = default, l0 = default, l1 = default;
            for (var i = 0; i <= steps; i++)
            {
                var s = len * i / steps;
                var d = .010f + .007f * Noise(seed, s / .12f) + .004f * Noise(seed + 3, s / .035f) + .0015f * Noise(seed + 9, s / .01f);
                var nick = 0f;
                for (var k = 0; k < nicks; k++) { var x = (s - nc[k]) / nw[k]; nick += na[k] * (x > 0f ? Mathf.Exp(-x * x * 2.2f) : Mathf.Exp(-x * x * .4f)); }
                d = Mathf.Clamp(d + nick, .003f, .045f);
                var lw = LipWidth(seed + 37, s);
                var bp = p0 + run * s;
                var A = bp - into * .003f + nrm * PrintOff;
                var B = bp + into * d + nrm * PrintOff;
                var L0 = bp + into * (d - .001f) + nrm * LipOff;
                var L1 = bp + into * (d + lw) + nrm * LipOff;
                if (i > 0) { Strip(print, pa, pb, B, A, nrm, run); if (!R) Strip(lip, l0, l1, L1, L0, nrm, run); }
                pa = A; pb = B; l0 = L0; l1 = L1;
            }
            Count("cut lines");
        }

        /// <summary>A coat run past a straight line: depth mean +/- amp (two octaves, wavelength in metres), 0.4 mm proud.</summary>
        static void RaggedOver(RawCmd r, Vector3 p0, Vector3 run, Vector3 into, Vector3 nrm, float len, uint seed, float mean, float amp, float wave)
        {
            if (len < .02f) return;
            var steps = Mathf.Max(2, Mathf.CeilToInt(len / .008f));
            Vector3 pa = default, pb = default;
            for (var i = 0; i <= steps; i++)
            {
                var s = len * i / steps;
                var d = Mathf.Clamp(mean + amp * Noise(seed, s / wave) + amp * .35f * Noise(seed + 3, s / (wave * .2f)), .004f, mean + amp * 1.4f);
                var A = p0 + run * s - into * .004f + nrm * CoatOff;
                var B = p0 + run * s + into * d + nrm * CoatOff;
                if (i > 0) Strip(r, pa, pb, B, A, nrm, run);
                pa = A; pb = B;
            }
        }

        /// <summary>A knife smear of compound over the paper next to a cut: lens-shaped, up to w wide, its edge ragged, 1.2 mm over the print.</summary>
        static void Smear(RawCmd r, Vector3 p0, Vector3 run, Vector3 away, Vector3 nrm, float len, float w, uint seed)
        {
            var steps = Mathf.Max(2, Mathf.CeilToInt(len / .006f));
            Vector3 pa = default, pb = default;
            for (var i = 0; i <= steps; i++)
            {
                var s = len * i / steps;
                var env = Mathf.Clamp01(Mathf.Sin(Mathf.PI * Mathf.Clamp01(s / len)));   // iteration 6: sin(pi) < 0 gave Pow(NaN)
                var d = Mathf.Max(.0005f, w * Mathf.Pow(env, .6f) * (1f + .35f * Noise(seed, s / .05f)));
                var A = p0 + run * s - away * .006f + nrm * (PrintOff + .0012f);
                var B = p0 + run * s + away * d + nrm * (PrintOff + .0012f);
                if (i > 0) Strip(r, pa, pb, B, A, nrm, run);
                pa = A; pb = B;
            }
        }

        /// <summary>Compound feathered past a straight halo edge onto the neighbouring stage: 4-40 mm, softly ragged.</summary>
        static void Feather(RawCmd r, Vector3 p0, Vector3 run, Vector3 into, Vector3 nrm, float len, uint seed)
        {
            if (len < .02f) return;
            var steps = Mathf.Max(2, Mathf.CeilToInt(len / .008f));
            Vector3 pa = default, pb = default;
            for (var i = 0; i <= steps; i++)
            {
                var s = len * i / steps;
                var d = Mathf.Clamp(.018f + .014f * Noise(seed, s / .22f) + .006f * Noise(seed + 3, s / .05f), .004f, .040f);
                var A = p0 + run * s - into * .004f + nrm * CoatOff;
                var B = p0 + run * s + into * d + nrm * CoatOff;
                if (i > 0) Strip(r, pa, pb, B, A, nrm, run);
                pa = A; pb = B;
            }
        }

        // ------------------------------------------------------------------ border arches

        /// <summary>
        /// A border arch: a bare drywall reveal (3 mm Wall_Primer liners over the jambs and
        /// soffit) with exposed galvanised corner beads on the Level 0 arrises.
        /// </summary>
        public static void ArchReveal(Context c, in Edge e)
        {
            if (e.kind != EdgeKind.Arch || c.theme(e.a) == c.theme(e.b)) return;
            if (!c.Renovated(e.a, e.b)) return;   // undressed arches are cased by the frame kit
            var o = c.Out;
            var block = c.theme(e.a) == ZoneTheme.Level0 ? e.blockA : e.blockB;
            var lo = e.lo; var hi = e.hi; var top = e.top;
            var depth = .003f;
            // 3 mm liners inside the opening (the opening narrows 6 mm; collision is the map's).
            o.Box(block, c.mats.primer, e.start + e.along * (lo + depth * .5f) + Vector3.up * (top * .5f), Abs(e.along * depth + e.across * Thick + Vector3.up * top));
            o.Box(block, c.mats.primer, e.start + e.along * (hi - depth * .5f) + Vector3.up * (top * .5f), Abs(e.along * depth + e.across * Thick + Vector3.up * top));
            o.Box(block, c.mats.primer, e.start + e.along * ((lo + hi) * .5f) + Vector3.up * (top - depth * .5f), Abs(e.along * (hi - lo) + e.across * Thick + Vector3.up * depth));
            lo += depth; hi -= depth; top -= depth;
            var side = c.theme(e.a) == ZoneTheme.Level0 ? -1f : 1f;
            var nf = e.across * side;
            var faceY = e.start + e.across * (side * Half);
            var metal = o.Raw(-1, c.mats.metal);
            // Vertical beads: arris at (lo, face) and (hi, face); flange on the face away from the opening, nose, flange into the reveal.
            Bead(metal, faceY + e.along * lo, Vector3.up, -e.along, nf, top);
            Bead(metal, faceY + e.along * hi, Vector3.up, e.along, nf, top);
            // Head bead along the soffit arris.
            Bead(metal, faceY + e.along * lo + Vector3.up * top, e.along, Vector3.up, nf, hi - lo);
            Count("arch reveals");
        }

        /// <summary>
        /// Galvanised corner bead: 30 mm flanges 0.5-0.8 mm proud on both surfaces and a round
        /// nose at the arris, extruded along <paramref name="run"/> for <paramref name="len"/>.
        /// fDir points along the wall face away from the opening; nf is the face normal.
        /// </summary>
        static void Bead(RawCmd r, Vector3 arris, Vector3 run, Vector3 fDir, Vector3 nf, float len)
        {
            // Profile in (X along fDir, Y along nf): the wall is X >= 0, Y <= 0.
            // 1-1/4 in (32 mm) flanges as hung; the nose 3 mm round the arris.
            // Iteration 3: flanges 1.6 mm proud (sheet + first coat), so they never share a depth with the
            // halo compound under them at oblique views; nose radius 3 mm, tangent to both flanges.
            // Iteration 6: 3.5 mm (bead nose + first coat). The float32 view transform at ~5.8 km from the
            // origin loses 1-2 mm, so the 1.6 mm flange sawtoothed against the face and the reveal liner.
            const float fp = .0035f, R = .0035f;
            var cx = -fp + R; var cy = fp - R;
            var prof = new List<Vector2> { new Vector2(.030f, 0f), new Vector2(.030f, fp), new Vector2(.008f, fp) };
            for (var i = 0; i <= 6; i++)
            {
                var a = Mathf.PI * .5f + Mathf.PI * .5f * i / 6f;   // 90..180 deg round the arris
                prof.Add(new Vector2(cx + R * Mathf.Cos(a), cy + R * Mathf.Sin(a)));
            }
            prof.Add(new Vector2(-fp, -.008f)); prof.Add(new Vector2(-fp, -.030f)); prof.Add(new Vector2(0f, -.030f));
            var rDir = -nf;
            Vector3 P(Vector2 q, float s) => arris + fDir * q.x + nf * q.y + run * s;
            float acc = 0f;
            for (var i = 0; i + 1 < prof.Count; i++)
            {
                var a = prof[i]; var b = prof[i + 1];
                var tan = (b - a).normalized;
                var n2 = new Vector2(tan.y, -tan.x);   // outward (away from the wall corner)
                var nrm = (fDir * n2.x + nf * n2.y).normalized;
                if (Vector3.Dot(nrm, fDir * a.x + nf * a.y - (fDir * .002f - nf * .002f)) < 0f) nrm = -nrm;
                var seg = (b - a).magnitude;
                AddQuadOriented(r, P(a, 0f), P(b, 0f), P(b, len), P(a, len), nrm, new Vector2(acc, 0f), new Vector2(acc + seg, 0f), new Vector2(acc + seg, len), new Vector2(acc, len));
                acc += seg;
            }
            _ = rDir;
        }

        // ------------------------------------------------------------------ floor and ceiling

        struct Crossing { public int side; public EdgeKind kind; public float lo, hi; public GridCoord other; }   // side 0 S, 1 N, 2 W, 3 E

        static List<Crossing> Crossings(Context c, GridCoord cell)
        {
            var list = new List<Crossing>();
            if (c.theme(cell) != ZoneTheme.Level0 || (c.excluded != null && c.excluded(cell))) return list;
            for (var s = 0; s < 4; s++)
            {
                var nb = s == 0 ? new GridCoord(cell.x, cell.y - 1) : s == 1 ? new GridCoord(cell.x, cell.y + 1) : s == 2 ? new GridCoord(cell.x - 1, cell.y) : new GridCoord(cell.x + 1, cell.y);
                if (c.theme(nb) != ZoneTheme.Office || (c.excluded != null && c.excluded(nb))) continue;
                var k = c.edge(cell, nb);
                if (k != EdgeKind.Open && k != EdgeKind.Arch && k != EdgeKind.Door) continue;
                if (!c.Renovated(cell, nb)) continue;
                float lo = 0f, hi = Cell;
                if (k == EdgeKind.Arch)
                {
                    var a = s == 0 ? nb : s == 1 ? cell : s == 2 ? nb : cell;
                    c.arch(a, s <= 1, out var w, out var ctr);
                    lo = ctr - w * .5f; hi = ctr + w * .5f;
                }
                else if (k == EdgeKind.Door) { lo = (Cell - ModuleUnits.DoorWidth) * .5f; hi = lo + ModuleUnits.DoorWidth; }
                list.Add(new Crossing { side = s, kind = k, lo = lo, hi = hi, other = nb });
            }
            return list;
        }

        struct Rect2 { public float x0, z0, x1, z1; public int cls; public Rect2(float a, float b, float c2, float d, int k) { x0 = a; z0 = b; x1 = c2; z1 = d; cls = k; } }

        /// <summary>Paint rectangles (later wins) over a base rect; returns merged rectangles per class.</summary>
        static List<Rect2> Paint(Rect2 bounds, List<Rect2> layers)
        {
            var xs = new List<float> { bounds.x0, bounds.x1 };
            var zs = new List<float> { bounds.z0, bounds.z1 };
            foreach (var r in layers)
            {
                if (r.x0 > bounds.x0 && r.x0 < bounds.x1) xs.Add(r.x0);
                if (r.x1 > bounds.x0 && r.x1 < bounds.x1) xs.Add(r.x1);
                if (r.z0 > bounds.z0 && r.z0 < bounds.z1) zs.Add(r.z0);
                if (r.z1 > bounds.z0 && r.z1 < bounds.z1) zs.Add(r.z1);
            }
            xs.Sort(); zs.Sort();
            var nx = xs.Count - 1; var nz = zs.Count - 1;
            var cls = new int[nx, nz];
            for (var i = 0; i < nx; i++)
                for (var j = 0; j < nz; j++)
                {
                    var cx = (xs[i] + xs[i + 1]) * .5f; var cz = (zs[j] + zs[j + 1]) * .5f;
                    var k = bounds.cls;
                    foreach (var r in layers) if (cx > r.x0 && cx < r.x1 && cz > r.z0 && cz < r.z1) k = r.cls;
                    cls[i, j] = k;
                }
            // Merge along x per row, then identical runs along z.
            var rows = new List<Rect2>();
            for (var j = 0; j < nz; j++)
            {
                var i = 0;
                while (i < nx)
                {
                    var k = cls[i, j]; var i2 = i;
                    while (i2 + 1 < nx && cls[i2 + 1, j] == k) i2++;
                    if (xs[i2 + 1] - xs[i] > 1e-5f && zs[j + 1] - zs[j] > 1e-5f) rows.Add(new Rect2(xs[i], zs[j], xs[i2 + 1], zs[j + 1], k));
                    i = i2 + 1;
                }
            }
            var outList = new List<Rect2>();
            foreach (var r in rows)
            {
                var hit = outList.FindIndex(q => q.cls == r.cls && Mathf.Abs(q.x0 - r.x0) < 1e-5f && Mathf.Abs(q.x1 - r.x1) < 1e-5f && Mathf.Abs(q.z1 - r.z0) < 1e-5f);
                if (hit >= 0) { var q = outList[hit]; q.z1 = r.z1; outList[hit] = q; } else outList.Add(r);
            }
            return outList;
        }

        /// <summary>
        /// A Level 0 cell at a crossing: the carpet is cut back 0.6 m to the slab, and its
        /// ceiling has a tile out (plenum, duct, cable), a tile askew and two new 2x2 tiles.
        /// Returns false when the cell is not a crossing cell (the map builds its own slabs).
        /// Collision stays the map's full slabs.
        /// </summary>
        public static bool CrossingCell(Context c, GridCoord cell, Vector3 local, float height, int block, Material carpet, Material ceiling)
        {
            var crossings = Crossings(c, cell);
            if (crossings.Count == 0) return false;
            var o = c.Out;
            var rng = new Rng(Hash(c.seed, cell.x, cell.y, 1117 + RunSalt));
            // ---- floor
            var layers = new List<Rect2>();
            bool Walled(GridCoord p, GridCoord q) => c.edge(p, q) != EdgeKind.Open;
            foreach (var x in crossings)
            {
                float a0 = x.lo, a1 = x.hi;
                if (x.kind == EdgeKind.Open)
                {
                    // Across the corridor, stopping at the side walls.
                    GridCoord s0, s1, n0, n1;
                    if (x.side <= 1) { s0 = new GridCoord(cell.x - 1, cell.y); s1 = new GridCoord(cell.x + 1, cell.y); n0 = new GridCoord(x.other.x - 1, x.other.y); n1 = new GridCoord(x.other.x + 1, x.other.y); }
                    else { s0 = new GridCoord(cell.x, cell.y - 1); s1 = new GridCoord(cell.x, cell.y + 1); n0 = new GridCoord(x.other.x, x.other.y - 1); n1 = new GridCoord(x.other.x, x.other.y + 1); }
                    if (Walled(cell, s0) || Walled(x.other, n0)) a0 = Half;
                    if (Walled(cell, s1) || Walled(x.other, n1)) a1 = Cell - Half;
                }
                Rect2 r;
                switch (x.side)
                {
                    case 0: r = new Rect2(a0, 0f, a1, StripDepth, 1); break;
                    case 1: r = new Rect2(a0, Cell - StripDepth, a1, Cell, 1); break;
                    case 2: r = new Rect2(0f, a0, StripDepth, a1, 1); break;
                    default: r = new Rect2(Cell - StripDepth, a0, Cell, a1, 1); break;
                }
                layers.Add(r);
            }
            var floorRects = Paint(new Rect2(0f, 0f, Cell, Cell, 0), layers);
            foreach (var r in floorRects)
            {
                var mat = r.cls == 1 ? c.mats.slab : carpet;
                var topY = r.cls == 1 ? -SlabDrop : 0f;
                o.Box(block, mat, local + new Vector3((r.x0 + r.x1) * .5f, (topY - ModuleUnits.FloorSlab) * .5f, (r.z0 + r.z1) * .5f), new Vector3(r.x1 - r.x0, ModuleUnits.FloorSlab + topY, r.z1 - r.z0), 1.5f);
                if (r.cls == 1) Count("slab m2", (r.x1 - r.x0) * (r.z1 - r.z0));
                if (DebugLog != null && r.cls == 1) { var w = c.worldOrigin + local; DebugLog.Add("slab " + F(w.x + r.x0) + " " + F(w.z + r.z0) + " " + F(w.x + r.x1) + " " + F(w.z + r.z1)); }
            }
            // Frayed carpet edge on every carpet | slab boundary in the open floor.
            var fray = o.Raw(block, carpet);
            foreach (var s in floorRects)
            {
                if (s.cls != 1 || R) continue;
                foreach (var r in floorRects)
                {
                    if (r.cls != 0) continue;
                    // Shared vertical (z-running) boundary.
                    if (Mathf.Abs(r.x1 - s.x0) < 1e-4f || Mathf.Abs(r.x0 - s.x1) < 1e-4f)
                    {
                        var z0 = Mathf.Max(r.z0, s.z0); var z1 = Mathf.Min(r.z1, s.z1);
                        if (z1 - z0 > .02f) Fray(fray, local + new Vector3(Mathf.Abs(r.x1 - s.x0) < 1e-4f ? s.x0 : s.x1, 0f, z0), Vector3.forward, Mathf.Abs(r.x1 - s.x0) < 1e-4f ? Vector3.right : Vector3.left, z1 - z0, rng);
                    }
                    if (Mathf.Abs(r.z1 - s.z0) < 1e-4f || Mathf.Abs(r.z0 - s.z1) < 1e-4f)
                    {
                        var x0 = Mathf.Max(r.x0, s.x0); var x1 = Mathf.Min(r.x1, s.x1);
                        if (x1 - x0 > .02f) Fray(fray, local + new Vector3(x0, 0f, Mathf.Abs(r.z1 - s.z0) < 1e-4f ? s.z0 : s.z1), Vector3.right, Mathf.Abs(r.z1 - s.z0) < 1e-4f ? Vector3.forward : Vector3.back, x1 - x0, rng);
                    }
                }
            }
            // Chalk line for the new tiles; 2-4 loose Office tiles: 0-2 lying on the strip (none in a
            // door's swing), 1-3 stacked against a wall beside it. The slab stays visible next to the line.
            var tiles = o.Raw(-1, c.mats.carpetLoose);
            var chalk = o.Raw(-1, c.mats.chalk);
            var placed = new List<Rect2>();
            bool Free(Rect2 q)
            {
                if (q.x0 < Half + .01f || q.z0 < Half + .01f || q.x1 > Cell - Half - .01f || q.z1 > Cell - Half - .01f) return false;
                foreach (var l in layers) if (q.x0 < l.x1 && l.x0 < q.x1 && q.z0 < l.z1 && l.z0 < q.z1) return false;
                foreach (var l in placed) if (q.x0 < l.x1 && l.x0 < q.x1 && q.z0 < l.z1 && l.z0 < q.z1) return false;
                return true;
            }
            foreach (var x in crossings)
            {
                var r = layers[crossings.IndexOf(x)];
                var alongX = x.side <= 1;
                var lineIn = x.side == 0 ? Vector3.forward : x.side == 1 ? Vector3.back : x.side == 2 ? Vector3.right : Vector3.left; // from the line into the cell
                var lineLocal = x.side == 0 ? Vector3.zero : x.side == 1 ? new Vector3(0f, 0f, Cell) : x.side == 2 ? Vector3.zero : new Vector3(Cell, 0f, 0f);
                var linePt = local + lineLocal;
                var runDir = alongX ? Vector3.right : Vector3.forward;
                float s0 = alongX ? r.x0 : r.z0, s1 = alongX ? r.x1 : r.z1;
                var dc = rng.Range(.14f, .28f);
                ChalkLine(chalk, linePt + runDir * s0 + lineIn * dc + Vector3.up * -SlabDrop, runDir, s1 - s0, rng);
                var span = s1 - s0;
                // Iteration 3: the fitters stage tiles in stacks; at most one lies loose on the strip
                // (none at doors), so the floor reads as work in hand, not as scattered mats.
                var onStrip = x.kind == EdgeKind.Door ? 0 : rng.Next() < .45f ? 1 : 0;
                var stack = 2 + rng.Int(0, 3);
                if (onStrip + stack > 4) stack = 4 - onStrip;
                for (var i = 0; i < onStrip; i++)
                {
                    var along = span < .9f ? (s0 + s1) * .5f : onStrip == 1 ? Mathf.Lerp(s0 + .4f, s1 - .4f, rng.Range(.2f, .8f)) : Mathf.Lerp(s0 + .4f, s1 - .4f, (i + rng.Range(.2f, .8f)) / 2f);
                    // Half on the cut carpet, half over the slab, its near edge dipping onto it.
                    var centre = linePt + runDir * along + lineIn * rng.Range(.56f, .64f);
                    var yaw = rng.Range(2f, 12f) * (rng.Next() < .5f ? -1f : 1f);
                    var tilt = Quaternion.AngleAxis(-1.1f, Vector3.Cross(Vector3.up, lineIn));
                    if (c.NearDoor(centre, .43f)) { Count("tiles kept out of a door sweep"); continue; }
                    CarpetTile(tiles, centre + Vector3.up * -.0012f, tilt * Quaternion.Euler(0f, yaw + (alongX ? 0f : 90f), 0f), c.worldOrigin);
                    Count("loose tiles");
                }
                if (stack <= 0 || (c.furnished != null && c.furnished(cell))) continue;
                // Candidate stack spots (cell-local along / across the line).
                var spots = new List<Vector2>();   // (along, across)
                if (x.kind == EdgeKind.Open)
                {
                    // Against a side wall, just behind the strip.
                    if (s0 > .01f) spots.Add(new Vector2(s0 + .35f, StripDepth + .36f));
                    if (s1 < Cell - .01f) spots.Add(new Vector2(s1 - .35f, StripDepth + .36f));
                }
                else
                {
                    // Against the border wall beside the opening (doors: outside the leaf's swing).
                    var gap = x.kind == EdgeKind.Door ? .60f : .36f;
                    spots.Add(new Vector2(s0 - gap, Half + .345f));
                    spots.Add(new Vector2(s1 + gap, Half + .345f));
                }
                if (rng.Next() < .5f) spots.Reverse();
                foreach (var sp in spots)
                {
                    var al = sp.x; var ac = sp.y;
                    var cl = lineLocal + runDir * al + lineIn * ac;
                    var q = new Rect2(cl.x - .335f, cl.z - .335f, cl.x + .335f, cl.z + .335f, 0);
                    if (!Free(q)) continue;
                    var qw = Rect.MinMaxRect(local.x + q.x0, local.z + q.z0, local.x + q.x1, local.z + q.z1);
                    if (c.propRects.Exists(pr => pr.Overlaps(qw))) continue;
                    if (c.RectNearDoor(qw) || c.InDoorClear(qw)) { Count("stacks kept out of a door"); continue; }
                    c.propRects.Add(qw);
                    placed.Add(q);
                    if (DebugLog != null) DebugLog.Add("stack " + F(c.worldOrigin.x + qw.xMin) + " " + F(c.worldOrigin.z + qw.yMin) + " " + F(c.worldOrigin.x + qw.xMax) + " " + F(c.worldOrigin.z + qw.yMax) + " " + stack);
                    for (var k = 0; k < stack; k++)
                    {
                        var yaw = rng.Range(-5f, 5f);
                        CarpetTile(tiles, local + cl + Vector3.up * (.0072f * k + .0004f), Quaternion.Euler(0f, yaw + (alongX ? 0f : 90f), 0f), c.worldOrigin);
                        Count("loose tiles");
                    }
                    break;
                }
            }

            // ---- ceiling
            var primary = crossings[0];
            foreach (var x in crossings) if ((int)x.kind < (int)primary.kind || (x.kind == primary.kind && x.side == 1)) primary = x;
            var ceil = Ceiling(c, cell, local, height, block, ceiling, primary, rng);
            return true;
        }

        static void Fray(RawCmd r, Vector3 p0, Vector3 run, Vector3 outDir, float len, Rng rng)
        {
            if (PhoneT) { FrayPhone(r, p0, run, outDir, len, rng); return; }
            // A 5 mm fringe of cut loops over the slab, drooping to it.
            var steps = Mathf.Max(2, Mathf.CeilToInt(len / S(.004f)));
            Vector3 pa = default, pb = default;
            for (var i = 0; i <= steps; i++)
            {
                var s = len * i / steps;
                var d = .0015f + .0035f * Mathf.Abs(Noise((uint)(p0.x * 1000 + p0.z * 37), s / .006f)) + (rng.Next() < .08f ? .003f : 0f);
                var A = p0 + run * s - outDir * .002f + Vector3.up * -.0004f;
                var B = p0 + run * s + outDir * d + Vector3.up * -(SlabDrop * .55f * Mathf.Clamp01(d / .005f));
                if (i > 0) Strip(r, pa, pb, B, A, Vector3.up, run);
                pa = A; pb = B;
            }
            Count("fray m", len);
        }

        /// <summary>
        /// The phone tier's fray: the same fringe at PhoneStepMm. The cell's shared stream advances exactly as the desktop's
        /// (one draw per 4 mm step), so the loose tiles, the chalk line and the ceiling drawn after it land where the desktop
        /// puts them; the coarser loop reads the long loops from those draws.
        /// </summary>
        static void FrayPhone(RawCmd r, Vector3 p0, Vector3 run, Vector3 outDir, float len, Rng rng)
        {
            var full = Mathf.Max(2, Mathf.CeilToInt(len / .004f));
            var knots = new bool[full + 1];
            for (var k = 0; k <= full; k++) knots[k] = rng.Next() < .08f;
            var steps = Mathf.Max(2, Mathf.CeilToInt(len / S(.004f)));
            Vector3 pa = default, pb = default;
            for (var i = 0; i <= steps; i++)
            {
                var s = len * i / steps;
                var knot = knots[Mathf.Clamp(Mathf.RoundToInt(i * full / (float)steps), 0, full)];
                var d = .0015f + .0035f * Mathf.Abs(Noise((uint)(p0.x * 1000 + p0.z * 37), s / .006f)) + (knot ? .003f : 0f);
                var A = p0 + run * s - outDir * .002f + Vector3.up * -.0004f;
                var B = p0 + run * s + outDir * d + Vector3.up * -(SlabDrop * .55f * Mathf.Clamp01(d / .005f));
                if (i > 0) Strip(r, pa, pb, B, A, Vector3.up, run);
                pa = A; pb = B;
            }
            Count("fray m", len);
        }

        static void ChalkLine(RawCmd r, Vector3 p0, Vector3 run, float len, Rng rng)
        {
            var side = Vector3.Cross(Vector3.up, run).normalized;
            var s = .02f;
            while (s < len - .02f)
            {
                var seg = Mathf.Min(rng.Range(.15f, .6f), len - .02f - s);
                var w = rng.Range(.003f, .006f);
                var off = rng.Range(-.0008f, .0008f);
                var a = p0 + run * s + side * (off - w * .5f) + Vector3.up * .0003f;
                var b = p0 + run * (s + seg) + side * (off - w * .5f) + Vector3.up * .0003f;
                var cc = p0 + run * (s + seg) + side * (off + w * .5f) + Vector3.up * .0003f;
                var d = p0 + run * s + side * (off + w * .5f) + Vector3.up * .0003f;
                AddQuadOriented(r, a, b, cc, d, Vector3.up, Vector2.zero, Vector2.right, Vector2.one, Vector2.up);
                s += seg + rng.Range(.005f, .05f);
            }
        }

        /// <summary>A loose 0.6 x 0.6 x 0.007 Office carpet tile, mesh-UV'd onto one tile of the 2x2 texture.</summary>
        static void CarpetTile(RawCmd r, Vector3 bottomCentre, Quaternion rot, Vector3 worldOrigin)
        {
            const float s = .6f, h = .007f;
            var hx = s * .5f;
            Vector3 P(float x, float y, float z) => bottomCentre + rot * new Vector3(x, y, z);
            var up = rot * Vector3.up;
            // Top: the tile's own pile (UV 0.6 square in metres of the 1.2 m texture).
            AddQuadOriented(r, P(-hx, h, -hx), P(hx, h, -hx), P(hx, h, hx), P(-hx, h, hx), up, new Vector2(0f, 0f), new Vector2(.6f, 0f), new Vector2(.6f, .6f), new Vector2(0f, .6f));
            foreach (var dd in new[] { new Vector2(1f, 0f), new Vector2(-1f, 0f), new Vector2(0f, 1f), new Vector2(0f, -1f) })
            {
                var nrm = rot * new Vector3(dd.x, 0f, dd.y);
                var t = rot * new Vector3(-dd.y, 0f, dd.x);
                var c0 = bottomCentre + nrm * hx;
                AddQuadOriented(r, c0 - t * hx, c0 + t * hx, c0 + t * hx + up * h, c0 - t * hx + up * h, nrm, new Vector2(0f, 0f), new Vector2(.6f, 0f), new Vector2(.6f, .007f), new Vector2(0f, .007f));
            }
        }

        static bool Ceiling(Context c, GridCoord cell, Vector3 local, float h, int block, Material ceilingMat, Crossing primary, Rng rng)
        {
            var o = c.Out;
            // Tile slots of Level 0's 2'x2' print (0.6 x 0.6 m, world-anchored; Red 2026-10-31, route B). The print starts at
            // world (0, 0) and the map root sits on a 192 m multiple, so with 3 m = 5 tiles every cell starts on a tile line in
            // X and Z (the 2'x4' print's 1.2 m Z phase, which flipped from cell to cell, is gone). Slots run X-major as before.
            const float Tile = .6f;
            const int TilesPerCell = 5;
            var slots = new List<Rect2>();
            for (var i = 0; i < TilesPerCell; i++)
                for (var j = 0; j < TilesPerCell; j++)
                    slots.Add(new Rect2(i * Tile, j * Tile, i * Tile + Tile, j * Tile + Tile, 0));
            // The cell's troffer (FrontRoomsMapWorld.BuildFixture): two whole tiles, the cross tee under it left out. Q2 (A111,
            // FrontRoomsLampKit.SquareLamps): under the Tall height the cell hangs two L11 on tiles (2, 1) and (2, 3) of the centre
            // column (FrontRoomsLampKit.SquarePairOffset either side of the centre), so tiles (2, 1) to (2, 3) stay out: both
            // L11, and the L03 or wrap a cell the kits leave on today's lamp hangs there; the tall halls keep L03's two tiles.
            var square = FrontRoomsLampKit.SquareLamps && h < ModuleUnits.TallCeiling - .01f;
            var troffer = square ? new Rect2(1.2f, Cell * .5f - ModuleUnits.SquareLensOffsetZ - Tile * .5f, 1.8f, Cell * .5f + ModuleUnits.SquareLensOffsetZ + Tile * .5f, 0)
                : new Rect2(1.2f, 1.2f, 1.8f, 2.4f, 0);
            bool Overlaps(Rect2 a, Rect2 b) => a.x0 < b.x1 - 1e-4f && b.x0 < a.x1 - 1e-4f && a.z0 < b.z1 - 1e-4f && b.z0 < a.z1 - 1e-4f;
            // The strip of slots touching the line, and the next row in.
            Rect2 band = primary.side == 0 ? new Rect2(0f, 0f, Cell, .6f, 0) : primary.side == 1 ? new Rect2(0f, Cell - .6f, Cell, Cell, 0)
                : primary.side == 2 ? new Rect2(0f, 0f, .6f, Cell, 0) : new Rect2(Cell - .6f, 0f, Cell, Cell, 0);
            Rect2 band2 = primary.side == 0 ? new Rect2(0f, .6f, Cell, 1.8f, 0) : primary.side == 1 ? new Rect2(0f, Cell - 1.8f, Cell, Cell - .6f, 0)
                : primary.side == 2 ? new Rect2(.6f, 0f, 1.8f, Cell, 0) : new Rect2(Cell - 1.8f, 0f, Cell - .6f, Cell, 0);
            bool InteriorX(Rect2 s) => s.x0 > .3f && s.x1 < Cell - .3f;
            bool InteriorZ(Rect2 s) => s.z0 > .3f && s.z1 < Cell - .3f;
            // The hole: a tile of the strip off the cell's ends along the line (the middle three of five on every side; the
            // 2'x4' print let a long slot reach the corner on an X side, a whole 2'x2' tile there would be the corner tile).
            var lineSlots = slots.FindAll(s => Overlaps(s, band) && !Overlaps(s, troffer) && (primary.side <= 1 ? InteriorX(s) : InteriorZ(s)));
            if (lineSlots.Count == 0) return false;
            // The room markers (N9; FrontRoomsRoomMarkers) keep off the hole's strip and the askew tile's two rows: from the crossing
            // line, before the rng picks them, so every tier keeps the same rows out (chunk-local, read by this chunk's Install).
            FrontRoomsRoomMarkers.PendingCeilingKeepOuts.Add(Rect.MinMaxRect(local.x + band.x0, local.z + band.z0, local.x + band.x1, local.z + band.z1));
            FrontRoomsRoomMarkers.PendingCeilingKeepOuts.Add(Rect.MinMaxRect(local.x + band2.x0, local.z + band2.z0, local.x + band2.x1, local.z + band2.z1));
            var miss = lineSlots[rng.Int(0, lineSlots.Count)];
            // New tiles: two 2x2 tiles side by side along the line strip, not next to the hole (one when its neighbour is taken).
            var newSlots = new List<Rect2>();
            var cand = slots.FindAll(s => Overlaps(s, band) && !Overlaps(s, troffer) && !Overlaps(s, miss) && Mathf.Abs((s.x0 + s.x1) * .5f - (miss.x0 + miss.x1) * .5f) + Mathf.Abs((s.z0 + s.z1) * .5f - (miss.z0 + miss.z1) * .5f) > .95f);
            if (cand.Count > 0)
            {
                var first = cand[rng.Int(0, cand.Count)];
                newSlots.Add(first);
                bool Adjacent(float a, float b) => Mathf.Abs(a - b) > Tile - .01f && Mathf.Abs(a - b) < Tile + .01f;
                var pair = cand.Find(s => !s.Equals(first) && ((Mathf.Abs(s.z0 - first.z0) < 1e-3f && Adjacent(s.x0, first.x0)) || (Mathf.Abs(s.x0 - first.x0) < 1e-3f && Adjacent(s.z0, first.z0))));
                if (pair.x1 > pair.x0) newSlots.Add(pair);
            }
            // Askew: a tile in the next two rows in, away from the hole and the new tiles, off the cell's edges (the askew
            // tile is the whole slot, 0.576 m square, so on an edge it would reach into the wall).
            var askCand = slots.FindAll(s => Overlaps(s, band2) && !Overlaps(s, troffer) && !Overlaps(s, miss) && !newSlots.Exists(n2 => Overlaps(n2, s)) && InteriorX(s) && InteriorZ(s) && !Overlaps(Grow(s, .3f), miss));
            Rect2? ask = askCand.Count > 0 ? askCand[rng.Int(0, askCand.Count)] : (Rect2?)null;

            Rect2 Hole(Rect2 s) => new Rect2(s.x0 + Inset(s.x0), s.z0 + Inset(s.z0), s.x1 - Inset(s.x1), s.z1 - Inset(s.z1), 3);
            float Inset(float v) => v <= 1e-4f || v >= Cell - 1e-4f ? Half + .022f : .012f;
            var layers = new List<Rect2>();
            var holes = new List<Rect2> { Hole(miss) };
            if (ask.HasValue) holes.Add(Hole(ask.Value));
            var rings = new List<Rect2>();
            foreach (var hRect in holes) rings.Add(Clamp(Grow(hRect, .25f), Half + .002f, Cell - Half - .002f, 2));
            // Merge overlapping rings into their bounds.
            for (var i = 0; i < rings.Count; i++)
                for (var j = i + 1; j < rings.Count; j++)
                    if (Overlaps(rings[i], rings[j])) { rings[i] = new Rect2(Mathf.Min(rings[i].x0, rings[j].x0), Mathf.Min(rings[i].z0, rings[j].z0), Mathf.Max(rings[i].x1, rings[j].x1), Mathf.Max(rings[i].z1, rings[j].z1), 2); rings.RemoveAt(j); j = i; }
            foreach (var n2 in newSlots) layers.Add(new Rect2(n2.x0, n2.z0, n2.x1, n2.z1, 1));
            layers.AddRange(rings);
            layers.AddRange(holes);
            var rects = Paint(new Rect2(0f, 0f, Cell, Cell, 0), layers);
            foreach (var r in rects)
            {
                if (r.cls == 3) continue;
                var thick = r.cls == 2 ? .016f : ModuleUnits.CeilingSlab;
                var mat = r.cls == 1 ? c.mats.ceilingNew : ceilingMat;
                o.Box(block, mat, local + new Vector3((r.x0 + r.x1) * .5f, h + thick * .5f, (r.z0 + r.z1) * .5f), new Vector3(r.x1 - r.x0, thick, r.z1 - r.z0));
            }
            Count("tiles out"); if (ask.HasValue) Count("tiles askew"); Count("tiles new", newSlots.Count);
            // Plenum: a dark box 0.25 m deep over each ring, its walls 1 mm inside the slab edges.
            var plen = o.Raw(block, c.mats.plenum);
            foreach (var ring in rings)
            {
                var x0 = ring.x0 + .001f; var x1 = ring.x1 - .001f; var z0 = ring.z0 + .001f; var z1 = ring.z1 - .001f;
                var y0 = h + .016f; var y1 = y0 + .25f;
                Vector3 L(float x, float y, float z) => local + new Vector3(x, y, z);
                AddQuadOriented(plen, L(x0, y1, z0), L(x1, y1, z0), L(x1, y1, z1), L(x0, y1, z1), Vector3.down, Vector2.zero, Vector2.right, Vector2.one, Vector2.up);
                AddQuadOriented(plen, L(x0, y0, z0), L(x1, y0, z0), L(x1, y1, z0), L(x0, y1, z0), Vector3.forward, Vector2.zero, Vector2.right, Vector2.one, Vector2.up);
                AddQuadOriented(plen, L(x0, y0, z1), L(x1, y0, z1), L(x1, y1, z1), L(x0, y1, z1), Vector3.back, Vector2.zero, Vector2.right, Vector2.one, Vector2.up);
                AddQuadOriented(plen, L(x0, y0, z0), L(x0, y0, z1), L(x0, y1, z1), L(x0, y1, z0), Vector3.right, Vector2.zero, Vector2.right, Vector2.one, Vector2.up);
                AddQuadOriented(plen, L(x1, y0, z0), L(x1, y0, z1), L(x1, y1, z1), L(x1, y1, z0), Vector3.left, Vector2.zero, Vector2.right, Vector2.one, Vector2.up);
            }
            // T-bar webs round each hole (38 mm above the flange), on the grid sides.
            foreach (var hRect in holes)
            {
                void Web(Vector3 centre, Vector3 size) => o.Box(block, c.mats.tbar, centre, size, 1f);
                var ym = h + .019f;
                if (hRect.x0 > Half + .03f) Web(local + new Vector3(hRect.x0 - .012f, ym, (hRect.z0 + hRect.z1) * .5f), new Vector3(.004f, .038f, hRect.z1 - hRect.z0 + .024f));
                if (hRect.x1 < Cell - Half - .03f) Web(local + new Vector3(hRect.x1 + .012f, ym, (hRect.z0 + hRect.z1) * .5f), new Vector3(.004f, .038f, hRect.z1 - hRect.z0 + .024f));
                if (hRect.z0 > Half + .03f) Web(local + new Vector3((hRect.x0 + hRect.x1) * .5f, ym, hRect.z0 - .012f), new Vector3(hRect.x1 - hRect.x0 + .024f, .038f, .004f));
                if (hRect.z1 < Cell - Half - .03f) Web(local + new Vector3((hRect.x0 + hRect.x1) * .5f, ym, hRect.z1 + .012f), new Vector3(hRect.x1 - hRect.x0 + .024f, .038f, .004f));
            }
            // A hint of duct over the hole and a cable looping down through it.
            var hole0 = holes[0];
            var ring0 = rings[0];
            var ductAlongX = (hole0.x1 - hole0.x0) > (hole0.z1 - hole0.z0) == false;
            var dw = .30f; var dh = .18f;
            if (ductAlongX)
            {
                var zc = Mathf.Lerp(hole0.z0, hole0.z1, rng.Range(.15f, .35f));
                o.Box(-1, c.mats.metal, local + new Vector3((ring0.x0 + ring0.x1) * .5f, h + .016f + .03f + dh * .5f, zc), new Vector3(ring0.x1 - ring0.x0 - .01f, dh, dw), 1f);
            }
            else
            {
                var xc = Mathf.Lerp(hole0.x0, hole0.x1, rng.Range(.65f, .85f));
                o.Box(-1, c.mats.metal, local + new Vector3(xc, h + .016f + .03f + dh * .5f, (ring0.z0 + ring0.z1) * .5f), new Vector3(Mathf.Min(dw, .2f), dh, ring0.z1 - ring0.z0 - .01f), 1f);
            }
            var cable = o.Raw(-1, c.mats.cable);
            var pa = local + new Vector3(hole0.x0 + .05f, h + .14f, Mathf.Lerp(hole0.z0, hole0.z1, .3f));
            var pb = local + new Vector3(hole0.x1 - .05f, h + .16f, Mathf.Lerp(hole0.z0, hole0.z1, .7f));
            var sagDepth = rng.Range(.10f, .22f);
            Tube(cable, i2 => { var t = i2; var p = Vector3.Lerp(pa, pb, t); p.y -= (.15f + sagDepth) * 4f * t * (1f - t); return p; }, .0045f, R ? 10 : 28, R ? 4 : 8);
            // The askew tile: resting on one long flange, the other edge pushed up 30-70 mm.
            if (ask.HasValue)
            {
                var s = ask.Value;
                var lift = rng.Range(.03f, .07f);
                var loose = o.Raw(-1, c.mats.ceilingLoose);
                var hingeAtLow = rng.Next() < .5f;
                AskewTile(loose, local, s, h, lift, hingeAtLow, rng.Range(-.012f, .012f));
            }
            return true;
        }

        static Rect2 Grow(Rect2 r, float g) => new Rect2(r.x0 - g, r.z0 - g, r.x1 + g, r.z1 + g, r.cls);
        static Rect2 Clamp(Rect2 r, float lo, float hi, int cls) => new Rect2(Mathf.Max(lo, r.x0), Mathf.Max(lo, r.z0), Mathf.Min(hi, r.x1), Mathf.Min(hi, r.z1), cls);

        static void Tube(RawCmd r, Func<float, Vector3> path, float radius, int segs, int sides)
        {
            var rings = new Vector3[segs + 1][];
            var norms = new Vector3[segs + 1][];
            var prevSide = Vector3.up;
            for (var i = 0; i <= segs; i++)
            {
                var t = i / (float)segs;
                var p = path(t);
                var tan = (path(Mathf.Min(1f, t + .01f)) - path(Mathf.Max(0f, t - .01f))).normalized;
                var side = Vector3.Cross(tan, Mathf.Abs(Vector3.Dot(tan, Vector3.up)) > .9f ? Vector3.right : Vector3.up).normalized;
                var up = Vector3.Cross(side, tan);
                rings[i] = new Vector3[sides]; norms[i] = new Vector3[sides];
                for (var k = 0; k < sides; k++)
                {
                    var a = k * Mathf.PI * 2f / sides;
                    var n = side * Mathf.Cos(a) + up * Mathf.Sin(a);
                    rings[i][k] = p + n * radius; norms[i][k] = n;
                }
            }
            for (var i = 0; i < segs; i++)
                for (var k = 0; k < sides; k++)
                {
                    var k2 = (k + 1) % sides;
                    var nrm = (norms[i][k] + norms[i][k2] + norms[i + 1][k] + norms[i + 1][k2]).normalized;
                    AddQuadOriented(r, rings[i][k], rings[i][k2], rings[i + 1][k2], rings[i + 1][k], nrm, new Vector2(k, i), new Vector2(k + 1, i), new Vector2(k + 1, i + 1), new Vector2(k, i + 1));
                }
        }

        static void AskewTile(RawCmd r, Vector3 local, Rect2 s, float h, float lift, bool hingeAtLow, float slide)
        {
            // Tile 0.576 x 0.016 x 0.576 (2'x2' minus the flanges), hinge on a Z-running edge.
            var w = s.x1 - s.x0 - .024f; var l = s.z1 - s.z0 - .024f; const float th = .016f;
            var hingeX = hingeAtLow ? s.x0 + .012f : s.x1 - .012f;
            var sign = hingeAtLow ? 1f : -1f;
            var ang = Mathf.Asin(Mathf.Clamp(lift / w, 0f, .5f));
            var across = new Vector3(sign * Mathf.Cos(ang), Mathf.Sin(ang), 0f);
            var upv = new Vector3(-sign * Mathf.Sin(ang), Mathf.Cos(ang), 0f);
            var o0 = local + new Vector3(hingeX, h, s.z0 + .012f + slide);
            Vector3 P(float a, float y, float z) => o0 + across * a + upv * y + Vector3.forward * z;
            // Bottom face (seen from the room), mesh UVs inside one tile of the 2x2 texture (_TileSize 1.2: tile [0, 0.6] m).
            AddQuadOriented(r, P(0f, 0f, 0f), P(w, 0f, 0f), P(w, 0f, l), P(0f, 0f, l), -upv, new Vector2(.012f, .012f), new Vector2(.012f + w, .012f), new Vector2(.012f + w, .012f + l), new Vector2(.012f, .012f + l));
            AddQuadOriented(r, P(0f, th, 0f), P(w, th, 0f), P(w, th, l), P(0f, th, l), upv, Vector2.zero, Vector2.right, Vector2.one, Vector2.up);
            AddQuadOriented(r, P(w, 0f, 0f), P(w, 0f, l), P(w, th, l), P(w, th, 0f), across, Vector2.zero, new Vector2(l, 0f), new Vector2(l, th), new Vector2(0f, th));
            AddQuadOriented(r, P(0f, 0f, 0f), P(0f, 0f, l), P(0f, th, l), P(0f, th, 0f), -across, Vector2.zero, new Vector2(l, 0f), new Vector2(l, th), new Vector2(0f, th));
            AddQuadOriented(r, P(0f, 0f, 0f), P(w, 0f, 0f), P(w, th, 0f), P(0f, th, 0f), Vector3.back, Vector2.zero, new Vector2(w, 0f), new Vector2(w, th), new Vector2(0f, th));
            AddQuadOriented(r, P(0f, 0f, l), P(w, 0f, l), P(w, th, l), P(0f, th, l), Vector3.forward, Vector2.zero, new Vector2(w, 0f), new Vector2(w, th), new Vector2(0f, th));
        }

        // ------------------------------------------------------------------ props and scraps per run

        /// <summary>
        /// Once per wall edge: work props against the Level 0 faces in the band (render-only,
        /// at least 1.0 m clear of every opening and crossing, 1-2 per run), paper scraps on
        /// the floor under the stripped drops, and masking tape on the paint | primer line.
        /// </summary>
        public static void EdgeExtras(Context c, in Edge edge, float ceilingA, float ceilingB)
        {
            var e = edge;
            for (var sb = 0; sb < 2; sb++)
            {
                var sideB = sb == 1;
                var key = new FaceKey(e.a, e.alongX, sideB);
                if (!c.extrasDone.Add(key)) continue;
                var face = FaceOf(c, e.a, e.b, e.alongX, sideB);
                if (!face.level0 || !face.band) continue;
                var side = sideB ? 1f : -1f;
                var nrm = e.across * side;
                var plane = e.start + e.across * (side * Half);
                var rng = new Rng(face.hash ^ Hash(e.a.x, e.a.y, e.alongX ? 1 : 0, sideB ? 3 : 5));
                var ceiling = sideB ? ceilingB : ceilingA;
                // Wall pieces exist along [0, 3] minus the opening of this edge.
                bool OnWall(float u0, float u1)
                {
                    if (u0 < Half + .05f || u1 > Cell - Half - .05f) return false;
                    if (e.kind == EdgeKind.Open) return false;
                    if (e.kind != EdgeKind.Wall && u1 > e.lo - .02f && u0 < e.hi + .02f) return false;
                    return true;
                }
                bool Clear(float u0, float u1)
                {
                    foreach (var k in face.keepOut)
                        if (u1 > k.x - 1f && u0 < k.y + 1f) return false;
                    return true;
                }
                // Props, 1-2 per run, chosen by the stage of the drop they stand at: scraping gear
                // (stool, bucket) at stripped drops, compound and tiles at primed ones, paint gear at fresh ones.
                var want = face.N(0) <= 2 || face.N(3) <= 2 ? (rng.Next() < .45f ? 2 : 1) : 0;
                // Render-only props: never on the reduced tier, never inside a room Furnish dresses or a module room.
                var floorFree = !R && (c.furnished == null || !c.furnished(face.room));
                if (!floorFree) want = 0;
                string first = null;
                for (var pi = 0; pi < want; pi++)
                {
                    for (var attempt = 0; attempt < 10; attempt++)
                    {
                        var k = rng.Int(0, 4);
                        if (face.N(k) > 2) continue;
                        var asset = PickProp(face.At(k), rng, first);
                        var info = FrontRoomsKitLibrary.GetInfo(asset);
                        if (info == null) continue;
                        var fp = info.Footprint;
                        var w = Mathf.Max(fp.width, .2f); var d = Mathf.Max(fp.height, .2f);
                        var u = k * Drop + rng.Range(w * .5f + .02f, Drop - w * .5f - .02f);
                        if (Drop < w + .04f) u = k * Drop + Drop * .5f;
                        var u0 = u - w * .5f; var u1 = u + w * .5f;
                        if (!OnWall(u0, u1) || !Clear(u0, u1))
                        {
                            // Iteration 7: slide the prop along the run to the nearest spot that is on the wall,
                            // 1.0 m clear of every opening and still inside the band (wide paint gear rarely fit
                            // inside one 0.75 m drop next to the keep-out). The first fit is unchanged.
                            var bestD = float.MaxValue; var bu = u;
                            var cands = new List<float> { Half + .06f + w * .5f, Cell - Half - .06f - w * .5f };
                            foreach (var kq in face.keepOut) { cands.Add(kq.x - 1.01f - w * .5f); cands.Add(kq.y + 1.01f + w * .5f); }
                            foreach (var cu in cands)
                            {
                                var kk = Mathf.FloorToInt(cu / Drop);
                                if (kk < 0 || kk > 3 || face.N(kk) > 2) continue;
                                if (!OnWall(cu - w * .5f, cu + w * .5f) || !Clear(cu - w * .5f, cu + w * .5f)) continue;
                                if (Mathf.Abs(cu - u) < bestD) { bestD = Mathf.Abs(cu - u); bu = cu; }
                            }
                            if (bestD == float.MaxValue) continue;
                            u = bu; u0 = u - w * .5f; u1 = u + w * .5f;
                            Count("props slid");
                        }
                        if (info.Height > ceiling - .1f) continue;
                        var gap = asset == "Kit_TransDropCloth" ? .01f : asset == "Kit_StepStool" ? .03f : .05f;
                        var pos = plane + e.along * u + nrm * (gap + d * .5f);
                        var hx = (e.alongX ? w : d) * .5f + .04f; var hz = (e.alongX ? d : w) * .5f + .04f;
                        var rect = Rect.MinMaxRect(pos.x - hx, pos.z - hz, pos.x + hx, pos.z + hz);
                        if (c.propRects.Exists(q => q.Overlaps(rect))) continue;
                        if (c.RectNearDoor(rect)) { Count("props kept out of a door sweep"); continue; }
                        c.propRects.Add(rect);
                        var yaw = Mathf.Atan2(nrm.x, nrm.z) * Mathf.Rad2Deg + rng.Range(-7f, 7f);
                        // Kit footprints are centred on the asset origin's footprint centre.
                        var centreOff = new Vector3(fp.center.x, 0f, fp.center.y);
                        var rot = Quaternion.Euler(0f, yaw, 0f);
                        c.Out.Prop(asset, pos - rot * centreOff, rot, rect, info.Height);
                        if (DebugLog != null) { var wp = c.worldOrigin + pos; DebugLog.Add("prop " + asset + " " + F(wp.x) + " " + F(wp.z)); }
                        Count("props");
                        Count("prop " + asset);
                        first = asset;
                        break;
                    }
                }
                // Paper scraps on the floor below the stripped drops.
                var scrapPrint = c.Out.Raw(-1, c.mats.scrap);
                var scrapBack = c.Out.Raw(-1, c.mats.backing);
                for (var k = 0; k <= 3 && floorFree; k++)
                {
                    if (face.At(k) != Stage.Stripped) continue;
                    var nScr = 1 + rng.Int(0, 3);
                    for (var i = 0; i < nScr; i++)
                    {
                        var u = k * Drop + rng.Range(.08f, Drop - .08f);
                        if (!OnWall(u - .05f, u + .05f) && e.kind != EdgeKind.Wall) continue;
                        if (face.keepOut.Exists(kq => Mathf.Abs(kq.y - kq.x) < 1e-4f && Mathf.Abs(u - kq.x) < .75f)) continue;   // the slab strip is lower than the carpet
                        var p = plane + e.along * u + nrm * rng.Range(.04f, .45f);
                        if (c.NearDoor(p, .12f)) { Count("scraps kept out of a door sweep"); continue; }
                        FloorScrap(scrapPrint, scrapBack, p, rng, c.worldOrigin);
                        Count("floor scraps");
                    }
                }
                // Masking tape on the fresh | primer line, where the next drop was masked off.
                var tape = c.Out.Raw(-1, c.mats.tape);
                for (var m = 1; m <= 3 && !R; m++)
                {
                    var s0 = face.At(m - 1); var s1 = face.At(m);
                    if (!((s0 == Stage.Fresh && s1 == Stage.Primer) || (s1 == Stage.Fresh && s0 == Stage.Primer))) continue;
                    var ub = m * Drop;
                    if (!OnWall(ub - .03f, ub + .03f)) continue;
                    var freshSide = s0 == Stage.Fresh ? -1f : 1f;
                    var pieces = 2 + rng.Int(0, 2);
                    for (var i = 0; i < pieces; i++)
                    {
                        var y0 = rng.Range(.25f, ceiling - .5f);
                        var len = rng.Range(.12f, .38f);
                        var ang = rng.Range(-2f, 2f) * Mathf.Deg2Rad;
                        var centre = plane + e.along * (ub - freshSide * .012f) + Vector3.up * (y0 + len * .5f) + nrm * TapeOff;
                        TapePiece(tape, centre, Vector3.up * Mathf.Cos(ang) + e.along * Mathf.Sin(ang), e.along, nrm, len, .048f);
                        Count("tape pieces");
                    }
                }
            }
        }

        static string PickProp(Stage stage, Rng rng, string not)
        {
            for (var i = 0; i < 3; i++)
            {
                var r = rng.Next();
                var a = stage == Stage.Fresh ? (r < .55f ? "Kit_TransPaintTray" : "Kit_TransDropCloth")
                    : stage == Stage.Primer ? (r < .40f ? "Kit_TransPaintTray" : r < .65f ? "Kit_TransBucket" : r < .80f ? "Kit_TransDropCloth" : r < .90f ? "Kit_TransTileBox" : "Kit_StepStool")
                    : (r < .50f ? "Kit_StepStool" : r < .80f ? "Kit_TransBucket" : "Kit_TransTileBox");
                if (a != not) return a;
            }
            return "Kit_TransBucket";
        }

        static void FloorScrap(RawCmd print, RawCmd back, Vector3 p, Rng rng, Vector3 worldOrigin)
        {
            var w = rng.Range(.06f, .20f); var l = rng.Range(.05f, .16f);
            var yaw = rng.Range(0f, Mathf.PI * 2f);
            var ax = new Vector3(Mathf.Cos(yaw), 0f, Mathf.Sin(yaw));
            var az = new Vector3(-ax.z, 0f, ax.x);
            var curlR = rng.Range(.025f, .08f);
            var flip = rng.Next() < .5f;
            var uo = new Vector2(rng.Range(0f, 3f), rng.Range(.2f, 2.2f));
            const int nu = 8, nv = 3;
            for (var i = 0; i < nu; i++)
                for (var j = 0; j < nv; j++)
                {
                    Vector3 Pt(int a, int b)
                    {
                        var s = w * a / nu; var q = l * b / nv - l * .5f;
                        var phi = s / curlR;
                        var x = phi < Mathf.PI * .9f ? curlR * Mathf.Sin(Mathf.Min(phi, Mathf.PI * .9f)) : 0f;
                        var y = phi < Mathf.PI * .9f ? curlR * (1f - Mathf.Cos(Mathf.Min(phi, Mathf.PI * .9f))) : 0f;
                        var flatLen = Mathf.Min(s, w * .55f);
                        x = s <= w * .55f ? s : w * .55f + curlR * Mathf.Sin((s - w * .55f) / curlR);
                        y = s <= w * .55f ? 0f : curlR * (1f - Mathf.Cos((s - w * .55f) / curlR));
                        return p + ax * (x - w * .4f) + az * q + Vector3.up * (.0012f + y + .002f * Mathf.Sin(a * 1.7f + b));
                    }
                    var a0 = Pt(i, j); var b0 = Pt(i + 1, j); var c0 = Pt(i + 1, j + 1); var d0 = Pt(i, j + 1);
                    var nrm = Vector3.Cross(d0 - a0, b0 - a0).normalized;
                    if (nrm.y < 0f) nrm = -nrm;
                    Vector2 U(int a, int b) => uo + new Vector2(w * a / nu, l * b / nv);
                    var top = flip ? back : print;
                    var bot = flip ? print : back;
                    AddQuadOriented(top, a0, b0, c0, d0, nrm, U(i, j), U(i + 1, j), U(i + 1, j + 1), U(i, j + 1));
                    AddQuadOriented(bot, a0 - nrm * .0003f, b0 - nrm * .0003f, c0 - nrm * .0003f, d0 - nrm * .0003f, -nrm, U(i, j), U(i + 1, j), U(i + 1, j + 1), U(i, j + 1));
                }
        }

        static void TapePiece(RawCmd r, Vector3 centre, Vector3 run, Vector3 across, Vector3 nrm, float len, float width)
        {
            var a = centre - run * (len * .5f) - across * (width * .5f);
            var b = centre - run * (len * .5f) + across * (width * .5f);
            var cc = centre + run * (len * .5f) + across * (width * .5f);
            var d = centre + run * (len * .5f) - across * (width * .5f);
            AddQuadOriented(r, a, b, cc, d, nrm, new Vector2(0f, 0f), new Vector2(width, 0f), new Vector2(width, len), new Vector2(0f, len));
        }

        static Vector3 Abs(Vector3 v) => new Vector3(Mathf.Abs(v.x), Mathf.Abs(v.y), Mathf.Abs(v.z));
    }
}
