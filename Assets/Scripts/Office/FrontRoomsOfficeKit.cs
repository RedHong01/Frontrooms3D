using System;
using System.Collections.Generic;
using UnityEngine;

/// <summary>
/// Furnishes an office floor (Level 4 look): cubicle pods and wall rows of
/// fabric panels, laminate desks, beige CRTs and task chairs; a vending
/// machine, water cooler, copier and filing cabinets against the walls; a
/// blacked-out interior window; paper, binders and bins; rarely a structural
/// column (Red: the Backrooms is a maze of walls, not a pillar hall).
///
/// Called by the maze (FrontRoomsMapWorld, Office zones) through reflection
/// and by the look-dev hall. Everything is parented under
/// <paramref name="parent"/> and is a pure function of the seed, so a chunk
/// that is destroyed and rebuilt gets the same furniture.
///
/// Dress builds the room in one call; BeginDress returns a
/// <see cref="FrontRoomsDressJob"/> that builds exactly the same objects a
/// little per Step (layout solving and spawning are both sliced), for a
/// per-frame budget. Dress is BeginDress run to completion.
///
/// Contract (Documentation/LEVEL_MODULE_SPEC.md):
/// * floorXZ is the clear floor in parent-local metres (x→X, y→Z, floor at
///   y = 0). Its edges are walls except where a keepClear strip touches them.
/// * keepClear strips (doorways, arches, open edges, breakable windows) stay
///   empty, and every strip stays connected to every other through aisles at
///   least <see cref="MinAisle"/> wide (each placement is flood-fill tested).
/// * Map rooms are n x 3 m cells with 0.16 m walls on the cell edges, so the
///   clear width is n·3 − 0.16; when the rect matches, columns sit on interior
///   cell corners and decor windows centre on a single cell's wall stretch.
/// * Unit sizes: desk 1.524 x 0.762, panel 1.524 / 0.762 wide, station
///   1.524 x 1.70, pod aisles ≥ 1.6 m, wall units keep a 0.5 m service zone.
///
/// Records and screens (OFFICE-PORT, game visual line, 2026-11-12; the port audit's
/// item 2, research/structures_assets/60_build.md PA.5): after the pods and wall
/// rows, a room can take scene 4's P16 records kits (lateral files 2 / 4 / 5 with
/// one drawer out, open-shelf end-tab files, records carton stacks, a stack of
/// stack chairs) and P17's freestanding screens (1.35 / 1.65 m on T-feet), where an
/// office of 1990 keeps them: file runs against free wall stretches, a carton stack
/// at a run's open end, the chairs in a corner, a screen across a pod's end or as a
/// wing at a wall row's end. Every piece keeps a measured aisle of MinAisle in
/// front of it (to any prop, the floor's edge counts as a wall), keeps off keepClear
/// strips and wall units' service zones, and is flood-fill tested like the rest.
/// They are planned last, from a stream of their own, so with the switch off (and
/// with it on) every earlier piece is exactly what it was. Switches:
/// <see cref="TitleRecords"/> (the title's Office) and <see cref="MapRecords"/>
/// (the map's Office zones and every caller that does not choose).
/// </summary>
public static class FrontRoomsOfficeKit
{
    public const float Aisle = 1.6f;      // between pods: the chase lane
    public const float MinAisle = 1.0f;   // between any keepClear strips
    const float Cell = .25f;
    const float MapCell = 3f;
    const float MapWall = .16f;

    // Kit asset names (Resources/Props/Models). Missing assets are skipped.
    public const string Panel = "Kit_CubiclePanel";           // 1.524 m wide fabric panel, front +Z
    public const string PanelShort = "Kit_CubiclePanelShort"; // 0.762 m end panel (desk depth)
    public const string PanelTall = "Kit_CubiclePanelTall";   // 1.65 m spine panel (blocks the Relay's 1.6 m sight ray)
    public const string Post = "Kit_PanelPost";               // 64 mm connector post at panel joints
    public const string PostTall = "Kit_PanelPostTall";
    const float PostWidth = .064f;
    public const string Desk = "Kit_OfficeDesk";              // 1.524 x 0.762 m worksurface + pedestal
    public const string Monitor = "Kit_CRTMonitor";
    public const string PC = "Kit_PCDesktop";
    public const string Keyboard = "Kit_Keyboard";
    public const string Mouse = "Kit_Mouse";
    public const string Chair = "Kit_TaskChair";              // armless grey 1990 task chair (W2)
    public const string ChairNavy = "Kit_TaskChair_Navy";     // the same chair in navy: 30 % of rooms (W2)
    public const string ChairArmed = "Kit_TaskChair_Armed";   // the black armed chair: the odd one, 15 % of stations (W2)
    public const string Phone = "Kit_DeskPhone";
    public const string Paper = "Kit_PaperStack";
    public const string Binders = "Kit_Binders";
    public const string Bin = "Kit_TrashBin";
    public const string Vending = "Kit_VendingMachine";
    public const string Cooler = "Kit_WaterCooler";
    public const string Copier = "Kit_Copier";
    public const string Filing = "Kit_FilingCabinet";
    public const string Window = "Kit_InteriorWindow";

    // OFFICE-PORT records and screens (scene 4's P16 / P17 kits, Resources/Props/Models; front +Z, floor centre origin).
    public const string LateralFile2 = "Kit_LateralFile_2";          // 36 x 18 in, counter height 0.724 m
    public const string LateralFile4 = "Kit_LateralFile_4";          // 36 x 18 x 52.5 in, recessed pulls, lock
    public const string LateralFile4Open = "Kit_LateralFile_4_Open"; // its 2nd drawer out 0.38 m (one a room at most)
    public const string LateralFile5 = "Kit_LateralFile_5";          // 1.67 m
    public const string OpenShelf = "Kit_OpenShelfFile";             // 7 tiers of end-tab folders, 0.914 x 0.305 x 2.134
    public const string OpenShelfGappy = "Kit_OpenShelfFile_Gappy";  // gaps, leaning groups, out-guides
    public const string CartonStack3 = "Kit_RecordsCarton_Stack3";   // three NARA cartons high
    public const string CartonStack5 = "Kit_RecordsCarton_Stack5";   // columns of three and two
    public const string CartonSagging = "Kit_RecordsCarton_Sagging"; // four high, the lower ones bowed
    public const string StackChairs = "Kit_StackChair_Stack6";       // six stack chairs nested (navy; _Charcoal / _Teal)
    public const string ScreenLow = "Kit_PanelFreestanding_1350";    // 60 in screen at 53 in on two T-feet (under the 1.6 m sight ray)
    public const string ScreenMid = "Kit_PanelFreestanding_1650";    // the same at the family's 65 in

    /// <summary>
    /// OFFICE-PORT: the title's Office (FrontRoomsTitleVignettes.OfficeDress, game visual's) dresses with the records kits and
    /// freestanding screens. ON: the title is ours (PORT-AUDIT PA.5 item 2).
    /// </summary>
    public static bool TitleRecords = true;

    /// <summary>
    /// OFFICE-PORT: the map's Office zones (FrontRoomsMapWorld's Dress / BeginDress calls) and every other caller that does not
    /// pass its own choice (scene 4's F2 dressing, the look-dev hall, the stream's legacy Level 4 variant). OFF until the level
    /// design line confirms its layout tests and the Relay's sight lines with it on; then one line of theirs switches it on
    /// (FrontRoomsOfficeKit.MapRecords = true before the first room is dressed). Off, every room is what it was, piece for piece.
    /// </summary>
    public static bool MapRecords = false;

    /// <summary>Floor the records stage keeps free (the room's metres, as keepClear), read as the room's dressing starts, like
    /// <see cref="MapRecords"/>; null: no such rule, every room as before (the title's). The map hands in the floor in front of the EXIT
    /// sign (empty: no EXIT), and with it an open drawer's aisle stays free of every later piece too.</summary>
    public static Rect[] RecordsClear;

    // ------------------------------------------------------------- occupancy
    /// <summary>
    /// The floor as 0.25 m cells with a prop layer and a reserved layer.
    ///
    /// Connectivity (every keepClear strip reachable from the first through
    /// cells at least clearance/2 from any prop) used to be answered by cloning
    /// the grid, re-deriving the walkable mask (a 5 x 5 dilation of every prop
    /// over the whole floor) and flood-filling it for every placement attempt.
    /// It is now incremental and gives the same answers:
    /// * the walkable mask is kept up to date as props are added (adding a prop
    ///   only clears the cells within the clearance radius of it);
    /// * the cells reachable from the first strip in the committed layout are
    ///   kept; a trial placement whose newly blocked cells miss that region
    ///   cannot change it (same seeds, same component), so the answer is the
    ///   committed one; otherwise one flood runs over reused buffers.
    /// </summary>
    sealed class Occupancy
    {
        readonly Rect floor;
        readonly int w, h;
        readonly bool[] prop;      // physical obstacles
        readonly bool[] reserved;  // keepClear, service zones, aisles: walkable but not furnishable
        // OFFICE-PORT: the reserved cells that stay unbuilt for the records and screens too (keepClear, wall units' and
        // columns' service zones, the records' own aisles); pods' halos and wall rows' aisles are reserved only, where a late
        // piece may stand if its measured aisle allows. Read only by the records stage.
        readonly bool[] noBuild;
        /// <summary>Every prop footprint as committed (exact metres), for the records stage's measured aisles.</summary>
        public readonly List<Rect> props = new List<Rect>();

        // Walkable mask for walkR (the MinAisle clearance), maintained by MarkProp.
        readonly int walkR;
        readonly bool[] walk;
        // Flood scratch: a cell is seen in a flood when mark[i] == that flood's stamp.
        readonly int[] queue;
        int[] mark, spare;
        int stamp;
        // Cells a trial placement would make unwalkable: blocked[i] == blockStamp.
        readonly int[] blocked;
        int blockStamp;
        // The committed layout's region reachable from strips[0] (in mark with baseStamp).
        bool baseValid, baseConnected;
        Rect[] baseStrips;
        int baseStamp;

        public Occupancy(Rect floor)
        {
            this.floor = floor;
            w = Mathf.Max(1, Mathf.CeilToInt(floor.width / Cell));
            h = Mathf.Max(1, Mathf.CeilToInt(floor.height / Cell));
            prop = new bool[w * h];
            reserved = new bool[w * h];
            noBuild = new bool[w * h];
            walkR = Radius(MinAisle);
            walk = new bool[w * h];
            for (var i = 0; i < walk.Length; i++) walk[i] = true;
            queue = new int[w * h];
            mark = new int[w * h];
            spare = new int[w * h];
            blocked = new int[w * h];
        }

        static int Radius(float clearance) => Mathf.CeilToInt(clearance * .5f / Cell);

        void Range(Rect r, out int x0, out int y0, out int x1, out int y1)
        {
            x0 = Mathf.Max(0, Mathf.FloorToInt((r.xMin - floor.xMin) / Cell + 1e-3f));
            y0 = Mathf.Max(0, Mathf.FloorToInt((r.yMin - floor.yMin) / Cell + 1e-3f));
            x1 = Mathf.Min(w, Mathf.CeilToInt((r.xMax - floor.xMin) / Cell - 1e-3f));
            y1 = Mathf.Min(h, Mathf.CeilToInt((r.yMax - floor.yMin) / Cell - 1e-3f));
        }

        public bool Inside(Rect r) =>
            r.xMin >= floor.xMin - 1e-3f && r.yMin >= floor.yMin - 1e-3f && r.xMax <= floor.xMax + 1e-3f && r.yMax <= floor.yMax + 1e-3f;

        public bool Free(Rect r)
        {
            if (!Inside(r)) return false;
            Range(r, out var x0, out var y0, out var x1, out var y1);
            for (var y = y0; y < y1; y++)
                for (var x = x0; x < x1; x++)
                    if (prop[y * w + x] || reserved[y * w + x]) return false;
            return true;
        }

        /// <summary>Free of props only (a placement may border a reserved zone).</summary>
        public bool FreeOfProps(Rect r)
        {
            Range(r, out var x0, out var y0, out var x1, out var y1);
            for (var y = y0; y < y1; y++)
                for (var x = x0; x < x1; x++)
                    if (prop[y * w + x]) return false;
            return true;
        }

        /// <summary>Mark a prop without a connectivity test (obstacles handed in by the map).</summary>
        public void TakeProp(Rect r)
        {
            MarkProp(r);
            baseValid = false;
        }

        public void Reserve(Rect r)
        {
            Range(r, out var x0, out var y0, out var x1, out var y1);
            for (var y = y0; y < y1; y++)
                for (var x = x0; x < x1; x++)
                    reserved[y * w + x] = true;
        }

        /// <summary>Reserve (the same cells, the same effect on every earlier piece) and keep the cells unbuilt for the
        /// records stage as well.</summary>
        public void ReserveHard(Rect r)
        {
            Reserve(r);
            Range(r, out var x0, out var y0, out var x1, out var y1);
            for (var y = y0; y < y1; y++)
                for (var x = x0; x < x1; x++)
                    noBuild[y * w + x] = true;
        }

        /// <summary>Floor only the records stage keeps free, exact metres: the EXIT sign's (RecordsClear), an open drawer's aisle.</summary>
        public void KeepLate(Rect r) => late.Add(r);
        /// <summary>The map's rooms: an open drawer's aisle is kept as well.</summary>
        public bool KeepsDrawerAisle;
        readonly List<Rect> late = new List<Rect>();

        /// <summary>OFFICE-PORT: inside the floor, on no prop (exact footprints) and no unbuilt reserved cell, read on the rect
        /// less 0.13 m a side so a neighbour's cell at a shared edge is no hit (a pod's halo is allowed).</summary>
        public bool FreeForLate(Rect r)
        {
            if (!Inside(r) || HitsProp(r, .005f)) return false;
            foreach (var k in late)
                if (Mathf.Min(k.xMax, r.xMax) - Mathf.Max(k.xMin, r.xMin) > .005f && Mathf.Min(k.yMax, r.yMax) - Mathf.Max(k.yMin, r.yMin) > .005f) return false;
            var s = Rect.MinMaxRect(r.xMin + .13f, r.yMin + .13f, Mathf.Max(r.xMin + .13f, r.xMax - .13f), Mathf.Max(r.yMin + .13f, r.yMax - .13f));
            Range(s, out var x0, out var y0, out var x1, out var y1);
            if (x1 <= x0) x1 = Mathf.Min(w, x0 + 1);
            if (y1 <= y0) y1 = Mathf.Min(h, y0 + 1);
            for (var y = y0; y < y1; y++)
                for (var x = x0; x < x1; x++)
                    if (noBuild[y * w + x]) return false;
            return true;
        }

        /// <summary>OFFICE-PORT: true when a committed prop footprint overlaps <paramref name="r"/> by more than
        /// <paramref name="tolerance"/> on both axes (exact metres, not cells).</summary>
        public bool HitsProp(Rect r, float tolerance)
        {
            for (var i = 0; i < props.Count; i++)
            {
                var p = props[i];
                var dx = Mathf.Min(p.xMax, r.xMax) - Mathf.Max(p.xMin, r.xMin);
                var dz = Mathf.Min(p.yMax, r.yMax) - Mathf.Max(p.yMin, r.yMin);
                if (dx > tolerance && dz > tolerance) return true;
            }
            return false;
        }

        void MarkProp(Rect r)
        {
            props.Add(r);
            Range(r, out var x0, out var y0, out var x1, out var y1);
            if (x1 <= x0 || y1 <= y0) return;
            for (var y = y0; y < y1; y++)
                for (var x = x0; x < x1; x++)
                    prop[y * w + x] = true;
            // Walkable means no prop within walkR cells (Chebyshev); out-of-grid cells never count.
            int wx0 = Mathf.Max(0, x0 - walkR), wx1 = Mathf.Min(w, x1 + walkR);
            int wy0 = Mathf.Max(0, y0 - walkR), wy1 = Mathf.Min(h, y1 + walkR);
            for (var y = wy0; y < wy1; y++)
                for (var x = wx0; x < wx1; x++)
                    walk[y * w + x] = false;
        }

        /// <summary>
        /// Take a prop only if every strip stays connected through cells at least
        /// clearance/2 from any prop (what cloning the grid, adding the prop and
        /// testing Connected answered before). True when it was taken.
        /// </summary>
        public bool TryTakeProp(Rect footprint, Rect[] strips, float clearance)
        {
            if (strips == null || strips.Length < 2) { TakeProp(footprint); return true; }
            if (Radius(clearance) != walkR) return TryTakePropSlow(footprint, strips, clearance);
            EnsureBase(strips);
            Range(footprint, out var x0, out var y0, out var x1, out var y1);
            blockStamp++;
            var touchesBase = false;
            if (x1 > x0 && y1 > y0)
            {
                int wx0 = Mathf.Max(0, x0 - walkR), wx1 = Mathf.Min(w, x1 + walkR);
                int wy0 = Mathf.Max(0, y0 - walkR), wy1 = Mathf.Min(h, y1 + walkR);
                for (var y = wy0; y < wy1; y++)
                    for (var x = wx0; x < wx1; x++)
                    {
                        var i = y * w + x;
                        if (!walk[i]) continue;
                        blocked[i] = blockStamp;
                        if (mark[i] == baseStamp) touchesBase = true;
                    }
            }
            if (!touchesBase)
            {
                // The reachable region does not change: the answer is the committed one.
                if (!baseConnected) return false;
                MarkProp(footprint);
                return true;
            }
            // Flood the trial layout into the spare buffer.
            var trialStamp = ++stamp;
            Flood(strips[0], spare, trialStamp, true);
            for (var s = 1; s < strips.Length; s++)
                if (!Reached(strips[s], spare, trialStamp)) return false;
            MarkProp(footprint);
            // The trial region is the committed region now.
            (mark, spare) = (spare, mark);
            baseStamp = trialStamp;
            baseConnected = true;
            return true;
        }

        void EnsureBase(Rect[] strips)
        {
            if (baseValid && baseStrips == strips) return;
            baseStamp = ++stamp;
            Flood(strips[0], mark, baseStamp, false);
            baseConnected = true;
            for (var s = 1; s < strips.Length && baseConnected; s++)
                if (!Reached(strips[s], mark, baseStamp)) baseConnected = false;
            baseStrips = strips;
            baseValid = true;
        }

        /// <summary>The original test, for a clearance other than the cached one (unused by the kit itself).</summary>
        bool TryTakePropSlow(Rect footprint, Rect[] strips, float clearance)
        {
            var saved = (bool[])prop.Clone();
            Range(footprint, out var x0, out var y0, out var x1, out var y1);
            for (var y = y0; y < y1; y++)
                for (var x = x0; x < x1; x++)
                    prop[y * w + x] = true;
            var ok = ConnectedFresh(strips, clearance);
            Array.Copy(saved, prop, prop.Length);
            if (ok) TakeProp(footprint);
            return ok;
        }

        /// <summary>
        /// Every keepClear strip reachable from the first through cells at
        /// least clearance/2 from any prop (a capsule walking down the aisle).
        /// </summary>
        public bool Connected(Rect[] strips, float clearance)
        {
            if (strips == null || strips.Length < 2) return true;
            if (Radius(clearance) != walkR) return ConnectedFresh(strips, clearance);
            var s0 = ++stamp;
            Flood(strips[0], spare, s0, false);
            for (var s = 1; s < strips.Length; s++)
                if (!Reached(strips[s], spare, s0)) return false;
            return true;
        }

        bool ConnectedFresh(Rect[] strips, float clearance)
        {
            if (strips == null || strips.Length < 2) return true;
            var fresh = Walkable(clearance);
            var seen = new int[w * h];
            FloodWith(strips[0], fresh, seen, 1);
            for (var s = 1; s < strips.Length; s++)
                if (!Reached(strips[s], seen, 1)) return false;
            return true;
        }

        /// <summary>
        /// The largest set of strips that are connected to each other. Used once per
        /// room when the obstacles handed in (module props, a pile) already cut the
        /// floor apart: dressing then keeps those strips joined instead of failing
        /// every placement. Returns the input unchanged in a normal room.
        /// </summary>
        public Rect[] Joined(Rect[] strips, float clearance)
        {
            if (strips == null || strips.Length < 2 || Connected(strips, clearance)) return strips;
            var fresh = Radius(clearance) != walkR ? Walkable(clearance) : null;
            var done = new bool[strips.Length];
            var best = new List<Rect>();
            for (var s = 0; s < strips.Length; s++)
            {
                if (done[s]) continue;
                var st = ++stamp;
                if (fresh != null) FloodWith(strips[s], fresh, spare, st);
                else Flood(strips[s], spare, st, false);
                var group = new List<Rect>();
                for (var t = 0; t < strips.Length; t++)
                    if (t == s || (!done[t] && Reached(strips[t], spare, st))) { group.Add(strips[t]); done[t] = true; }
                if (group.Count > best.Count) best = group;
            }
            return best.ToArray();
        }

        bool Reached(Rect strip, int[] seen, int s)
        {
            Range(strip, out var x0, out var y0, out var x1, out var y1);
            if (x1 <= x0 || y1 <= y0) return true;   // sub-cell strip: nothing to reach
            for (var y = y0; y < y1; y++)
                for (var x = x0; x < x1; x++)
                    if (seen[y * w + x] == s) return true;
            return false;
        }

        /// <summary>Breadth-first fill of the walkable cells (minus a trial's blocked cells) from a strip.</summary>
        void Flood(Rect from, int[] seen, int s, bool trial)
        {
            var bs = trial ? blockStamp : int.MinValue;
            var head = 0;
            var tail = 0;
            Range(from, out var x0, out var y0, out var x1, out var y1);
            for (var y = y0; y < y1; y++)
                for (var x = x0; x < x1; x++)
                {
                    var i = y * w + x;
                    if (walk[i] && blocked[i] != bs && seen[i] != s) { seen[i] = s; queue[tail++] = i; }
                }
            while (head < tail)
            {
                var i = queue[head++];
                var x = i % w;
                if (x + 1 < w) { var n = i + 1; if (seen[n] != s && walk[n] && blocked[n] != bs) { seen[n] = s; queue[tail++] = n; } }
                if (x > 0) { var n = i - 1; if (seen[n] != s && walk[n] && blocked[n] != bs) { seen[n] = s; queue[tail++] = n; } }
                if (i + w < w * h) { var n = i + w; if (seen[n] != s && walk[n] && blocked[n] != bs) { seen[n] = s; queue[tail++] = n; } }
                if (i - w >= 0) { var n = i - w; if (seen[n] != s && walk[n] && blocked[n] != bs) { seen[n] = s; queue[tail++] = n; } }
            }
        }

        void FloodWith(Rect from, bool[] open, int[] seen, int s)
        {
            var head = 0;
            var tail = 0;
            Range(from, out var x0, out var y0, out var x1, out var y1);
            for (var y = y0; y < y1; y++)
                for (var x = x0; x < x1; x++)
                {
                    var i = y * w + x;
                    if (open[i] && seen[i] != s) { seen[i] = s; queue[tail++] = i; }
                }
            while (head < tail)
            {
                var i = queue[head++];
                int x = i % w, y = i / w;
                if (x + 1 < w && open[i + 1] && seen[i + 1] != s) { seen[i + 1] = s; queue[tail++] = i + 1; }
                if (x > 0 && open[i - 1] && seen[i - 1] != s) { seen[i - 1] = s; queue[tail++] = i - 1; }
                if (y + 1 < h && open[i + w] && seen[i + w] != s) { seen[i + w] = s; queue[tail++] = i + w; }
                if (y > 0 && open[i - w] && seen[i - w] != s) { seen[i - w] = s; queue[tail++] = i - w; }
            }
        }

        /// <summary>Cells at least clearance/2 from any prop, derived from scratch (only for an uncached clearance).</summary>
        bool[] Walkable(float clearance)
        {
            var r = Radius(clearance);
            var open = new bool[w * h];
            for (var y = 0; y < h; y++)
                for (var x = 0; x < w; x++)
                {
                    var ok = true;
                    for (var dy = -r; dy <= r && ok; dy++)
                        for (var dx = -r; dx <= r && ok; dx++)
                        {
                            int xx = x + dx, yy = y + dy;
                            if (xx < 0 || yy < 0 || xx >= w || yy >= h) continue; // walls are the strips' own business
                            if (prop[yy * w + xx]) ok = false;
                        }
                    open[y * w + x] = ok;
                }
            return open;
        }
    }

    /// <summary>Deterministic pseudo-random stream (no UnityEngine.Random state).</summary>
    sealed class Rng
    {
        uint state;
        public Rng(int seed) { state = (uint)seed * 2654435761u + 0x9E3779B9u; if (state == 0) state = 1; }
        public float Next() { state ^= state << 13; state ^= state >> 17; state ^= state << 5; return (state & 0xFFFFFF) / 16777216f; }
        public float Range(float a, float b) => a + (b - a) * Next();
        public int Range(int a, int bExclusive) => a + Mathf.Min(bExclusive - a - 1, (int)(Next() * (bExclusive - a)));
        public bool Chance(float p) => Next() < p;
        public void Shuffle<T>(IList<T> list) { for (var i = list.Count - 1; i > 0; i--) { var k = Range(0, i + 1); (list[i], list[k]) = (list[k], list[i]); } }
    }

    /// <summary>The map's 3 m cell lattice under this floor, if the rect is a map room.</summary>
    struct Lattice
    {
        public bool on;
        public int nx, nz;
        public Vector2 origin; // cell corner below-left of the floor

        public static Lattice Of(Rect f)
        {
            var nx = Mathf.RoundToInt((f.width + MapWall) / MapCell);
            var nz = Mathf.RoundToInt((f.height + MapWall) / MapCell);
            var on = nx >= 1 && nz >= 1
                && Mathf.Abs(nx * MapCell - MapWall - f.width) < .06f
                && Mathf.Abs(nz * MapCell - MapWall - f.height) < .06f;
            return new Lattice { on = on, nx = nx, nz = nz, origin = new Vector2(f.xMin - MapWall * .5f, f.yMin - MapWall * .5f) };
        }
    }

    struct WallSide
    {
        public Vector2 a, b;      // along the wall, in floor coordinates
        public Vector2 inward;
        public float yaw;         // kit front (+Z) turned toward the room
        public float Length => Vector2.Distance(a, b);
        public Vector2 Along => (b - a) / Mathf.Max(Length, 1e-4f);
    }

    /// <summary>The dressing root's node in a <see cref="FrontRoomsDressBuild"/>.</summary>
    const int Root = -1;

    // =================================================================== Dress

    /// <summary>
    /// Map path (LEVEL_MODULE_SPEC column rule v1): the map owns columns and
    /// passes their footprints as <paramref name="obstacles"/>; Dress treats
    /// them as occupied with a 0.45 m halo and places no columns itself.
    /// </summary>
    public static void Dress(Transform parent, Rect floorXZ, float ceilingHeight, int seed, Rect[] keepClear, Rect[] obstacles)
    {
        BeginDress(parent, floorXZ, ceilingHeight, seed, keepClear, obstacles).Complete();
    }

    /// <summary>
    /// The map path with the records and screens chosen by the caller (OFFICE-PORT): <paramref name="records"/> true adds them
    /// after everything else, false is the six-argument Dress exactly. The title's Office passes <see cref="TitleRecords"/>.
    /// <paramref name="recordsSeed"/> seeds the records' own streams (0: the room's seed), so a designed room can pick its
    /// records without moving a desk.
    /// </summary>
    public static void Dress(Transform parent, Rect floorXZ, float ceilingHeight, int seed, Rect[] keepClear, Rect[] obstacles, bool records, int recordsSeed = 0)
    {
        BeginDress(parent, floorXZ, ceilingHeight, seed, keepClear, obstacles, records, recordsSeed).Complete();
    }

    /// <summary>Look-dev / room-stream path: Dress places its own (0.9 m Office) columns.</summary>
    public static void Dress(Transform parent, Rect floorXZ, float ceilingHeight, int seed, Rect[] keepClear)
    {
        BeginDress(parent, floorXZ, ceilingHeight, seed, keepClear).Complete();
    }

    /// <summary>
    /// Time-sliced map path: the same room as <see cref="Dress(Transform, Rect, float, int, Rect[], Rect[])"/>,
    /// built by <see cref="FrontRoomsDressJob.Step"/>. The "office dressing" root is created now
    /// (where Dress creates it); its contents arrive over the steps. One open job per parent
    /// (see <see cref="FrontRoomsDressJob"/>): finish it before the next room under the same chunk.
    /// </summary>
    public static FrontRoomsDressJob BeginDress(Transform parent, Rect floorXZ, float ceilingHeight, int seed, Rect[] keepClear, Rect[] obstacles)
    {
        return Begin(parent, floorXZ, ceilingHeight, seed, keepClear, obstacles ?? Array.Empty<Rect>(), false, MapRecords);
    }

    /// <summary>Time-sliced map path with the records and screens chosen by the caller (OFFICE-PORT; see the seven-argument Dress).</summary>
    public static FrontRoomsDressJob BeginDress(Transform parent, Rect floorXZ, float ceilingHeight, int seed, Rect[] keepClear, Rect[] obstacles, bool records, int recordsSeed = 0)
    {
        return Begin(parent, floorXZ, ceilingHeight, seed, keepClear, obstacles ?? Array.Empty<Rect>(), false, records, recordsSeed);
    }

    /// <summary>Time-sliced look-dev / room-stream path (places its own columns).</summary>
    public static FrontRoomsDressJob BeginDress(Transform parent, Rect floorXZ, float ceilingHeight, int seed, Rect[] keepClear)
    {
        return Begin(parent, floorXZ, ceilingHeight, seed, keepClear, Array.Empty<Rect>(), true, MapRecords);
    }

    sealed class OfficeJob : FrontRoomsDressJob { }

    static FrontRoomsDressJob Begin(Transform parent, Rect floorXZ, float ceilingHeight, int seed, Rect[] keepClear, Rect[] obstacles, bool placeColumns, bool records, int recordsSeed = 0)
    {
        var job = new OfficeJob();
        if (parent == null || floorXZ.width < 2.4f || floorXZ.height < 2.4f)
        {
            job.Start(null, null);
            return job;
        }
        var root = new GameObject("office dressing").transform;
        root.SetParent(parent, false);
        var build = new FrontRoomsDressBuild(root);
        build.Watch(root);
        // The inputs are read when solving starts; copies keep a caller's later edits out.
        var clearCopy = keepClear != null ? (Rect[])keepClear.Clone() : null;
        var obstacleCopy = (Rect[])obstacles.Clone();
        var recordsClear = records && RecordsClear != null ? (Rect[])RecordsClear.Clone() : null;
        job.Start(Solve(build, floorXZ, ceilingHeight, seed, clearCopy, obstacleCopy, placeColumns, records, recordsSeed, recordsClear).GetEnumerator(), build);
        return job;
    }

    /// <summary>The layout, a placement attempt (or a few cheap ones) per step.</summary>
    static IEnumerable<bool> Solve(FrontRoomsDressBuild b, Rect floorXZ, float ceilingHeight, int seed, Rect[] keepClear, Rect[] obstacles, bool placeColumns, bool records, int recordsSeed, Rect[] recordsClear)
    {
        var rng = new Rng(seed);
        var chairs = Mix((uint)seed);   // W2 chair lot: an integer hash of the seed, no rng draw (ChairFor)
        var occ = new Occupancy(floorXZ);
        var clear = ClipStrips(keepClear, floorXZ);
        foreach (var r in clear) occ.ReserveHard(Expand(r, .25f));
        foreach (var o in obstacles) { occ.TakeProp(o); occ.ReserveHard(Expand(o, .45f)); }
        // Obstacles from the map (module props, a pile) can already cut the strips
        // apart. Every strip stays reserved, but placements only have to keep the
        // largest still-joined set connected; otherwise every TryCommit fails and
        // the room is left empty.
        var joined = occ.Joined(clear, MinAisle);
        if (joined.Length < clear.Length)
            Debug.LogWarning("[FrontRoomsOfficeKit] Obstacles cut " + (clear.Length - joined.Length) + " strip(s) off; dressing round the rest.");
        clear = joined;
        var lattice = Lattice.Of(floorXZ);
        var sides = Sides(floorXZ);
        rng.Shuffle(sides);
        yield return true;

        if (placeColumns)
            foreach (var s in PlaceColumns(b, floorXZ, ceilingHeight, rng, occ, lattice, clear)) yield return s;
        foreach (var s in PlaceWallUnits(b, floorXZ, ceilingHeight, rng, occ, clear, sides, lattice)) yield return s;
        // Every pod and wall row keeps a full chase lane (Aisle) to every other.
        var runs = new List<Rect>();
        var placed = new List<RunInfo>();
        var minSide = Mathf.Min(floorXZ.width, floorXZ.height);
        if (minSide < 7f)
            foreach (var s in PlaceWallRows(b, floorXZ, rng, occ, clear, sides, 2, runs, chairs, placed)) yield return s;
        else
        {
            foreach (var s in PlacePods(b, floorXZ, rng, occ, clear, runs, chairs, placed)) yield return s;
            foreach (var s in PlaceWallRows(b, floorXZ, rng, occ, clear, sides, 1, runs, chairs, placed)) yield return s;
        }
        // OFFICE-PORT: the records and screens go last, from their own stream, so nothing above moves.
        occ.KeepsDrawerAisle = recordsClear != null;
        if (recordsClear != null) foreach (var r in recordsClear) occ.KeepLate(r);
        if (records)
            foreach (var s in PlaceRecords(b, floorXZ, ceilingHeight, recordsSeed != 0 ? recordsSeed : seed, occ, clear, sides, placed, chairs)) yield return s;
    }

    static Rect[] ClipStrips(Rect[] strips, Rect floor)
    {
        var list = new List<Rect>();
        if (strips != null)
            foreach (var s in strips)
            {
                var xMin = Mathf.Max(s.xMin, floor.xMin); var yMin = Mathf.Max(s.yMin, floor.yMin);
                var xMax = Mathf.Min(s.xMax, floor.xMax); var yMax = Mathf.Min(s.yMax, floor.yMax);
                if (xMax - xMin > .05f && yMax - yMin > .05f) list.Add(Rect.MinMaxRect(xMin, yMin, xMax, yMax));
            }
        return list.ToArray();
    }

    static List<WallSide> Sides(Rect f) => new List<WallSide>
    {
        // South wall (yMin) faces +Z, north faces -Z, west faces +X, east faces -X.
        new WallSide { a = new Vector2(f.xMin, f.yMin), b = new Vector2(f.xMax, f.yMin), inward = Vector2.up, yaw = 0f },
        new WallSide { a = new Vector2(f.xMax, f.yMax), b = new Vector2(f.xMin, f.yMax), inward = Vector2.down, yaw = 180f },
        new WallSide { a = new Vector2(f.xMin, f.yMax), b = new Vector2(f.xMin, f.yMin), inward = Vector2.right, yaw = 90f },
        new WallSide { a = new Vector2(f.xMax, f.yMin), b = new Vector2(f.xMax, f.yMax), inward = Vector2.left, yaw = -90f },
    };

    /// <summary>Commit a footprint only if every keepClear strip stays connected. A hard service zone (a wall unit's, a
    /// column's halo, a record's aisle) also stays unbuilt for the records stage (Occupancy.ReserveHard); the reservation
    /// every earlier piece sees is the same either way.</summary>
    static bool TryCommit(Occupancy occ, Rect[] clear, Rect footprint, Rect? service, bool hard = false)
    {
        if (!occ.TryTakeProp(footprint, clear, MinAisle)) return false;
        if (service.HasValue)
        {
            if (hard) occ.ReserveHard(service.Value);
            else occ.Reserve(service.Value);
        }
        return true;
    }

    // ================================================================ columns

    static IEnumerable<bool> PlaceColumns(FrontRoomsDressBuild b, Rect floor, float ceiling, Rng rng, Occupancy occ, Lattice lattice, Rect[] clear)
    {
        // Few, structural columns (the map's rule v1 uses 0.9 m in Office zones):
        // interior cell corners of the map lattice, or a 6 m grid off the map.
        const float size = .9f;
        var candidates = new List<Vector2>();
        int max;
        if (lattice.on)
        {
            if (lattice.nx < 3 || lattice.nz < 3) yield break;
            max = lattice.nx >= 4 && lattice.nz >= 4 ? rng.Range(1, 5) : (rng.Chance(.6f) ? 1 : 0);
            for (var i = 1; i < lattice.nx; i++)
                for (var j = 1; j < lattice.nz; j++)
                    candidates.Add(lattice.origin + new Vector2(i * MapCell, j * MapCell));
        }
        else
        {
            if (floor.width < 9f || floor.height < 9f) yield break;
            max = floor.width * floor.height > 140f ? rng.Range(1, 5) : (rng.Chance(.6f) ? 1 : 0);
            for (var x = floor.xMin + 3f; x <= floor.xMax - 3f; x += 6f)
                for (var z = floor.yMin + 3f; z <= floor.yMax - 3f; z += 6f)
                    candidates.Add(new Vector2(x, z));
        }
        rng.Shuffle(candidates);
        var wall = FrontRoomsSurfaces.Room(RoomRule.Office, FrontRoomsSurfaces.Slot.Wall);
        var cove = FrontRoomsSurfaces.CoveBase;
        var placed = 0;
        foreach (var c in candidates)
        {
            if (placed >= max) break;
            var footprint = new Rect(c.x - size * .5f, c.y - size * .5f, size, size);
            if (!occ.Free(footprint)) continue;
            var committed = TryCommit(occ, clear, footprint, Expand(footprint, .45f), true);
            if (committed)
            {
                var column = b.Group(Root, "office column", new Vector3(c.x, 0f, c.y), Quaternion.identity);
                b.Block(column, "column drywall", new Vector3(0f, ceiling * .5f, 0f), new Vector3(size, ceiling, size), wall, true);
                b.Block(column, "column cove base", new Vector3(0f, .05f, 0f), new Vector3(size + .02f, .1f, size + .02f), cove, false);
                placed++;
            }
            yield return true;
        }
    }

    // ============================================================= wall units

    static IEnumerable<bool> PlaceWallUnits(FrontRoomsDressBuild b, Rect floor, float ceiling, Rng rng, Occupancy occ, Rect[] clear, List<WallSide> sides, Lattice lattice)
    {
        var area = floor.width * floor.height;
        var wishes = new List<string>();
        if (ceiling >= 2.6f && rng.Chance(.5f)) wishes.Add(Window);
        if (rng.Chance(area > 60f ? .7f : .3f)) wishes.Add(Vending);
        if (rng.Chance(.65f)) wishes.Add(Cooler);
        if (rng.Chance(area > 50f ? .6f : .25f)) wishes.Add(Copier);
        var filingRun = area > 40f ? rng.Range(2, 5) : rng.Range(0, 3);

        var sideIndex = 0;
        foreach (var asset in wishes)
        {
            if (!PlaceOnWall(b, asset, rng, occ, clear, sides, sideIndex, lattice, ceiling, out _)) sideIndex++;
            else sideIndex += rng.Range(0, 2);
            yield return true;
        }
        // Filing cabinets stand side by side in one run.
        if (filingRun > 0 && FrontRoomsKitLibrary.GetInfo(Filing) is FrontRoomsKitLibrary.Info filing)
        {
            var placedFirst = PlaceOnWall(b, Filing, rng, occ, clear, sides, sideIndex + 1, lattice, ceiling, out var first);
            yield return true;
            if (placedFirst)
            {
                var width = filing.Size.x + .01f;
                for (var i = 1; i < filingRun; i++)
                {
                    var c = first.centre + first.side.Along * width * i;
                    if (!TryWallAt(b, Filing, occ, clear, first.side, c, ceiling, filing)) break;
                    yield return true;
                }
            }
        }
    }

    struct WallSpot { public WallSide side; public Vector2 centre; }

    static bool PlaceOnWall(FrontRoomsDressBuild b, string asset, Rng rng, Occupancy occ, Rect[] clear, List<WallSide> sides, int startSide, Lattice lattice, float ceiling, out WallSpot spot)
    {
        spot = default;
        var info = FrontRoomsKitLibrary.GetInfo(asset);
        if (info == null) return false;
        var halfW = info.HalfFootprint.x;
        for (var s = 0; s < sides.Count; s++)
        {
            var side = sides[(startSide + s) % sides.Count];
            var length = side.Length;
            if (length < halfW * 2f + .4f) continue;
            var positions = new List<float>();
            if (asset == Window && lattice.on)
            {
                // Centre on a single cell's wall stretch so no perpendicular wall lands on it.
                var aAlong = Vector2.Dot(side.a - lattice.origin, side.Along);
                for (var k = 0; k < 8; k++)
                {
                    var t = MapCell * (k + .5f) - aAlong;
                    if (t > halfW + .1f && t < length - halfW - .1f) positions.Add(t);
                }
            }
            else
                for (var k = 0; k < 8; k++) positions.Add(rng.Range(halfW + .2f, length - halfW - .2f));
            rng.Shuffle(positions);
            foreach (var t in positions)
            {
                var basePoint = side.a + side.Along * t;
                if (TryWallAt(b, asset, occ, clear, side, basePoint, ceiling, info))
                {
                    spot = new WallSpot { side = side, centre = basePoint };
                    return true;
                }
            }
        }
        return false;
    }

    static bool TryWallAt(FrontRoomsDressBuild b, string asset, Occupancy occ, Rect[] clear, WallSide side, Vector2 basePoint, float ceiling, FrontRoomsKitLibrary.Info info)
    {
        var halfW = info.HalfFootprint.x;
        var depth = info.Depth;
        var isWindow = asset == Window;
        // Windows are set 2 cm into the wall face; everything else stands 3 cm off it.
        var centre = basePoint + side.inward * (isWindow ? depth * .5f - .02f : depth * .5f + .03f);
        var footprint = FootprintRect(centre, side.Along, side.inward, halfW, Mathf.Max(depth * .5f, .06f));
        var service = isWindow ? footprint : FootprintRect(centre + side.inward * (depth * .5f + .25f), side.Along, side.inward, halfW, .25f);
        if (!occ.Inside(footprint) || !occ.Free(isWindow ? footprint : Union(footprint, service))) return false;
        if (TouchesClear(Expand(footprint, isWindow ? .5f : .1f), clear)) return false;
        if (isWindow) occ.ReserveHard(footprint);
        else if (!TryCommit(occ, clear, footprint, service, true)) return false;
        // Spec: decor window sill at 0.90 m (lower only if the ceiling is low).
        var y = isWindow ? Mathf.Min(.90f, ceiling - info.Height - .25f) : 0f;
        b.Kit(Root, asset, new Vector3(centre.x, y, centre.y), side.yaw, !isWindow, null, piece => OccludeOutlets(piece, info));
        return true;
    }

    /// <summary>
    /// Outlets, stage 2 rule 1 (research/outlets/20_code.md §5.5): a wall plate behind a wall unit is
    /// not drawn. The unit's box comes from its sidecar bounds, which include rear cords and coils
    /// (the water cooler's condenser coil reaches the wall plane, the copier's cord 10 mm past it).
    /// Runs on the spawned unit (FrontRoomsDressBuild "then"), so stepped and one-call dressing agree.
    /// Uses no rng and creates nothing, so the layout is unchanged.
    /// </summary>
    static void OccludeOutlets(GameObject piece, FrontRoomsKitLibrary.Info info)
    {
        if (piece == null || FrontRoomsWallFixtures.Suppressed) return;
        var set = piece.GetComponentInParent<FrontRoomsWallFixtureSet>(true);
        if (set != null) set.AddOccluder(piece.transform, info.Min, info.Max);
    }

    /// <summary>
    /// Outlets, stage 2 rule 2 (research/outlets/20_code.md §5.5): every desk of a wall row gets a
    /// receptacle within 2 m, added on the wall behind it when the plan left none. The middle desk
    /// goes first, so one receptacle usually serves the row. Runs once the row's last object (its
    /// last panel post) exists, so every workstation is there. Uses no rng and creates nothing.
    /// </summary>
    static readonly Action<GameObject> PowerRowOf = post =>
    {
        if (post != null) PowerRow(post.transform.parent);
    };

    static void PowerRow(Transform row)
    {
        if (row == null || FrontRoomsWallFixtures.Suppressed) return;
        var set = row.GetComponentInParent<FrontRoomsWallFixtureSet>(true);
        if (set == null) return;
        var stations = new List<Transform>();
        foreach (Transform t in row) if (t.name == "workstation") stations.Add(t);
        // The row is centred on its own origin: the middle desk is the one nearest x = 0.
        stations.Sort((a, b) =>
        {
            var c = Mathf.Abs(a.localPosition.x).CompareTo(Mathf.Abs(b.localPosition.x));
            return c != 0 ? c : a.localPosition.x.CompareTo(b.localPosition.x);
        });
        foreach (var st in stations) FrontRoomsWallFixtures.EnsureReceptacleNear(set, st.TransformPoint(new Vector3(0f, 0f, .43f)));
    }

    // ================================================================== rows

    /// <summary>1-3 stations side by side with their back panels on a wall.</summary>
    static bool LaneClear(List<Rect> runs, Rect rect)
    {
        foreach (var r in runs) if (Expand(r, Aisle).Overlaps(rect)) return false;
        return true;
    }

    static IEnumerable<bool> PlaceWallRows(FrontRoomsDressBuild b, Rect floor, Rng rng, Occupancy occ, Rect[] clear, List<WallSide> sides, int maxRows, List<Rect> runs, uint chairs, List<RunInfo> placed)
    {
        var desk = FrontRoomsKitLibrary.GetInfo(Desk);
        if (desk == null) yield break;
        var stationW = Mathf.Max(1.5f, desk.Size.x) + PostWidth; // desk + one connector post
        var stationD = Mathf.Max(.75f, desk.Size.z) + .94f;
        var rows = 0;
        foreach (var side in sides)
        {
            if (rows >= maxRows) break;
            var fit = Mathf.FloorToInt((side.Length - 1.2f) / stationW);
            if (fit < 1) continue;
            var count = Mathf.Min(fit, rng.Range(1, 4));
            var span = count * stationW;
            for (var attempt = 0; attempt < 6; attempt++)
            {
                var t = rng.Range(.6f + span * .5f, side.Length - .6f - span * .5f);
                var mid = side.a + side.Along * t;
                var centre = mid + side.inward * stationD * .5f;
                var footprint = FootprintRect(centre, side.Along, side.inward, span * .5f + .05f, stationD * .5f);
                var aisle = FootprintRect(centre + side.inward * (stationD * .5f + .5f), side.Along, side.inward, span * .5f, .5f);
                if (!occ.Free(Union(footprint, aisle)) || TouchesClear(footprint, clear) || !LaneClear(runs, footprint)) continue;
                if (!TryCommit(occ, clear, footprint, aisle)) continue;
                runs.Add(footprint);
                placed.Add(new RunInfo { rect = footprint, pod = false, side = side, t0 = t - span * .5f, t1 = t + span * .5f, depth = stationD });
                var row = b.Group(Root, "cubicle row",
                    new Vector3(mid.x, 0f, mid.y) + new Vector3(side.inward.x, 0f, side.inward.y) * .045f,
                    Quaternion.Euler(0f, side.yaw, 0f));
                BuildRun(b, row, count, 1, stationW, stationD, rng, chairs, back: true);
                rows++;
                break;
            }
            yield return true;
        }
    }

    // ================================================================== pods

    static IEnumerable<bool> PlacePods(FrontRoomsDressBuild b, Rect floor, Rng rng, Occupancy occ, Rect[] clear, List<Rect> runs, uint chairs, List<RunInfo> infos)
    {
        var desk = FrontRoomsKitLibrary.GetInfo(Desk);
        if (desk == null) yield break;
        var stationW = Mathf.Max(1.5f, desk.Size.x) + PostWidth; // desk + one connector post
        var stationD = Mathf.Max(.75f, desk.Size.z) + .94f;
        // A planned cubicle farm (the reference office): pods in rows along the
        // room's long axis, separated by exact chase lanes, 1.05 m off the walls.
        var alongX = floor.width >= floor.height;
        var longLen = alongX ? floor.width : floor.height;
        var shortLen = alongX ? floor.height : floor.width;
        var rows = shortLen >= 2 * stationD + 2.1f + Aisle ? 2 : 1;
        var cols = longLen >= 2 * stationW + 2.1f ? 2 : 1;
        var podLong = cols * stationW + PostWidth;
        var podShort = rows * stationD + .07f;
        var nLong = Mathf.Max(0, Mathf.FloorToInt((longLen - 2.1f + Aisle) / (podLong + Aisle)));
        var nShort = Mathf.Max(0, Mathf.FloorToInt((shortLen - 2.1f + Aisle) / (podShort + Aisle)));
        var placed = 0;
        if (nLong > 0 && nShort > 0)
        {
            var spanLong = nLong * podLong + (nLong - 1) * Aisle;
            var spanShort = nShort * podShort + (nShort - 1) * Aisle;
            var startLong = (longLen - spanLong) * .5f;
            var startShort = (shortLen - spanShort) * .5f;
            for (var i = 0; i < nLong; i++)
                for (var j = 0; j < nShort; j++)
                {
                    if (rng.Chance(.08f)) continue; // an emptied bay, as in a half-vacated floor
                    var a0 = startLong + i * (podLong + Aisle);
                    var b0 = startShort + j * (podShort + Aisle);
                    // Try the full pod, then a single-column pod in the same bay.
                    for (var variant = 0; variant < 2; variant++)
                    {
                        var c = variant == 0 ? cols : 1;
                        var pl = c * stationW + PostWidth;
                        var la = a0 + (podLong - pl) * .5f;
                        var rect = alongX ? new Rect(floor.xMin + la, floor.yMin + b0, pl, podShort)
                                          : new Rect(floor.xMin + b0, floor.yMin + la, podShort, pl);
                        var halo = Expand(rect, Aisle * .5f);
                        if (!occ.Free(rect) || !occ.FreeOfProps(halo) || !LaneClear(runs, rect)) continue;
                        if (!TryCommit(occ, clear, rect, halo)) continue;
                        runs.Add(rect);
                        infos.Add(new RunInfo { rect = rect, pod = true, alongX = alongX, rows = rows, depth = stationD });
                        var pod = b.Group(Root, "cubicle pod", new Vector3(rect.center.x, 0f, rect.center.y), Quaternion.Euler(0f, alongX ? 0f : 90f, 0f));
                        BuildRun(b, pod, c, rows, stationW, stationD, rng, chairs, back: false, tall: rng.Chance(.15f) && FrontRoomsKitLibrary.Has(PanelTall));
                        placed++;
                        break;
                    }
                    yield return true;
                }
        }
        if (placed > 0) yield break;
        // Odd-shaped rooms: fall back to scattered pods.
        for (var tries = 0; tries < 40 && placed < 4; tries++)
        {
            var c = rng.Range(1, 3);
            var r = rng.Chance(.7f) ? 2 : 1;
            var ax = floor.width >= floor.height ? rng.Chance(.75f) : rng.Chance(.25f);
            var pw = c * stationW + PostWidth;
            var pd = r * stationD + .07f;
            var w = ax ? pw : pd;
            var d = ax ? pd : pw;
            var xMin = floor.xMin + 1.05f; var xMax = floor.xMax - 1.05f - w;
            var zMin = floor.yMin + 1.05f; var zMax = floor.yMax - 1.05f - d;
            if (xMax < xMin || zMax < zMin) continue;
            var rect = new Rect(Snap(rng.Range(xMin, xMax)), Snap(rng.Range(zMin, zMax)), w, d);
            var halo = Expand(rect, Aisle * .5f);
            if (!occ.Free(rect) || !occ.FreeOfProps(halo) || !LaneClear(runs, rect)) continue;
            var committed = TryCommit(occ, clear, rect, halo);
            if (committed)
            {
                runs.Add(rect);
                infos.Add(new RunInfo { rect = rect, pod = true, alongX = ax, rows = r, depth = stationD });
                var pod = b.Group(Root, "cubicle pod", new Vector3(rect.center.x, 0f, rect.center.y), Quaternion.Euler(0f, ax ? 0f : 90f, 0f));
                BuildRun(b, pod, c, r, stationW, stationD, rng, chairs, back: false, tall: rng.Chance(.15f) && FrontRoomsKitLibrary.Has(PanelTall));
                placed++;
            }
            yield return true;
        }
    }

    /// <summary>
    /// cols stations wide, rows deep (2 = back to back over a shared spine).
    /// Local frame: x along the stations, z across; row 0 faces +Z. With
    /// back = true the spine sits at z = 0 (a wall row), otherwise the run is
    /// centred on the origin.
    /// </summary>
    static void BuildRun(FrontRoomsDressBuild b, int run, int cols, int rows, float stationW, float stationD, Rng rng, uint chairs, bool back, bool tall = false)
    {
        var halfW = cols * stationW * .5f;
        var spine = back ? 0f : (rows == 2 ? 0f : -stationD * .5f);
        var panel = FrontRoomsKitLibrary.GetInfo(PanelShort);
        var endDepth = panel != null ? panel.Size.x : .762f;
        for (var r = 0; r < rows; r++)
        {
            var facing = r == 0 ? 1f : -1f;
            for (var c = 0; c < cols; c++)
            {
                var station = b.Group(run, "workstation", new Vector3(-halfW + stationW * (c + .5f), 0f, spine), Quaternion.Euler(0f, facing > 0 ? 0f : 180f, 0f));
                BuildStation(b, station, stationW, rng, chairs);
            }
            // Side panels the depth of the desk, at each end and between stations.
            var z = spine + facing * (endDepth * .5f + .035f);
            for (var c = 0; c <= cols; c++)
                b.Kit(run, PanelShort, new Vector3(-halfW + stationW * c, 0f, z), 90f, true, c == 0 || c == cols ? "end panel" : "divider panel");
        }
        // Spine panels between the posts; tall pods block the Relay's sight. One spine panel per pod
        // carries the pod's power (Kit_CubiclePanel_Powered, same bounds and collider, once it is built).
        var powered = !back && !tall && FrontRoomsWallFixtures.KitExists(FrontRoomsWallFixtures.PoweredPanelKit);
        for (var c = 0; c < cols; c++)
            b.Kit(run, tall ? PanelTall : powered && c == 0 ? FrontRoomsWallFixtures.PoweredPanelKit : Panel,
                new Vector3(-halfW + stationW * (c + .5f), 0f, spine), 0f, true, "spine panel");
        // Outlets run on the last post, when the whole run exists: a wall row gets its desks powered
        // (stage 2, rule 2), a pod its one base feed at the powered end.
        for (var c = 0; c <= cols; c++)
            b.Kit(run, tall ? PostTall : Post, new Vector3(-halfW + stationW * c, 0f, spine), 0f, false, "panel post",
                c < cols ? null : back ? PowerRowOf : PodFeedsOf(halfW, spine));
    }

    public const string FloorFeed = "Kit_FloorBoxTombstone";

    static Action<GameObject> PodFeedsOf(float halfW, float spine) => post =>
    {
        if (post != null) AddPodFeeds(post.transform.parent, halfW, spine);
    };

    /// <summary>
    /// The pod's one base feed (research/outlets/10_spec.md §2.10, fix pass 2026-10-14): a 1990
    /// system-furniture pod takes its power at one point, a floor box at the end of the
    /// spine that carries the powered panel (Kit_CubiclePanel_Powered, column 0), from
    /// where the panels' base raceway runs it to every station. The tombstone sits on the
    /// spine line 0.05 m outside the end post, its receptacle toward the panel, so it
    /// reads as feeding it (a flex whip into the panel base is a later P3 kit).
    /// Render-only and 67 mm tall: it goes on the chunk's (or stream room's)
    /// FrontRoomsWallFixtureSet; with no set (the look-dev hall) it spawns without
    /// colliders. Uses no rng, so the layout is unchanged.
    /// </summary>
    static void AddPodFeeds(Transform run, float halfW, float spine)
    {
        const float clear = .05f, boxHalfDepth = .038f;
        const int end = -1;   // the powered spine panel is column 0, at -halfW
        if (run == null || FrontRoomsWallFixtures.Suppressed) return;   // tools and tests: no outlet layer at all
        var set = run.GetComponentInParent<FrontRoomsWallFixtureSet>(true);   // inactive too: a stream variant is dressed while hidden
        var local = new Vector3(end * (halfW + PostWidth * .5f + clear + boxHalfDepth), 0f, spine);
        if (set != null) set.AddExtra(FrontRoomsWallFixtures.FixtureKit.FloorBox, run, local, new Vector3(-end, 0f, 0f));
        else if (FrontRoomsWallFixtures.KitExists(FloorFeed))
            FrontRoomsKitLibrary.Spawn(FloorFeed, run, local, 90f, null, false, "pod floor feed");
    }

    /// <summary>
    /// The CRT's screen-ad surface (FrontRoomsScreenVideo, SCREEN_ADS.md), put on
    /// each monitor right after it is spawned, as main's one-call code did. As a
    /// desk screen: in the maze, on a floor with a station, it shows a still frame
    /// instead of the ad (tutorial V4, FrontRoomsDeskStill).
    /// </summary>
    static readonly Action<GameObject> AttachScreen = monitor => FrontRoomsScreenVideo.AttachDesk(monitor);

    /// <summary>One desk in station space: back panel at z = 0, user side +Z.</summary>
    static void BuildStation(FrontRoomsDressBuild b, int station, float stationW, Rng rng, uint chairs)
    {
        var desk = FrontRoomsKitLibrary.GetInfo(Desk);
        var deskDepth = desk != null ? desk.Size.z : .762f;
        var deskZ = deskDepth * .5f + .045f;
        b.Kit(station, Desk, new Vector3(0f, 0f, deskZ), 0f);
        var top = .74f;
        if (desk != null && desk.TrySupport("top", out var topCentre, out _)) top = topCentre.y;
        var side = rng.Chance(.5f) ? -1f : 1f;
        if (!rng.Chance(.12f))
        {
            // Monitor toward the back corner, keyboard and mouse in front of it.
            var monitorX = side * stationW * .16f;
            var onCase = rng.Chance(.5f) && FrontRoomsKitLibrary.Has(PC);
            var monitorY = top;
            if (onCase)
            {
                b.Kit(station, PC, new Vector3(monitorX, top, deskZ - .1f), rng.Range(-3f, 3f));
                var pc = FrontRoomsKitLibrary.GetInfo(PC);
                monitorY += pc != null && pc.TrySupport("top", out var pcCentre, out _) ? pcCentre.y : .13f;
            }
            b.Kit(station, Monitor, new Vector3(monitorX, monitorY, deskZ - .1f), rng.Range(-9f, 9f), true, null, AttachScreen);
            b.Kit(station, Keyboard, new Vector3(monitorX + rng.Range(-.04f, .04f), top, deskZ + .2f), rng.Range(-6f, 6f), false);
            b.Kit(station, Mouse, new Vector3(monitorX + .3f, top, deskZ + .22f), rng.Range(-30f, 30f), false);
            if (rng.Chance(.6f)) b.Kit(station, Paper, new Vector3(-side * stationW * .3f, top, deskZ + rng.Range(-.12f, .12f)), rng.Range(-25f, 25f), false);
            if (rng.Chance(.45f)) b.Kit(station, Phone, new Vector3(-side * stationW * .1f, top, deskZ - .18f), rng.Range(-20f, 20f), false);
            if (rng.Chance(.35f)) b.Kit(station, Binders, new Vector3(-side * stationW * .38f, top, deskZ - .24f), rng.Range(-5f, 5f), false);
        }
        // The chair and the bin draw what they always drew, in the same order (the chair's push, x and turn, then the bin's turn),
        // so every later piece in the room is where it was; where they stand is worked out after the draws (the clip round,
        // 12-19): the bin in the knee clear of the desk's parts (KneeBin), the chair out of the pedestal, the legs and the bin
        // (ChairPush). Nodes are made in the same order: the chair, then the bin.
        var hasChair = rng.Chance(.85f);
        var push = 0f;
        var chairX = 0f;
        var chairYaw = 0f;
        if (hasChair)
        {
            push = rng.Range(.15f, .55f);
            chairX = rng.Range(-.25f, .25f);
            chairYaw = 180f + rng.Range(-50f, 50f);
        }
        var hasBin = rng.Chance(.5f);
        var binYaw = hasBin ? rng.Range(0f, 360f) : 0f;
        var binX = 0f;
        var binZ = 0f;
        var binHalfX = 0f;
        var binHalfZ = 0f;
        if (hasBin) KneeBin(side, binYaw, out binX, out binZ, out binHalfX, out binHalfZ);
        if (hasChair)
        {
            // Chairs are left where people stood up: pushed out, turned.
            var chair = ChairFor(chairs, station);
            var chairZ = deskZ + deskDepth * .5f + ChairPush(chair, push, chairX, chairYaw, deskDepth * .5f, hasBin, binX, binZ, binHalfX, binHalfZ);
            b.Kit(station, chair, new Vector3(chairX, 0f, chairZ), chairYaw);
        }
        if (hasBin) b.Kit(station, Bin, new Vector3(binX, 0f, deskZ + binZ), binYaw);
    }

    // Kit_OfficeDesk round its knee, desk-local (front +z; office_desk.py, Blender X -> -x, Y -> -z, Z -> y): the pedestal's inner
    // side (x -0.302) and the open-end legs' inner face (x 0.692), the modesty panel's front (z -0.325, from 0.33 m up); the
    // pedestal's front with its drawer pulls and lock (z 0.357; x -0.682 .. -0.302, its legs and foot rail out to x -0.732); the
    // open-end legs and foot rail (x 0.692 .. 0.732, front z 0.351); the front apron over the knee (x -0.298 .. 0.692, front face
    // z 0.3395, underside 0.6655 m).
    const float KneeInnerX = -.302f, KneeOuterX = .692f, KneeBackZ = -.325f;
    const float PedestalEndX = -.732f, PedestalFrontZ = .357f, OpenLegsEndX = .732f, OpenLegsFrontZ = .351f;
    const float ApronStartX = -.298f, ApronFrontZ = .3395f;
    // What a bin or a chair keeps from those parts and from each other (m).
    const float KneeGap = .01f;
    // The bin's depth before the clip round (desk-local z); it stays there unless its back would meet the modesty panel.
    const float BinKneeZ = -.12f;
    // Kit_TaskChair_Armed's arm pads (task_chair_armed.py: x 0.232 .. 0.304 a side, z -0.14 .. 0.13, top 0.666 m), the one part
    // of a station chair over the apron's 0.6655 m underside that could pass under it. Every chair's backrest stays in front of
    // the desk's front edge at the turns drawn (180 +- 50 deg, 0.15 m or more out), and the seat and base are under the apron.
    const float ArmPadX = .304f, ArmPadBackZ = -.14f, ArmPadFrontZ = .13f;

    /// <summary>
    /// The bin in the knee space, where a 1990 wastebasket stands (clip round, 12-19: on the pedestal side it stood inside the
    /// pedestal, on the open side through the open-end legs, their foot rail and, turned, the divider panel): its footprint at its
    /// turn (the kit's bounds) KneeGap off the pedestal's inner side (side -1) or off the open-end legs' inner face (side +1), at
    /// its old depth, or further forward when its back would come within KneeGap of the modesty panel. Out: the desk-local pivot
    /// (x, z) and the footprint's half extents at that turn.
    /// </summary>
    static void KneeBin(float side, float yaw, out float x, out float z, out float halfX, out float halfZ)
    {
        var info = FrontRoomsKitLibrary.GetInfo(Bin);
        var ax = info != null ? Mathf.Max(-info.Min.x, info.Max.x) : .1802f;
        var az = info != null ? Mathf.Max(-info.Min.z, info.Max.z) : .1302f;
        var r = yaw * Mathf.Deg2Rad;
        var c = Mathf.Abs(Mathf.Cos(r));
        var s = Mathf.Abs(Mathf.Sin(r));
        halfX = ax * c + az * s;
        halfZ = ax * s + az * c;
        x = side < 0f ? KneeInnerX + KneeGap + halfX : KneeOuterX - KneeGap - halfX;
        z = Mathf.Max(BinKneeZ, KneeBackZ + KneeGap + halfZ);
    }

    /// <summary>
    /// How far past the desk's front edge (m) a chair stands (clip round, 12-19): the push it drew, unless its footprint at its turn
    /// (the kit's bounds) would then reach into the pedestal (the drawer fronts, the legs at its end), the open-end legs or the bin
    /// in the knee, or an armed chair's arm pads would pass under the front apron. Then the drawn push is mapped from 0.15 .. 0.55
    /// onto the pushes that clear (from the least one, KneeGap off, to 0.55), so such chairs keep their spread and none stands
    /// further out than before. Where nothing is in the way it still tucks into the open knee, under the apron.
    /// </summary>
    static float ChairPush(string chair, float push, float x, float yaw, float front, bool hasBin, float binX, float binZ, float binHalfX, float binHalfZ)
    {
        var info = FrontRoomsKitLibrary.GetInfo(chair);
        if (info == null) return push;
        var r = yaw * Mathf.Deg2Rad;
        var cos = Mathf.Cos(r);
        var sin = Mathf.Sin(r);
        var lo = info.Min;
        var hi = info.Max;
        var need = Mathf.Max(Need(lo.x, hi.x, lo.z, hi.z, cos, sin, x, PedestalEndX, KneeInnerX, PedestalFrontZ),
            Need(lo.x, hi.x, lo.z, hi.z, cos, sin, x, KneeOuterX, OpenLegsEndX, OpenLegsFrontZ));
        if (hasBin) need = Mathf.Max(need, Need(lo.x, hi.x, lo.z, hi.z, cos, sin, x, binX - binHalfX, binX + binHalfX, binZ + binHalfZ));
        if (chair == ChairArmed)
            need = Mathf.Max(need, Need(-ArmPadX, ArmPadX, ArmPadBackZ, ArmPadFrontZ, cos, sin, x, ApronStartX, KneeOuterX, ApronFrontZ));
        need -= front;
        if (need <= .15f) return push;
        var far = Mathf.Max(.55f, need);
        return need + (push - .15f) * (far - need) / .4f;
    }

    /// <summary>
    /// The desk-local z a pivot at x needs for the box [bx0, bx1] x [bz0, bz1] round it, turned (cos, sin of its yaw), to keep KneeGap
    /// from a part spanning x0 .. x1 whose front is at z front (its span widened by KneeGap, so the gap holds on every side);
    /// -infinity when the box cannot reach that span.
    /// </summary>
    static float Need(float bx0, float bx1, float bz0, float bz1, float cos, float sin, float x, float x0, float x1, float front)
    {
        return front + KneeGap - LowestZ(bx0, bx1, bz0, bz1, cos, sin, x0 - KneeGap - x, x1 + KneeGap - x);
    }

    /// <summary>
    /// The lowest z (from the pivot) of the box [x0, x1] x [z0, z1] turned as Quaternion.Euler(0, yaw, 0) turns it (cos, sin of the
    /// yaw), over the part of it whose x (from the pivot) lies in [a, b]; +infinity when no part does. The box is convex, so that
    /// lowest point is a corner inside [a, b] or a point where an edge crosses x = a or x = b.
    /// </summary>
    static float LowestZ(float x0, float x1, float z0, float z1, float cos, float sin, float a, float b)
    {
        var low = float.PositiveInfinity;
        for (var k = 0; k < 4; k++)
        {
            var n = (k + 1) & 3;
            var kx = k == 1 || k == 2 ? x1 : x0;
            var kz = k >= 2 ? z1 : z0;
            var nx = n == 1 || n == 2 ? x1 : x0;
            var nz = n >= 2 ? z1 : z0;
            var px = kx * cos + kz * sin;
            var pz = kz * cos - kx * sin;
            var qx = nx * cos + nz * sin;
            var qz = nz * cos - nx * sin;
            if (px >= a && px <= b) low = Mathf.Min(low, pz);
            if ((px - a) * (qx - a) < 0f) low = Mathf.Min(low, pz + (qz - pz) * (a - px) / (qx - px));
            if ((px - b) * (qx - b) < 0f) low = Mathf.Min(low, pz + (qz - pz) * (b - px) / (qx - px));
        }
        return low;
    }

    // ===================================================== records and screens
    // OFFICE-PORT (game visual line, 2026-11-12): the port audit's item 2 (research/structures_assets/60_build.md PA.4 / PA.5),
    // Red 2026-11-12 18:18:31, item 1 of this line's chat: every visual upgrade of the last two days into the game. Scene 4's
    // P16 records kits (research/structures_assets/60_build.md G3-a2: SP3's file mezzanine) and P17's freestanding screens
    // (G3-b: SP4's F3 field) where a 1990 office keeps them. Planned after everything else, from streams of their own.

    /// <summary>OFFICE-PORT: a pod or wall row as the records stage reads it.</summary>
    struct RunInfo
    {
        public Rect rect;
        public bool pod;
        public bool alongX;     // a pod's spine along x (else along z)
        public int rows;        // a pod's rows (2: back to back over its spine)
        public float depth;     // a station's depth (desk and chair zone)
        public WallSide side;   // a wall row's wall
        public float t0, t1;    // a wall row's span along that wall (metres from side.a)
    }

    const int RecordsSeed = 0x2F1A5C3;
    const float RecordWallGap = .03f;     // off the wall face, as the wall units stand
    const float RecordJoint = .004f;      // between the units of a run
    const float RecordStep = .1f;         // the scan along a wall
    const float OpenDrawerAisle = .75f;   // what the one open drawer may leave of an aisle (a person passes it sideways)
    const float ScreenToe = .04f;         // a screen's feet off the pod or row it stands at
    public const string Carton = "Kit_RecordsCarton";                // one NARA cubic-foot carton, lid on (220 tris, no collider)
    public const string CartonLidOff = "Kit_RecordsCarton_LidOff";   // its lid set down beside it, files inside

    /// <summary>
    /// A file run, carton stacks, a stack of chairs and freestanding screens, in that order. A file run is laterals (4-drawer,
    /// some 5-drawer, a 2-drawer counter at an end, one drawer out a room at most) where 0.49 m of wall depth plus an aisle is
    /// free, else open-shelf end-tab files (0.34 m; a gappy one in four, never two together, as scene 4's K3 lays them) where
    /// the ceiling clears them by 0.35 m. Each side has a stream of its own, so one side's run never moves another's.
    /// </summary>
    static IEnumerable<bool> PlaceRecords(FrontRoomsDressBuild b, Rect floor, float ceiling, int seed, Occupancy occ, Rect[] clear, List<WallSide> sides, List<RunInfo> placed, uint chairs)
    {
        var rng = new Rng(seed ^ RecordsSeed);
        var lateral = FrontRoomsKitLibrary.GetInfo(LateralFile4);
        var shelf = FrontRoomsKitLibrary.GetInfo(OpenShelf);
        var order = new List<int>();
        for (var k = 0; k < sides.Count; k++) order.Add(k);
        rng.Shuffle(order);
        var area = floor.width * floor.height;
        var maxRuns = area > 100f ? 4 : area > 40f ? 3 : 2;
        var runCount = 0;
        var drawerOut = false;
        for (var n = 0; n < order.Count && runCount < maxRuns; n++)
        {
            var k = order[n];
            var side = sides[k];
            var srng = new Rng(seed ^ RecordsSeed ^ (k + 1) * 7919);
            if (!srng.Chance(.8f)) { yield return true; continue; }
            var preferShelf = srng.Chance(.4f);
            var lateralCap = srng.Range(2, 6);
            var shelfCap = srng.Range(3, 9);
            var built = 0;
            for (var f = 0; f < 2 && built == 0; f++)
            {
                var useShelf = (f == 0) == preferShelf;
                var info = useShelf ? shelf : lateral;
                if (info == null || ceiling < info.Height + (useShelf ? .35f : .3f)) continue;
                var w = info.HalfFootprint.x * 2f;
                var d = info.Depth;
                // The longest run the side holds: from the first spot of every free stretch, as many units as fit in a row.
                var bestT = -1f;
                var bestCount = 0;
                var length = side.Length;
                var wasFit = false;
                for (var t = .02f; t <= length - w - .02f; t += RecordStep)
                {
                    var fit = RecordFits(occ, clear, side, t, w, d, MinAisle);
                    if (fit && !wasFit)
                    {
                        var count = 1;
                        var cap = useShelf ? shelfCap : lateralCap;
                        while (count < cap && t + (count + 1) * (w + RecordJoint) - RecordJoint <= length - .02f
                               && RecordFits(occ, clear, side, t + count * (w + RecordJoint), w, d, MinAisle)) count++;
                        if (count > bestCount || (count == bestCount && srng.Chance(.5f))) { bestCount = count; bestT = t; }
                    }
                    wasFit = fit;
                }
                yield return true;
                if (bestCount < 2) continue;
                // A run of laterals ends in a 2-drawer counter now and then and holds the room's one open drawer.
                var openAt = !useShelf && !drawerOut && srng.Chance(.5f) ? srng.Range(0, bestCount) : -1;
                var counterEnd = !useShelf && srng.Chance(.25f);
                var lastGappy = false;
                var runStart = bestT;
                var runEnd = bestT;
                for (var i = 0; i < bestCount; i++)
                {
                    var t = bestT + i * (w + RecordJoint);
                    string asset;
                    if (useShelf)
                    {
                        var gappy = !lastGappy && i > 0 && srng.Chance(.25f) && FrontRoomsKitLibrary.Has(OpenShelfGappy);
                        asset = gappy ? OpenShelfGappy : OpenShelf;
                        lastGappy = gappy;
                    }
                    else if (counterEnd && i == bestCount - 1 && FrontRoomsKitLibrary.Has(LateralFile2)) asset = LateralFile2;
                    else asset = srng.Chance(.25f) && FrontRoomsKitLibrary.Has(LateralFile5) ? LateralFile5 : LateralFile4;
                    var open = i == openAt && FrontRoomsKitLibrary.Has(LateralFile4Open);
                    if (!PlaceRecord(b, occ, clear, side, t, w, d, asset, open)) break;
                    if (open) drawerOut = true;
                    else TopCartons(b, srng, side, t, w, d, asset, ceiling);
                    runEnd = t + w;
                    built++;
                    yield return true;
                }
                if (built == 0) continue;
                runCount++;
                // Cartons wait at the run's open end for the archive (boxes end out, the printed end to the room).
                if (srng.Chance(.7f))
                {
                    var cartons = srng.Chance(.4f) ? CartonStack5 : srng.Chance(.5f) ? CartonStack3 : CartonSagging;
                    var turn = srng.Range(-6f, 6f);
                    var atEnd = srng.Chance(.5f);
                    if (!PlaceCartons(b, occ, clear, side, atEnd ? runEnd : runStart, atEnd, cartons, turn))
                        PlaceCartons(b, occ, clear, side, atEnd ? runStart : runEnd, !atEnd, cartons, turn);
                    yield return true;
                }
            }
        }

        // A stack of stack chairs in a free corner (the meeting room's, put away), the room's chair colour.
        var crng = new Rng(seed ^ RecordsSeed ^ 0x51AC);
        if (crng.Chance(.6f) && FrontRoomsKitLibrary.GetInfo(StackChairs) is FrontRoomsKitLibrary.Info stack)
        {
            const uint navyShare = 1288490189u;   // ChairFor's: the room's chair lot
            var asset = chairs < navyShare ? StackChairs : StackChairs + "_Charcoal";
            if (crng.Chance(.12f)) asset = StackChairs + "_Teal";
            if (!FrontRoomsKitLibrary.Has(asset)) asset = StackChairs;
            var start = crng.Range(0, sides.Count);
            for (var s = 0; s < sides.Count; s++)
            {
                var side = sides[(start + s) % sides.Count];
                var w = stack.HalfFootprint.x * 2f;
                var d = stack.Depth;
                // Its back to this wall, its side at the corner where the wall starts (or ends).
                var t = crng.Chance(.5f) ? .06f : side.Length - w - .06f;
                if (RecordFits(occ, clear, side, t, w, d, MinAisle) && PlaceRecord(b, occ, clear, side, t, w, d, asset, false, crng.Range(-8f, 8f)))
                    break;
            }
            yield return true;
        }

        // Freestanding screens: across a pod's end (one row's half), or a wing at a wall row's end, where the aisle beyond
        // the screen keeps MinAisle. Two a room, three in a large one.
        var low = FrontRoomsKitLibrary.GetInfo(ScreenLow);
        if (low != null)
        {
            var maxScreens = floor.width * floor.height > 100f ? 3 : 2;
            var screens = 0;
            var prng = new Rng(seed ^ RecordsSeed ^ 0x5C2E);
            var list = new List<int>();
            for (var i = 0; i < placed.Count; i++) list.Add(i);
            prng.Shuffle(list);
            foreach (var i in list)
            {
                if (screens >= maxScreens) break;
                var run = placed[i];
                var firstEnd = prng.Chance(.5f) ? 0 : 1;
                for (var e = 0; e < 2 && screens < maxScreens; e++)
                {
                    if (!prng.Chance(.65f)) continue;
                    var asset = prng.Chance(.3f) && FrontRoomsKitLibrary.Has(ScreenMid) ? ScreenMid : ScreenLow;
                    var info = FrontRoomsKitLibrary.GetInfo(asset) ?? low;
                    var end = (firstEnd + e) % 2;
                    var half = prng.Chance(.5f) ? 0 : 1;
                    var ok = run.pod ? PodEndScreen(b, occ, clear, run, end, half, asset, info) : RowWingScreen(b, occ, clear, run, end, asset, info);
                    if (ok) screens++;
                    yield return true;
                }
            }
        }
    }

    /// <summary>A record unit's footprint against a wall: its back <see cref="RecordWallGap"/> off the wall face, starting t
    /// metres along the side (from side.a), w wide, d deep.</summary>
    static Rect RecordRect(WallSide side, float t, float w, float d, out Vector2 centre)
    {
        centre = side.a + side.Along * (t + w * .5f) + side.inward * (RecordWallGap + d * .5f);
        return FootprintRect(centre, side.Along, side.inward, w * .5f, d * .5f);
    }

    /// <summary>The walk in front of a unit (d deep at the wall): <paramref name="aisle"/> deep, a little narrower than the unit.</summary>
    static Rect FrontBand(WallSide side, Vector2 centre, float w, float d, float aisle, float from = 0f)
    {
        var c = centre + side.inward * (d * .5f + from + (aisle - from) * .5f);
        return FootprintRect(c, side.Along, side.inward, Mathf.Max(.05f, w * .5f - .05f), Mathf.Max(.005f, (aisle - from) * .5f - .005f));
    }

    /// <summary>A unit fits at t: free floor (props exact, hard reservations by cell), clear of every keepClear strip by 0.1 m,
    /// and an aisle of <paramref name="aisle"/> in front of it inside the floor with no prop in it.</summary>
    static bool RecordFits(Occupancy occ, Rect[] clear, WallSide side, float t, float w, float d, float aisle)
    {
        var fp = RecordRect(side, t, w, d, out var centre);
        if (!occ.FreeForLate(fp) || TouchesClear(Expand(fp, .1f), clear)) return false;
        var band = FrontBand(side, centre, w, d, aisle);
        return occ.Inside(band) && !occ.HitsProp(band, .01f);
    }

    /// <summary>Commit and spawn one unit of a run (its aisle stays unbuilt); with <paramref name="open"/> the lateral's second
    /// drawer is out, if what it leaves of the aisle is still <see cref="OpenDrawerAisle"/>.</summary>
    static bool PlaceRecord(FrontRoomsDressBuild b, Occupancy occ, Rect[] clear, WallSide side, float t, float w, float d, string asset, bool open, float turn = 0f)
    {
        var fp = RecordRect(side, t, w, d, out var centre);
        if (!occ.FreeForLate(fp) || TouchesClear(Expand(fp, .1f), clear)) return false;
        Rect? drawer = null;
        if (open && FrontRoomsKitLibrary.GetInfo(LateralFile4Open) is FrontRoomsKitLibrary.Info openInfo)
        {
            // The drawer's reach beyond the closed body (the open kit's bounds share the closed one's back and origin).
            var reach = openInfo.Max.z - FrontRoomsKitLibrary.GetInfo(LateralFile4).Max.z;
            var dc = centre + side.inward * (d * .5f + reach * .5f);
            var dr = FootprintRect(dc, side.Along, side.inward, w * .5f - .02f, reach * .5f);
            var left = FrontBand(side, centre, w, d, reach + OpenDrawerAisle, reach);
            if (occ.Inside(left) && !occ.HitsProp(left, .01f) && !occ.HitsProp(dr, .005f) && !TouchesClear(dr, clear)) drawer = dr;
        }
        var band = FrontBand(side, centre, w, d, MinAisle, Cell);
        if (!TryCommit(occ, clear, fp, band, true)) return false;
        if (drawer.HasValue)
        {
            occ.TakeProp(drawer.Value);
            // What the drawer leaves of the aisle stays free of every later piece too (its full width and 30 mm, a turned stack's corner).
            var from = FrontRoomsKitLibrary.GetInfo(LateralFile4Open).Max.z - FrontRoomsKitLibrary.GetInfo(LateralFile4).Max.z;
            if (occ.KeepsDrawerAisle) occ.KeepLate(FootprintRect(centre + side.inward * (d * .5f + from + (OpenDrawerAisle + .03f) * .5f), side.Along, side.inward, w * .5f + .03f, (OpenDrawerAisle + .03f) * .5f));
        }
        var kit = drawer.HasValue ? LateralFile4Open : asset;
        var info = FrontRoomsKitLibrary.GetInfo(kit);
        // The footprint is centred on the planned rect; the kit's origin sits off its footprint's centre by the sidecar's
        // footprintCentre (the stack of chairs: 75 mm toward its back), in the kit's frame (x along the wall, z into the room).
        // The open drawer's kit stands where its closed twin would.
        var own = FrontRoomsKitLibrary.GetInfo(asset);
        var off = own != null && own.footprintCentre != null && own.footprintCentre.Length >= 2 ? new Vector2(own.footprintCentre[0], own.footprintCentre[1]) : Vector2.zero;
        var origin = centre - side.Along * off.x - side.inward * off.y;
        b.Kit(Root, kit, new Vector3(origin.x, 0f, origin.y), side.yaw + turn, true, null, piece => OccludeOutlets(piece, info));
        return true;
    }

    /// <summary>
    /// Cartons waiting on top of a unit, as files rooms keep them: on a lateral (one or two, or on a 2-drawer counter a box
    /// with its lid off), on an open-shelf file one carton long side out (its 0.39 m along the 0.31 m deep top) where the
    /// ceiling clears it by 0.25 m. Render only, no collider; nothing on the floor changes.
    /// </summary>
    static void TopCartons(FrontRoomsDressBuild b, Rng rng, WallSide side, float t, float w, float d, string asset, float ceiling)
    {
        var info = FrontRoomsKitLibrary.GetInfo(asset);
        if (info == null) return;
        var shelfUnit = asset == OpenShelf || asset == OpenShelfGappy;
        var counter = asset == LateralFile2;
        var roll = rng.Next();
        var u0 = rng.Range(-.24f, .24f);
        var turn0 = rng.Range(-9f, 9f);
        var u1 = rng.Range(-.24f, .24f);
        var turn1 = rng.Range(-9f, 9f);
        var top = info.Height;
        if (shelfUnit && info.TrySupport("top", out var topCentre, out _)) top = topCentre.y;
        var centre = side.a + side.Along * (t + w * .5f) + side.inward * (RecordWallGap + d * .5f);
        if (shelfUnit)
        {
            if (roll >= .22f || ceiling < top + .26f + .25f || !FrontRoomsKitLibrary.Has(Carton)) return;
            var p = centre + side.Along * (u0 * .8f);
            b.Kit(Root, Carton, new Vector3(p.x, top, p.y), side.yaw + 90f + turn0 * .5f, false, null);
            return;
        }
        if (counter && roll < .4f && FrontRoomsKitLibrary.Has(CartonLidOff))
        {
            // The lid lies at the box's +x: keep the pair on the top (0.69 m of 0.91).
            var p = centre + side.Along * (Mathf.Clamp(u0, -.12f, .0f) - .19f) - side.inward * .02f;
            b.Kit(Root, CartonLidOff, new Vector3(p.x, top, p.y), side.yaw + turn0 * .4f, false, null);
            return;
        }
        if (roll >= .38f || !FrontRoomsKitLibrary.Has(Carton)) return;
        var two = roll < .1f;
        var a = two ? -.2f + u0 * .1f : u0;
        var pa = centre + side.Along * a - side.inward * .02f;
        b.Kit(Root, Carton, new Vector3(pa.x, top, pa.y), side.yaw + turn0, false, null);
        if (two)
        {
            var pb = centre + side.Along * (.22f + u1 * .08f) - side.inward * .02f;
            b.Kit(Root, Carton, new Vector3(pb.x, top, pb.y), side.yaw + turn1, false, null);
        }
    }

    /// <summary>A carton stack beside a run: past its end (<paramref name="after"/>) or before its start, 0.08 m off it.</summary>
    static bool PlaceCartons(FrontRoomsDressBuild b, Occupancy occ, Rect[] clear, WallSide side, float at, bool after, string asset, float turn)
    {
        var info = FrontRoomsKitLibrary.GetInfo(asset);
        if (info == null) return false;
        var w = info.HalfFootprint.x * 2f + .02f;
        var d = info.Depth + .02f;
        var t = after ? at + .08f : at - .08f - w;
        if (t < .02f || t + w > side.Length - .02f) return false;
        if (!RecordFits(occ, clear, side, t, w, d, MinAisle)) return false;
        return PlaceRecord(b, occ, clear, side, t, w, d, asset, false, turn);
    }

    /// <summary>
    /// A freestanding screen across one end of a pod (<paramref name="end"/> 0: its low end along the spine, 1: its high end),
    /// over one row's half (<paramref name="half"/>; a one-row pod: centred), <see cref="ScreenToe"/> off the pod's end panels,
    /// its face to the aisle; only where the aisle beyond its feet keeps MinAisle.
    /// </summary>
    static bool PodEndScreen(FrontRoomsDressBuild b, Occupancy occ, Rect[] clear, RunInfo pod, int end, int half, string asset, FrontRoomsKitLibrary.Info info)
    {
        var r = pod.rect;
        var len = info.Max.x - info.Min.x;     // the screen's length with its end caps
        var feet = info.Max.z;                  // the T-feet's reach each side of the panel's plane
        float a0, a1, endAt, sign;
        if (pod.alongX) { a0 = r.yMin; a1 = r.yMax; endAt = end == 0 ? r.xMin : r.xMax; }
        else { a0 = r.xMin; a1 = r.xMax; endAt = end == 0 ? r.yMin : r.yMax; }
        sign = end == 0 ? -1f : 1f;
        var mid = (a0 + a1) * .5f;
        var across = pod.rows == 2 ? (half == 0 ? (a0 + mid) * .5f : (mid + a1) * .5f) : mid;
        across = Mathf.Clamp(across, a0 + len * .5f - .3f, a1 - len * .5f + .3f);
        var plane = endAt + sign * (ScreenToe + feet);
        Rect box, beyond;
        Vector3 pos;
        float yaw;
        if (pod.alongX)
        {
            box = new Rect(plane - feet, across - len * .5f, feet * 2f, len);
            beyond = sign > 0f ? new Rect(plane + feet, across - len * .5f + .05f, MinAisle, len - .1f) : new Rect(plane - feet - MinAisle, across - len * .5f + .05f, MinAisle, len - .1f);
            pos = new Vector3(plane, 0f, across);
            yaw = sign > 0f ? 90f : -90f;
        }
        else
        {
            box = new Rect(across - len * .5f, plane - feet, len, feet * 2f);
            beyond = sign > 0f ? new Rect(across - len * .5f + .05f, plane + feet, len - .1f, MinAisle) : new Rect(across - len * .5f + .05f, plane - feet - MinAisle, len - .1f, MinAisle);
            pos = new Vector3(across, 0f, plane);
            yaw = sign > 0f ? 0f : 180f;
        }
        return CommitScreen(b, occ, clear, box, beyond, pos, yaw, asset);
    }

    /// <summary>
    /// A freestanding screen as a wing at one end of a wall row (<paramref name="end"/> 0: at t0, 1: at t1): square to the
    /// wall, from 2 cm off it across the row's desk and chair zone, beside the row's end panel; only where the aisle beyond
    /// it keeps MinAisle.
    /// </summary>
    static bool RowWingScreen(FrontRoomsDressBuild b, Occupancy occ, Rect[] clear, RunInfo row, int end, string asset, FrontRoomsKitLibrary.Info info)
    {
        var side = row.side;
        var len = info.Max.x - info.Min.x;
        var feet = info.Max.z;
        var sign = end == 0 ? -1f : 1f;
        var t = (end == 0 ? row.t0 : row.t1) + sign * (PostWidth * .5f + ScreenToe + feet);
        var c = side.a + side.Along * t + side.inward * (.02f + len * .5f);
        var box = FootprintRect(c, side.Along, side.inward, feet, len * .5f);
        var bc = c + side.Along * (sign * (feet + MinAisle * .5f));
        var beyond = FootprintRect(bc, side.Along, side.inward, MinAisle * .5f, len * .5f - .05f);
        // The panel's length (its local x) runs along the wall's inward normal.
        var yaw = side.yaw + (sign > 0f ? 90f : -90f);
        return CommitScreen(b, occ, clear, box, beyond, new Vector3(c.x, 0f, c.y), yaw, asset);
    }

    static bool CommitScreen(FrontRoomsDressBuild b, Occupancy occ, Rect[] clear, Rect box, Rect beyond, Vector3 pos, float yaw, string asset)
    {
        if (!occ.FreeForLate(box) || TouchesClear(Expand(box, .1f), clear)) return false;
        if (!occ.Inside(beyond) || occ.HitsProp(beyond, .01f)) return false;
        if (!TryCommit(occ, clear, box, beyond, true)) return false;
        b.Kit(Root, asset, pos, yaw, true, null);
        return true;
    }

    // ================================================================ helpers

    /// <summary>
    /// W2 (research/office_and_film/w2_props/10_spec.md sec. 6): which chair a station gets.
    /// An office bought its chairs in one lot, so a room shares one colour: 70 % grey
    /// (<see cref="Chair"/>), 30 % navy (<see cref="ChairNavy"/>), from <paramref name="room"/>
    /// = Mix(seed). About 15 % of stations keep an odd black armed chair
    /// (<see cref="ChairArmed"/>), from Mix(room, station node). Integer hashes only: no Rng
    /// draw, so every position, turn and later placement is what it was before W2; only the
    /// chair mesh changes. A missing variant falls back to <see cref="Chair"/>.
    /// </summary>
    static string ChairFor(uint room, int station)
    {
        const uint navyShare = 1288490189u;   // 0.30 * 2^32
        const uint oddShare = 644245094u;     // 0.15 * 2^32
        if (Mix(room, (uint)station) < oddShare && FrontRoomsKitLibrary.Has(ChairArmed)) return ChairArmed;
        if (room < navyShare && FrontRoomsKitLibrary.Has(ChairNavy)) return ChairNavy;
        return Chair;
    }

    /// <summary>A 32-bit integer finaliser (lowbias32): a pure function of its input.</summary>
    static uint Mix(uint x)
    {
        x ^= x >> 16; x *= 0x7feb352du;
        x ^= x >> 15; x *= 0x846ca68bu;
        x ^= x >> 16;
        return x;
    }

    static uint Mix(uint a, uint b) => Mix(a ^ Mix(b + 0x9E3779B9u));

    static float Snap(float v) => Mathf.Round(v / Cell) * Cell;

    static Rect Expand(Rect r, float m) => new Rect(r.xMin - m, r.yMin - m, r.width + 2 * m, r.height + 2 * m);

    static Rect Union(Rect a, Rect b) => Rect.MinMaxRect(Mathf.Min(a.xMin, b.xMin), Mathf.Min(a.yMin, b.yMin), Mathf.Max(a.xMax, b.xMax), Mathf.Max(a.yMax, b.yMax));

    static Rect FootprintRect(Vector2 centre, Vector2 along, Vector2 inward, float halfAlong, float halfIn)
    {
        var ex = Mathf.Abs(along.x) * halfAlong + Mathf.Abs(inward.x) * halfIn;
        var ez = Mathf.Abs(along.y) * halfAlong + Mathf.Abs(inward.y) * halfIn;
        return new Rect(centre.x - ex, centre.y - ez, ex * 2f, ez * 2f);
    }

    static bool TouchesClear(Rect r, Rect[] clear)
    {
        foreach (var c in clear) if (c.Overlaps(r)) return true;
        return false;
    }
}
