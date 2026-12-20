// The HALVERSON room markers in the world (game visual line, N9: research/player_phone/20_design.md D8 and D11 item 3; the plan,
// W/structures_assets/kits/player_phone/research/room_markers/plan.md sections 3-7).
//
// The fiction (the narrative line, research/narrative/97_player_phone.md sec. 1.3, 2 and D14): every room the phone can name has one
// HALVERSON ROOM MARKER in its ceiling, a flat putty unit with a smoked window facing down and one steady green lamp, which sends
// its room's name and outline straight down. So the markers serve exactly the rooms FrontRoomsMapWorld.PhoneSpaceAt returns: every
// carved room (OFFICE, ROOM), every hall run (CORRIDOR, HALL; a corridor crossing a chunk border is two phone rooms, so two markers),
// the station (SECURITY DESK, one marker whichever of its two chunks is built first), and the stairwells: two in the walkable stair
// (FrontRoomsStairShell: STAIR A over the exit landing, LANDING under it), one in C22's vestibule (FrontRoomsStairwellDresser). None in
// floor 1's start strip (the phone shows no room there), none in reserved cells (the start area, X, pool cells), none on Run! cells.
//
// When: FrontRoomsWallFixtures.Install calls PlaceChunk once per map chunk, after every lamp of the chunk and before Furnish, in play
// mode only (or with EditModeForTools), whatever the outlets' Suppressed says (Enabled is the markers' own switch). Each marker is one
// Kit_CeilingSensor (its origin on the ceiling plane, no collider, no EXAMINE, shadows off by its size, LODs at 3 / 8 / 25 m) under
// one "Room markers" child of the chunk root, named "Room marker (x, y)" by its phone room's id; a FrontRoomsRoomMarkerSet on the
// chunk root keeps each room's facts and choice. The chunk root takes them all when the map drops or rebuilds the chunk.
//
// Where (plan 3.2; a pure function of the chunk's data, so a rebuild gives the same marker): the room's middle T (the mean of its
// deepest cells by a 4-neighbour depth map, kept inside one of them), then the ceiling tile centres of its cells (0.6 m tiles on the
// world grid: the unit centred in a lay-in tile, never on a T-bar), less the hard keep-outs (the plate, either way round, nearer than
// the clearance): a troffer or wrap as built (LampClear; the troffer to its T-bar ring, not the soil stain on the tiles round it); a
// pendant's whole tile column 2 (and row 2 at the EXIT front, where it is turned; and tile (2, 0) north of one); columns, Office
// bulkheads, module props whose top reaches within PropNearCeiling of the ceiling, and the transition kit's border portal and
// cased-arch headers (StructureClear); at the EXIT front, the rows within ExitKeep of the EXIT door's line; the renovation crossings'
// three ceiling rows (RenovationClear, handed over through PendingCeilingKeepOuts); a furniture pile's disc (PileClear, from KeepOff).
// The lowest score wins: the distance to T (across a long room's axis counted AcrossWeight times), +AdjacentPenalty next to a lens
// (+CornerPenalty at its corner), +WallHugPenalty in a cell's outer ring against a wall or another room; ties: a deepest cell, then
// lower z, then lower x. Fallback, counted: the EXIT rule off, then the pile discs, then the lamp clearance 0, then the renovation
// clearance 0 (the rows stay out); then Missed.
//
// Orientation (plan 3.3): square to the tiles; the window strip (the kit's local X) runs across the room's long axis (rooms and the
// station by their bounding box, then the chosen cell's run; halls by the chosen cell's run, then the box; a tie: along z, parallel
// to the lamps); the green lamp's end by our own hash of the seed and the room's id (Salt), so the ceiling never shows north.
// Open question 1, for the clone harness: StripForTools = Strip.ParallelToLamps puts every map marker's strip along z (the lamps'
// long side), a tidier reflected-ceiling plan. Set it in play mode before the chunks are built (as FrontRoomsStairReceptacle's
// LookForTools); left at Strip.AcrossLongAxis (the plan's, the default) it changes nothing. The stair markers run along x either way
// (across the shaft and parallel to the stair's own wraps alike).
//
// Furniture piles (plan 3.4): FrontRoomsFurniturePile.BeginBuildPile calls KeepOff with the pile's disc before the pile is solved; a
// marker within PileClear of it is planned again with the disc kept out and moved (a transform move: no child is added).
//
// Cost (plan 3.7): no Update, no light, no animation, no sound; the lamp is a steady emissive slot. Planning is O(cells x 25 tiles)
// with no allocation after warm-up; PlaceTicks / PlaceCalls time it with the spawns. Nothing reads the Relay (rule 11): placement
// reads the layout only (rooms, lamps, columns, crossings, piles) and never varies with lamp modes. One code path on every platform.
using System;
using System.Collections.Generic;
using FrontRooms.Map;
using UnityEngine;

public static class FrontRoomsRoomMarkers
{
    // ---------- Names and numbers (plan 4.1: start values, tuned only by the sheet) ----------

    public const string Kit = "Kit_CeilingSensor";
    public const string ContainerName = "Room markers";
    /// <summary>Every marker's name starts with this: "Room marker (x, y)" on the map (its phone room's id), "Room marker STAIR A
    /// (exit landing)" / "Room marker LANDING (far landing)" in the walkable stair, "Room marker (x, y)" (X) in C22's vestibule.</summary>
    public const string NamePrefix = "Room marker ";
    public const float Tile = ModuleUnits.Fine;
    public const int TilesPerCell = 5;
    /// <summary>Kit_CeilingSensor's plate (json bounds): 120 mm along its local X (the strip), 72 mm across.</summary>
    public const float PlateHalfLong = .060f, PlateHalfShort = .036f;
    public const float LampClear = .10f, StructureClear = .15f, PileClear = .30f, PropClear = .15f, PropNearCeiling = .40f;
    /// <summary>From the renovation crossings' three ceiling rows: the hole and the askew tile are cut 12 mm inside their slots, so
    /// every tier keeps a plate at least 0.31 m from them (the harness's A7: 0.30).</summary>
    public const float RenovationClear = .30f;
    /// <summary>Half the transition kit's border portal header across its line (ModuleUnits.PortalDepth).</summary>
    public const float HeaderHalf = ModuleUnits.PortalDepth * .5f;
    public const float ExitKeep = 1.2f;
    public const float AdjacentPenalty = .8f, CornerPenalty = .4f, WallHugPenalty = .3f;
    public const float AcrossWeight = 2f, ElongatedAspect = 1.5f;
    public const float TieEpsilon = 1e-4f;
    public const int Salt = 401;

    /// <summary>A lamp's footprint as built on every tier, cell-local metres from the cell's south-west corner (the root at the cell
    /// centre + TrofferOffsetZ, never turned: FrontRoomsMapWorld.BuildFixture). L03 (FrontRoomsTrofferKit): the desktop Housing
    /// (LOD0-2) and the phone mesh both reach the T-bar ring's outer edge, +-0.312 x +-0.612 m (Troffer_L03.fbx), 12 mm past the lens
    /// tile lines X [1.2, 1.8], Z [1.2, 2.4] (the lens itself +-0.255 x +-0.562); its air-handling soil stain (desktop only, a
    /// multiply ring on the tiles round it, +-0.462 x +-0.672) is a ceiling stain, not the fixture, and is not kept. The Low
    /// back-of-house wrap on the same root, Kit_WrapFixture_4ft turned along z: its desktop LOD0, +-0.125 x +-0.6175 (the phone's
    /// LOD2, +-0.6115 long, fits inside); a wrap cell has no troffer.</summary>
    public const float TrofferX0 = 1.188f, TrofferX1 = 1.812f, TrofferZ0 = 1.188f, TrofferZ1 = 2.412f;
    /// <summary>Q2's pair (A111, FrontRoomsLampKit.MapLamp.Square): two L11 on the cell's centre column, the root at the cell centre,
    /// FrontRoomsLampKit.SquarePairOffset either side along z, each housing and phone mesh to its T-bar ring's outer edge,
    /// +-0.312 m (Troffer_L11.fbx), 12 mm past its tile's lines: tiles (2, 1) and (2, 3); its soil stain, as L03's, is not kept.
    /// Kept out as ONE rectangle over both rings and the tile between them (2, 2): a plate squeezed between the two lamps reads
    /// cramped, and the kind comes from ForCell, so a cell the map hangs otherwise after all (an L03 fallback when the pair cannot
    /// be built: X [1.188, 1.812], Z [1.188, 2.412]) stays covered too. The kind is the map's own (FrontRoomsMapWorld.LampFor: ForCell
    /// and the map's tools switch), the offset the map's (ModuleUnits.SquareLensOffsetZ), so markers keep off what BuildFixture hangs.</summary>
    public const float SquareRingHalf = .312f, SquareX0 = ModuleUnits.Cell * .5f - SquareRingHalf, SquareX1 = ModuleUnits.Cell * .5f + SquareRingHalf,
        SquareZ0 = ModuleUnits.Cell * .5f - ModuleUnits.SquareLensOffsetZ - SquareRingHalf, SquareZ1 = ModuleUnits.Cell * .5f + ModuleUnits.SquareLensOffsetZ + SquareRingHalf;
    public const float WrapX0 = 1.375f, WrapX1 = 1.625f, WrapZ0 = 1.1825f, WrapZ1 = 2.4175f;

    /// <summary>Edge bits of CellFacts.open / header.</summary>
    public const byte East = 1, North = 2, West = 4, South = 8;

    // ---------- Switches and counters (tools, the clone harness) ----------

    /// <summary>The markers' own switch (tools): off, PlaceChunk places nothing. Independent of the outlets' Suppressed.</summary>
    public static bool Enabled = true;
    /// <summary>Tools: place markers in edit-mode builds too (the Level Designer's chunks never carry them otherwise).</summary>
    public static bool EditModeForTools;

    /// <summary>The window strip's rule (open question 1).</summary>
    public enum Strip : byte { AcrossLongAxis, ParallelToLamps }
    /// <summary>Clone harness only: AcrossLongAxis (the plan's, the default) or ParallelToLamps (every map marker's strip along z). Set
    /// it in play mode before the chunks are built; at the default it changes nothing.</summary>
    public static Strip StripForTools = Strip.AcrossLongAxis;

    /// <summary>Since the last ResetCounters: Stopwatch ticks in PlaceChunk (planning and spawning), its calls, map markers spawned,
    /// rooms with no tile left (Missed), rooms made only of Run! cells (MissedRunOnly: the known gap until the Run! dress places
    /// theirs), markers moved off a pile (Moved).</summary>
    public static long PlaceTicks;
    public static int PlaceCalls, Placed, Missed, MissedRunOnly, Moved;
    public static double PlaceMs => PlaceTicks * 1000.0 / System.Diagnostics.Stopwatch.Frequency;

    public static void ResetCounters()
    {
        PlaceTicks = 0;
        PlaceCalls = Placed = Missed = MissedRunOnly = Moved = 0;
    }

    /// <summary>
    /// Ceiling keep-outs a kit adds for the chunk being built, chunk-local metres, read once by the next PlaceChunk and cleared: the
    /// renovation crossings' three ceiling rows (FrontRoomsTransitionKit.RenoKit.Ceiling), kept RenovationClear clear. Cleared at
    /// FrontRoomsTransitionKit.BeginChunk too, so a failed build's rows never reach the next chunk.
    /// </summary>
    public static readonly List<Rect> PendingCeilingKeepOuts = new List<Rect>();

    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.SubsystemRegistration)]
    static void ResetStatics()
    {
        ResetCounters();
        PendingCeilingKeepOuts.Clear();
    }

    // ---------- Types ----------

    public enum SpaceKind : byte { Room, Hall, Station, Stair }

    /// <summary>One cell of a phone room, as the planner reads it.</summary>
    public struct CellFacts
    {
        public GridCoord cell;
        /// <summary>Its ceiling plane over the floor (the marker's plate top).</summary>
        public float ceiling;
        /// <summary>A lamp fixture hangs here (a dead or killed lamp keeps its fixture; a module's lamp Off has none).</summary>
        public bool lamp;
        public FrontRoomsLampKit.MapLamp lampKind;
        /// <summary>N, the cell in front of the EXIT door (the door on its north edge).</summary>
        public bool exitFront;
        /// <summary>A Run! cell (or a reserved one): never a candidate.</summary>
        public bool run;
        /// <summary>The cell south of it would hang a pendant, whose north end may reach 0.024 m over the line.</summary>
        public bool southPendant;
        /// <summary>Edge bits (East, North, West, South) open into the same room: a tile on that side is not against a wall.</summary>
        public byte open;
        /// <summary>Edge bits where the transition kit's border portal or cased-arch header stands (an Open or Arch edge between two
        /// zone themes): its strip HeaderHalf each side of the line is kept StructureClear clear.</summary>
        public byte header;
    }

    /// <summary>The planner's answer.</summary>
    public struct Choice
    {
        /// <summary>The cell the marker hangs in.</summary>
        public GridCoord cell;
        /// <summary>Its tile in that cell: column + 5 x row (0..24), from the cell's south-west corner; -1 when none.</summary>
        public int tile;
        /// <summary>Chunk-local point on the ceiling plane: the kit's origin.</summary>
        public Vector3 local;
        /// <summary>0, 90, 180 or 270: 0 / 180 run the strip along x, 90 / 270 along z.</summary>
        public float yaw;
        public float score;
        /// <summary>0: every rule held; 1: without the EXIT rule; 2: and without the pile discs; 3: and lamp clearance 0; 4: and
        /// renovation clearance 0.</summary>
        public int relax;
        public bool found;
    }

    static readonly int[] Dx = { 1, 0, -1, 0 }, Dy = { 0, 1, 0, -1 };

    // ---------- The planner (pure: no UnityEngine object is touched; static scratch, no allocation after warm-up) ----------

    static int[] grid = new int[64], depth = new int[64], queue = new int[64];
    const int NearStructure = 0, NearKeepOut = 1, NearDisc = 2;
    static float[] nearX0 = new float[32], nearZ0 = new float[32], nearX1 = new float[32], nearZ1 = new float[32];
    static int[] nearKind = new int[32];
    static int nearCount;

    /// <summary>
    /// The marker of one phone room (plan 3.2 steps 2-7 and 3.3). <paramref name="cells"/> are its cells (PlaceChunk's facts);
    /// <paramref name="keepOuts"/> (renovation rows), <paramref name="structures"/> (columns, bulkheads, props near the ceiling) and
    /// <paramref name="discs"/> (piles: x, z, radius) are chunk-local metres of the chunk whose south-west cell is
    /// <paramref name="chunkOrigin"/>, and so is the answer's point. It works from <paramref name="id"/> (the room's south-west-most
    /// cell), so the station's two chunks get the same answer bit for bit.
    /// </summary>
    public static Choice Plan(SpaceKind kind, List<CellFacts> cells, GridCoord chunkOrigin, int seed, GridCoord id,
        IReadOnlyList<Rect> keepOuts, IReadOnlyList<Vector3> discs, IReadOnlyList<Rect> structures)
    {
        const float cs = MapGrid.CellSize;
        var result = new Choice { cell = id, tile = -1 };
        var count = cells != null ? cells.Count : 0;
        if (count == 0) return result;
        int minX = int.MaxValue, minY = int.MaxValue, maxX = int.MinValue, maxY = int.MinValue;
        for (var k = 0; k < count; k++)
        {
            var c = cells[k].cell;
            if (c.x < minX) minX = c.x;
            if (c.x > maxX) maxX = c.x;
            if (c.y < minY) minY = c.y;
            if (c.y > maxY) maxY = c.y;
        }
        int w = maxX - minX + 1, h = maxY - minY + 1;
        Grow(ref grid, w * h);
        Grow(ref depth, count);
        Grow(ref queue, count);
        for (var g = 0; g < w * h; g++) grid[g] = -1;
        for (var k = 0; k < count; k++) grid[cells[k].cell.x - minX + (cells[k].cell.y - minY) * w] = k;

        // Depth: 1 next to any cell outside the room, then ring by ring inward.
        int head = 0, tail = 0, deepest = 1;
        for (var k = 0; k < count; k++)
        {
            var c = cells[k].cell;
            depth[k] = 0;
            for (var d = 0; d < 4; d++)
                if (Member(c.x + Dx[d], c.y + Dy[d], minX, minY, w, h) < 0) { depth[k] = 1; queue[tail++] = k; break; }
        }
        while (head < tail)
        {
            var k = queue[head++];
            var c = cells[k].cell;
            var next = depth[k] + 1;
            for (var d = 0; d < 4; d++)
            {
                var m = Member(c.x + Dx[d], c.y + Dy[d], minX, minY, w, h);
                if (m < 0 || depth[m] != 0) continue;
                depth[m] = next;
                if (next > deepest) deepest = next;
                queue[tail++] = m;
            }
        }

        // T: the mean of the deepest cells' centres, kept inside one of them (else the nearest of their centres). Metres from id's
        // south-west corner.
        float tx = 0f, tz = 0f;
        var nd = 0;
        for (var k = 0; k < count; k++)
        {
            if (depth[k] != deepest) continue;
            tx += (cells[k].cell.x - id.x + .5f) * cs;
            tz += (cells[k].cell.y - id.y + .5f) * cs;
            nd++;
        }
        tx /= nd;
        tz /= nd;
        var inside = false;
        for (var k = 0; k < count && !inside; k++)
        {
            if (depth[k] != deepest) continue;
            var x0 = (cells[k].cell.x - id.x) * cs;
            var z0 = (cells[k].cell.y - id.y) * cs;
            inside = tx >= x0 - TieEpsilon && tx <= x0 + cs + TieEpsilon && tz >= z0 - TieEpsilon && tz <= z0 + cs + TieEpsilon;
        }
        if (!inside)
        {
            float bx = 0f, bz = 0f, best = float.MaxValue;
            for (var k = 0; k < count; k++)
            {
                if (depth[k] != deepest) continue;
                var cx = (cells[k].cell.x - id.x + .5f) * cs;
                var cz = (cells[k].cell.y - id.y + .5f) * cs;
                var d2 = (cx - tx) * (cx - tx) + (cz - tz) * (cz - tz);
                if (d2 < best - TieEpsilon || (d2 <= best + TieEpsilon && (cz < bz - TieEpsilon || (cz <= bz + TieEpsilon && cx < bx))))
                {
                    best = d2;
                    bx = cx;
                    bz = cz;
                }
            }
            tx = bx;
            tz = bz;
        }

        // An elongated room (bounding box aspect at least ElongatedAspect) counts the offset across its long axis double.
        float wx = 1f, wz = 1f;
        if (Mathf.Max(w, h) >= ElongatedAspect * Mathf.Min(w, h))
        {
            if (w > h) wz = AcrossWeight;
            else wx = AcrossWeight;
        }

        // The chunk's hard rects and discs near the room, in metres from id's corner.
        var offX = (id.x - chunkOrigin.x) * cs;
        var offZ = (id.y - chunkOrigin.y) * cs;
        const float reach = .5f;
        float bx0 = (minX - id.x) * cs - reach, bz0 = (minY - id.y) * cs - reach, bx1 = (maxX + 1 - id.x) * cs + reach, bz1 = (maxY + 1 - id.y) * cs + reach;
        nearCount = 0;
        if (structures != null)
            for (var s = 0; s < structures.Count; s++)
                Near(structures[s].xMin - offX, structures[s].yMin - offZ, structures[s].xMax - offX, structures[s].yMax - offZ, NearStructure, bx0, bz0, bx1, bz1);
        if (keepOuts != null)
            for (var s = 0; s < keepOuts.Count; s++)
                Near(keepOuts[s].xMin - offX, keepOuts[s].yMin - offZ, keepOuts[s].xMax - offX, keepOuts[s].yMax - offZ, NearKeepOut, bx0, bz0, bx1, bz1);
        if (discs != null)
            for (var s = 0; s < discs.Count; s++)
            {
                var dcx = discs[s].x - offX;
                var dcz = discs[s].y - offZ;
                var r = discs[s].z;
                if (dcx + r < bx0 || dcx - r > bx1 || dcz + r < bz0 || dcz - r > bz1) continue;
                AddNear(dcx, dcz, r, 0f, NearDisc);
            }

        for (var relax = 0; relax <= 4; relax++)
        {
            var useExit = relax < 1;
            var useDiscs = relax < 2;
            var lampClear = relax < 3 ? LampClear : 0f;
            var renoClear = relax < 4 ? RenovationClear : 0f;
            int bestK = -1, bestTile = -1;
            float bestScore = float.MaxValue, bestX = 0f, bestZ = 0f;
            var bestDeep = false;
            for (var k = 0; k < count; k++)
            {
                var f = cells[k];
                if (f.run) continue;
                var x0 = (f.cell.x - id.x) * cs;
                var z0 = (f.cell.y - id.y) * cs;
                var deep = depth[k] == deepest;
                var lens = f.lamp && f.lampKind != FrontRoomsLampKit.MapLamp.Pendant;
                for (var b = 0; b < TilesPerCell; b++)
                for (var a = 0; a < TilesPerCell; a++)
                {
                    var x = x0 + Tile * (a + .5f);
                    var z = z0 + Tile * (b + .5f);
                    if (!TileFree(f, a, b, x, z, x0, z0, useExit, useDiscs, lampClear, renoClear)) continue;
                    var dx = (x - tx) * wx;
                    var dz = (z - tz) * wz;
                    var score = Mathf.Sqrt(dx * dx + dz * dz);
                    if (lens) score += f.lampKind == FrontRoomsLampKit.MapLamp.Square ? SquareLensPenalty(a, b) : LensPenalty(a, b);
                    var sides = (a == 0 ? West : 0) | (a == TilesPerCell - 1 ? East : 0) | (b == 0 ? South : 0) | (b == TilesPerCell - 1 ? North : 0);
                    if ((sides & ~f.open) != 0) score += WallHugPenalty;
                    var take = bestK < 0 || score < bestScore - TieEpsilon;
                    if (!take && score <= bestScore + TieEpsilon)
                    {
                        // A tie: a tile in a deepest cell first, then lower z, then lower x.
                        if (deep != bestDeep) take = deep;
                        else if (z < bestZ - TieEpsilon) take = true;
                        else if (z <= bestZ + TieEpsilon && x < bestX - TieEpsilon) take = true;
                    }
                    if (!take) continue;
                    bestK = k;
                    bestTile = a + TilesPerCell * b;
                    bestScore = score;
                    bestX = x;
                    bestZ = z;
                    bestDeep = deep;
                }
            }
            if (bestK < 0) continue;
            var chosen = cells[bestK];
            result.cell = chosen.cell;
            result.tile = bestTile;
            result.local = new Vector3(bestX + offX, chosen.ceiling, bestZ + offZ);
            result.yaw = YawFor(StripAlongZ(kind, chosen.cell, minX, minY, w, h), seed, id);
            result.score = bestScore;
            result.relax = relax;
            result.found = true;
            return result;
        }
        return result;
    }

    static void Grow(ref int[] a, int size)
    {
        if (a.Length < size) a = new int[Mathf.NextPowerOfTwo(size)];
    }

    static int Member(int x, int y, int minX, int minY, int w, int h)
    {
        x -= minX;
        y -= minY;
        return x < 0 || y < 0 || x >= w || y >= h ? -1 : grid[x + y * w];
    }

    static void Near(float x0, float z0, float x1, float z1, int kind, float bx0, float bz0, float bx1, float bz1)
    {
        if (x1 < bx0 || x0 > bx1 || z1 < bz0 || z0 > bz1) return;
        AddNear(x0, z0, x1, z1, kind);
    }

    static void AddNear(float x0, float z0, float x1, float z1, int kind)
    {
        if (nearCount == nearKind.Length)
        {
            var size = nearCount * 2;
            Array.Resize(ref nearX0, size);
            Array.Resize(ref nearZ0, size);
            Array.Resize(ref nearX1, size);
            Array.Resize(ref nearZ1, size);
            Array.Resize(ref nearKind, size);
        }
        nearX0[nearCount] = x0;
        nearZ0[nearCount] = z0;
        nearX1[nearCount] = x1;
        nearZ1[nearCount] = z1;
        nearKind[nearCount] = kind;
        nearCount++;
    }

    // Tile (a, b) of cell f at (x, z), the cell's corner at (x0, z0): every hard keep-out of plan 3.2 step 4 for the relax level.
    static bool TileFree(in CellFacts f, int a, int b, float x, float z, float x0, float z0, bool useExit, bool useDiscs, float lampClear, float renoClear)
    {
        const float cs = MapGrid.CellSize;
        if (f.lamp)
        {
            if (f.lampKind == FrontRoomsLampKit.MapLamp.Pendant)
            {
                // O-C's pendant: its body (254 mm wide), cables, canopies and cord run down tile column 2, offset or centred; at N it
                // is turned along x over tile row 2.
                if (a == 2) return false;
                if (f.exitFront && b == 2) return false;
            }
            else if (f.lampKind == FrontRoomsLampKit.MapLamp.Wrap)
            {
                if (!PlateClear(x, z, x0 + WrapX0, z0 + WrapZ0, x0 + WrapX1, z0 + WrapZ1, lampClear)) return false;
            }
            else if (f.lampKind == FrontRoomsLampKit.MapLamp.Square)
            {
                if (!PlateClear(x, z, x0 + SquareX0, z0 + SquareZ0, x0 + SquareX1, z0 + SquareZ1, lampClear)) return false;
            }
            else if (!PlateClear(x, z, x0 + TrofferX0, z0 + TrofferZ0, x0 + TrofferX1, z0 + TrofferZ1, lampClear)) return false;
        }
        if (f.southPendant && a == 2 && b == 0) return false;
        if (f.header != 0)
        {
            if ((f.header & East) != 0 && !PlateClear(x, z, x0 + cs - HeaderHalf, z0, x0 + cs + HeaderHalf, z0 + cs, StructureClear)) return false;
            if ((f.header & West) != 0 && !PlateClear(x, z, x0 - HeaderHalf, z0, x0 + HeaderHalf, z0 + cs, StructureClear)) return false;
            if ((f.header & North) != 0 && !PlateClear(x, z, x0, z0 + cs - HeaderHalf, x0 + cs, z0 + cs + HeaderHalf, StructureClear)) return false;
            if ((f.header & South) != 0 && !PlateClear(x, z, x0, z0 - HeaderHalf, x0 + cs, z0 + HeaderHalf, StructureClear)) return false;
        }
        // N: no plate within ExitKeep of the EXIT door's line (the sign and its blade, the turned pendant).
        if (useExit && f.exitFront && z + PlateHalfLong > z0 + cs - ExitKeep) return false;
        for (var s = 0; s < nearCount; s++)
        {
            switch (nearKind[s])
            {
                case NearStructure:
                    if (!PlateClear(x, z, nearX0[s], nearZ0[s], nearX1[s], nearZ1[s], StructureClear)) return false;
                    break;
                case NearKeepOut:
                    if (!PlateClear(x, z, nearX0[s], nearZ0[s], nearX1[s], nearZ1[s], renoClear)) return false;
                    break;
                default:
                    if (useDiscs && !DiscClear(x, z, nearX0[s], nearZ0[s], nearX1[s] + PileClear)) return false;
                    break;
            }
        }
        return true;
    }

    // Next to a troffer or wrap lens (tiles (2, 2) and (2, 3)): an edge shared, or only a corner.
    static float LensPenalty(int a, int b)
    {
        if (a == 2 && (b == 1 || b == 4)) return AdjacentPenalty;
        if ((a == 1 || a == 3) && (b == 2 || b == 3)) return AdjacentPenalty;
        if ((a == 1 || a == 3) && (b == 1 || b == 4)) return CornerPenalty;
        return 0f;
    }

    // Next to an L11 of Q2's pair (tiles (2, 1) and (2, 3); the tile between them is kept out): an edge shared with either, or
    // only a corner (tiles (1, 2) and (3, 2) touch both lamps at a corner).
    static float SquareLensPenalty(int a, int b)
    {
        if (a == 2 && (b == 0 || b == 2 || b == 4)) return AdjacentPenalty;
        if ((a == 1 || a == 3) && (b == 1 || b == 3)) return AdjacentPenalty;
        if (a == 1 || a == 3) return CornerPenalty;
        return 0f;
    }

    /// <summary>The plate at (x, z), either way round, keeps at least <paramref name="clear"/> from the rect (an overlap never does).</summary>
    public static bool PlateClear(float x, float z, float rx0, float rz0, float rx1, float rz1, float clear) =>
        Gap(x, z, PlateHalfLong, PlateHalfShort, rx0, rz0, rx1, rz1) >= clear && Gap(x, z, PlateHalfShort, PlateHalfLong, rx0, rz0, rx1, rz1) >= clear;

    // The plan gap between a plate (half sizes hx, hz) and a rect: negative when they overlap.
    static float Gap(float x, float z, float hx, float hz, float rx0, float rz0, float rx1, float rz1)
    {
        var dx = Mathf.Max(rx0 - (x + hx), x - hx - rx1);
        var dz = Mathf.Max(rz0 - (z + hz), z - hz - rz1);
        if (dx < 0f && dz < 0f) return Mathf.Max(dx, dz);
        if (dx < 0f) return dz;
        if (dz < 0f) return dx;
        return Mathf.Sqrt(dx * dx + dz * dz);
    }

    /// <summary>The plate at (x, z), either way round, stays outside the disc (centre, radius).</summary>
    public static bool DiscClear(float x, float z, float cx, float cz, float radius) =>
        DiscGap(x, z, PlateHalfLong, PlateHalfShort, cx, cz) >= radius && DiscGap(x, z, PlateHalfShort, PlateHalfLong, cx, cz) >= radius;

    static float DiscGap(float x, float z, float hx, float hz, float cx, float cz)
    {
        var dx = Mathf.Max(0f, Mathf.Abs(cx - x) - hx);
        var dz = Mathf.Max(0f, Mathf.Abs(cz - z) - hz);
        return Mathf.Sqrt(dx * dx + dz * dz);
    }

    // The strip's axis (plan 3.3): true = along z. Rooms and the station: bounding box, then the chosen cell's run; halls: the run,
    // then the box; a tie: along z, parallel to the lamps. StripForTools ParallelToLamps: always along z.
    static bool StripAlongZ(SpaceKind kind, GridCoord c, int minX, int minY, int w, int h)
    {
        if (StripForTools == Strip.ParallelToLamps) return true;
        int runX = 1, runZ = 1;
        for (var x = c.x + 1; Member(x, c.y, minX, minY, w, h) >= 0; x++) runX++;
        for (var x = c.x - 1; Member(x, c.y, minX, minY, w, h) >= 0; x--) runX++;
        for (var y = c.y + 1; Member(c.x, y, minX, minY, w, h) >= 0; y++) runZ++;
        for (var y = c.y - 1; Member(c.x, y, minX, minY, w, h) >= 0; y--) runZ++;
        if (kind == SpaceKind.Hall && runX != runZ) return runX > runZ;
        if (w != h) return w > h;
        if (runX != runZ) return runX > runZ;
        return true;
    }

    /// <summary>Our own integer mix (not the map's MapHash).</summary>
    public static uint Hash(int seed, int x, int y, int salt)
    {
        unchecked
        {
            var h = (uint)seed * 0x9E3779B1u + (uint)salt * 0x85EBCA77u;
            h ^= (uint)x * 0xC2B2AE3Du;
            h = (h << 13) | (h >> 19);
            h *= 0x27D4EB2Fu;
            h ^= (uint)y * 0x165667B1u;
            h = (h << 17) | (h >> 15);
            h *= 0x9E3779B1u;
            h ^= h >> 16;
            h *= 0x85EBCA6Bu;
            h ^= h >> 13;
            h *= 0xC2B2AE35u;
            h ^= h >> 16;
            return h;
        }
    }

    /// <summary>The marker's yaw: its strip along z (90 / 270) or x (0 / 180), the green lamp's end by the hash of the seed and the
    /// room's id (so markers never point one way: the phone's map has no facing).</summary>
    public static float YawFor(bool stripAlongZ, int seed, GridCoord id, int salt = Salt) =>
        (stripAlongZ ? 90f : 0f) + ((Hash(seed, id.x, id.y, salt) & 0x10000u) != 0 ? 180f : 0f);

    // ---------- Spawning (shared by the chunks, the walkable stair and C22's vestibule) ----------

    static readonly List<Renderer> rendererScratch = new List<Renderer>(8);

    /// <summary>
    /// One marker under <paramref name="parent"/>, its origin (the plate's top centre) at <paramref name="localCeilingPoint"/>: no
    /// collider, no EXAMINE, shadows off by the kit's size. A <paramref name="renderingLayerMask"/> other than 1 sets those bits and
    /// clears the default bit on every renderer, every other bit kept (the station's: FrontRoomsStationDress.StationBit, as its shell).
    /// Null when the kit is missing.
    /// </summary>
    public static GameObject Spawn(Transform parent, Vector3 localCeilingPoint, float yaw, string label, uint renderingLayerMask = 1u)
    {
        var go = FrontRoomsKitLibrary.Spawn(Kit, parent, localCeilingPoint, yaw, null, false, label, false);
        if (go == null || renderingLayerMask == 1u) return go;
        go.GetComponentsInChildren(true, rendererScratch);
        for (var i = 0; i < rendererScratch.Count; i++)
            rendererScratch[i].renderingLayerMask = (rendererScratch[i].renderingLayerMask & ~1u) | renderingLayerMask;
        rendererScratch.Clear();
        return go;
    }

    // ---------- Per chunk (not pure: reads the map, spawns, adds the set) ----------

    static readonly List<GridCoord> spaceCells = new List<GridCoord>(64);
    static readonly List<CellFacts> facts = new List<CellFacts>(64);
    static readonly List<Rect> chunkKeepOuts = new List<Rect>(16), chunkStructures = new List<Rect>(32), noRects = new List<Rect>(0);
    static readonly bool[] taken = new bool[MapGrid.CellsPerChunk], inSpace = new bool[MapGrid.CellsPerChunk];

    /// <summary>
    /// FrontRoomsWallFixtures.Install's first call, once per map chunk (after every lamp, before Furnish): plans and spawns the markers
    /// of the chunk's phone rooms (the station's in the chunk holding its chosen tile). Takes and clears PendingCeilingKeepOuts. Play
    /// mode only (or EditModeForTools) and only while Enabled. A failure is logged as a warning and never stops the chunk's build.
    /// </summary>
    internal static void PlaceChunk(Transform chunkRoot, MapChunk data, FrontRoomsMapWorld world)
    {
        chunkKeepOuts.Clear();
        chunkKeepOuts.AddRange(PendingCeilingKeepOuts);
        PendingCeilingKeepOuts.Clear();
        if (!Enabled || chunkRoot == null || data == null || world == null || world.Cache == null || (!Application.isPlaying && !EditModeForTools)) return;
        var t0 = System.Diagnostics.Stopwatch.GetTimestamp();
        try
        {
            PlaceBody(chunkRoot, data, world);
        }
        catch (Exception e)
        {
            Debug.LogWarning("[RoomMarkers] chunk " + data.coord + ": no markers (" + e.GetType().Name + ": " + e.Message + ")");
        }
        PlaceTicks += System.Diagnostics.Stopwatch.GetTimestamp() - t0;
        PlaceCalls++;
    }

    static void PlaceBody(Transform chunkRoot, MapChunk data, FrontRoomsMapWorld world)
    {
        const int n = MapGrid.ChunkCells;
        var seed = world.Cache.Generator.Seed;
        var origin = data.Origin;
        chunkStructures.Clear();
        Structures(data, world, chunkStructures);
        PropsNearCeiling(data, chunkStructures);
        Array.Clear(taken, 0, taken.Length);
        var run = world.RunRooms;
        if (run != null && run.Placed == 0) run = null;
        FrontRoomsRoomMarkerSet set = null;
        Transform container = null;
        for (var j = 0; j < n; j++)
        for (var i = 0; i < n; i++)
        {
            var li = MapGrid.LocalIndex(i, j);
            if (taken[li]) continue;
            taken[li] = true;
            var cell = data.Cell(i, j);
            if (world.IsReserved(cell)) continue;   // the start area, X, pool cells (the stairwells carry their own markers)
            var station = world.InStation(cell);
            if (!world.PhoneSpaceAt(cell, spaceCells, out var id, out var name, out _)) continue;
            Array.Clear(inSpace, 0, inSpace.Length);
            for (var k = 0; k < spaceCells.Count; k++)
            {
                int ci = spaceCells[k].x - origin.x, cj = spaceCells[k].y - origin.y;
                if (ci < 0 || cj < 0 || ci >= n || cj >= n) continue;
                taken[MapGrid.LocalIndex(ci, cj)] = true;
                inSpace[MapGrid.LocalIndex(ci, cj)] = true;
            }
            var kind = station ? SpaceKind.Station
                : name == FrontRoomsMapWorld.PhoneCorridorName || name == FrontRoomsMapWorld.PhoneHallName ? SpaceKind.Hall : SpaceKind.Room;
            var allRun = Facts(world, data, kind, run);
            // The station: both of its chunks plan it alike (assumed facts, nothing of the chunk kept out: no column, prop or
            // renovation row can fall in it); the chunk holding the chosen tile spawns and records it (a miss: the id's chunk).
            var choice = allRun ? new Choice { cell = id, tile = -1 } : kind == SpaceKind.Station
                ? Plan(kind, facts, origin, seed, id, noRects, null, noRects)
                : Plan(kind, facts, origin, seed, id, chunkKeepOuts, null, chunkStructures);
            if (kind == SpaceKind.Station && MapGrid.ChunkOf(choice.found ? choice.cell : id) != data.coord) continue;
            if (set == null)
            {
                set = chunkRoot.gameObject.AddComponent<FrontRoomsRoomMarkerSet>();
                set.coord = data.coord;
                set.seed = seed;
                set.keepOuts.AddRange(chunkKeepOuts);
                set.structures.AddRange(chunkStructures);
            }
            var entry = new FrontRoomsRoomMarkerSet.Entry { id = id, name = name, kind = kind, choice = choice, assumed = kind == SpaceKind.Station, runOnly = allRun };
            entry.cells.AddRange(facts);
            set.entries.Add(entry);
            if (allRun) { MissedRunOnly++; continue; }
            if (!choice.found) { Missed++; continue; }
            if (container == null)
            {
                container = new GameObject(ContainerName).transform;
                container.SetParent(chunkRoot, false);
            }
            entry.marker = Spawn(container, choice.local, choice.yaw, NamePrefix + id, kind == SpaceKind.Station ? FrontRoomsStationDress.StationBit : 1u);
            if (entry.marker != null) Placed++;
        }
    }

    // The facts of spaceCells (inSpace holds those in this chunk). True when every cell is a Run! cell.
    static bool Facts(FrontRoomsMapWorld world, MapChunk data, SpaceKind kind, FrontRoomsRunRooms run)
    {
        var gen = world.Cache.Generator;
        var origin = data.Origin;
        var allRun = true;
        facts.Clear();
        for (var k = 0; k < spaceCells.Count; k++)
        {
            var c = spaceCells[k];
            // The generator's zone (pure in the seed): the cache's ZoneOf would record a zone's tier on its first lookup.
            var zone = gen.ZoneOf(c);
            var f = new CellFacts { cell = c, exitFront = world.HasExitArea && c == world.ExitFrontCell };
            if (kind == SpaceKind.Station)
            {
                // The same in either of its chunks: a lamp in every cell, its kind and the ceiling from the zone (chunk.height is
                // the zone's height, FrontRoomsMapGenerator.Generate), its inner edges open.
                f.ceiling = MapGrid.CeilingHeight(zone.height);
                f.lamp = true;
                f.lampKind = FrontRoomsMapWorld.LampFor(zone.theme, zone.height, f.ceiling, false);
                for (var d = 0; d < 4; d++)
                    if (world.InStation(new GridCoord(c.x + Dx[d], c.y + Dy[d]))) f.open |= (byte)(1 << d);
            }
            else if (c.x < origin.x || c.y < origin.y || c.x >= origin.x + MapGrid.ChunkCells || c.y >= origin.y + MapGrid.ChunkCells)
            {
                // (never: a room or hall run lies inside its chunk) a cell of another chunk is only counted in the room's middle
                f.ceiling = MapGrid.CeilingHeight(zone.height);
                f.run = true;
            }
            else
            {
                int i = c.x - origin.x, j = c.y - origin.y;
                var li = MapGrid.LocalIndex(i, j);
                f.ceiling = MapGrid.CeilingHeight(data.height[li]);
                f.lamp = data.lamp[li] != ModuleLamp.Off;
                f.lampKind = FrontRoomsMapWorld.LampFor(zone.theme, zone.height, f.ceiling, BackOfHouse(data, i, j));
                f.run = (run != null && run.IsRunCell(c)) || world.IsReserved(c);
                Edges(world, data, i, j, zone.theme, ref f);
            }
            var south = new GridCoord(c.x, c.y - 1);
            if (!world.IsReserved(south))
            {
                var sz = gen.ZoneOf(south);
                f.southPendant = FrontRoomsMapWorld.LampFor(sz.theme, sz.height, MapGrid.CeilingHeight(sz.height), false) == FrontRoomsLampKit.MapLamp.Pendant;
            }
            if (!f.run) allRun = false;
            facts.Add(f);
        }
        return allRun;
    }

    // The four edges of chunk cell (i, j), read from the chunk's own arrays (west and south repeat the neighbours' borders), never
    // through the cache (Cache.Edge generates a missing chunk). A reserved neighbour counts as a wall.
    static void Edges(FrontRoomsMapWorld world, MapChunk data, int i, int j, ZoneTheme theme, ref CellFacts f)
    {
        const int n = MapGrid.ChunkCells;
        var gen = world.Cache.Generator;
        for (var d = 0; d < 4; d++)
        {
            var bit = (byte)(1 << d);
            var o = new GridCoord(f.cell.x + Dx[d], f.cell.y + Dy[d]);
            EdgeKind kind;
            if (world.IsReserved(o)) kind = EdgeKind.Wall;
            else if (d == 0) kind = data.east[MapGrid.LocalIndex(i, j)];
            else if (d == 1) kind = data.north[MapGrid.LocalIndex(i, j)];
            else if (d == 2) kind = i > 0 ? data.east[MapGrid.LocalIndex(i - 1, j)] : data.west[j];
            else kind = j > 0 ? data.north[MapGrid.LocalIndex(i, j - 1)] : data.south[i];
            var sameTheme = gen.ZoneOf(o).theme == theme;
            int oi = i + Dx[d], oj = j + Dy[d];
            var inRoom = oi >= 0 && oj >= 0 && oi < n && oj < n && inSpace[MapGrid.LocalIndex(oi, oj)];
            if (kind == EdgeKind.Open && sameTheme && inRoom) f.open |= bit;
            if ((kind == EdgeKind.Open || kind == EdgeKind.Arch) && !sameTheme) f.header |= bit;
        }
    }

    // The map's private rule, copied (FrontRoomsMapWorld.BackOfHouse): the topmost room holding the cell is a back-of-house module.
    static bool BackOfHouse(MapChunk data, int i, int j)
    {
        if (data.rooms == null) return false;
        for (var r = data.rooms.Length - 1; r >= 0; r--)
        {
            if (!data.rooms[r].Contains(i, j)) continue;
            var module = data.ModuleOf(r);
            return module != null && module.backOfHouse;
        }
        return false;
    }

    // Columns and Office bulkheads as BuildColumn draws them (FrontRoomsMapWorld: a column w square on its cell's south-west corner,
    // a bulkhead as wide as it to the next grid column), chunk-local. Columns the map leaves out next to a reserved area are kept
    // out all the same (conservative).
    static void Structures(MapChunk data, FrontRoomsMapWorld world, List<Rect> list)
    {
        const int n = MapGrid.ChunkCells;
        const float cs = MapGrid.CellSize;
        var gen = world.Cache.Generator;
        for (var j = 0; j < n; j++)
        for (var i = 0; i < n; i++)
        {
            var p = i + j * (n + 1);
            if (!data.pillar[p]) continue;
            var cell = data.Cell(i, j);
            if (world.IsReserved(cell)) continue;
            var style = data.pillarStyle[p];
            var hw = ((style & MapChunk.ColumnLarge) != 0 ? ModuleUnits.ColumnLarge : ModuleUnits.ColumnSmall) * .5f;
            float x = i * cs, z = j * cs;
            list.Add(Rect.MinMaxRect(x - hw, z - hw, x + hw, z + hw));
            if (gen.ZoneOf(cell).theme != ZoneTheme.Office) continue;
            if ((style & MapChunk.ColumnBeamEast) != 0) list.Add(Rect.MinMaxRect(x + hw, z - hw, x + ModuleUnits.ColumnGrid - hw, z + hw));
            if ((style & MapChunk.ColumnBeamNorth) != 0) list.Add(Rect.MinMaxRect(x - hw, z + hw, x + hw, z + ModuleUnits.ColumnGrid - hw));
        }
    }

    // Module props whose top reaches within PropNearCeiling of their cell's ceiling (none in today's modules: the TV and the clocks
    // are wall items in the station), chunk-local, grown by PropClear - StructureClear (0 today) so StructureClear keeps PropClear.
    static void PropsNearCeiling(MapChunk data, List<Rect> list)
    {
        const float cs = MapGrid.CellSize;
        const float grow = PropClear > StructureClear ? PropClear - StructureClear : 0f;
        if (data.rooms == null) return;
        for (var r = 0; r < data.rooms.Length; r++)
        {
            var module = data.ModuleOf(r);
            if (module == null || module.props == null) continue;
            var room = data.rooms[r];
            float ox = room.x * cs, oz = room.y * cs;
            for (var pi = 0; pi < module.props.Length; pi++)
            {
                var p = module.props[pi];
                if (string.IsNullOrEmpty(p.kit)) continue;
                var f = FrontRoomsWallFixtures.Footprint(p.kit);
                if (f == null) continue;
                var top = p.y + (f.Length > 4 ? f[4] : 1f);
                var ci = Mathf.Clamp(Mathf.FloorToInt((ox + p.x) / cs), 0, MapGrid.ChunkCells - 1);
                var cj = Mathf.Clamp(Mathf.FloorToInt((oz + p.z) / cs), 0, MapGrid.ChunkCells - 1);
                if (top < MapGrid.CeilingHeight(data.height[MapGrid.LocalIndex(ci, cj)]) - PropNearCeiling) continue;
                FrontRoomsWallFixtures.PropBounds(p, f, out var x0, out var z0, out var x1, out var z1);
                list.Add(Rect.MinMaxRect(ox + x0 - grow, oz + z0 - grow, ox + x1 + grow, oz + z1 + grow));
            }
        }
    }

    // ---------- Furniture piles (plan 3.4) ----------

    /// <summary>
    /// A furniture pile is about to be built on <paramref name="chunkRoot"/> (FrontRoomsFurniturePile.BeginBuildPile): its disc
    /// (chunk-local centre, radius) joins the chunk's keep-outs, and every marker whose plate comes within radius + PileClear is
    /// planned again and moved (a transform move: no child is added). No set on the root (the look-dev hall, the warm-up): nothing.
    /// </summary>
    public static void KeepOff(Transform chunkRoot, Vector3 localCentre, float radius)
    {
        if (chunkRoot == null || !chunkRoot.TryGetComponent<FrontRoomsRoomMarkerSet>(out var set)) return;
        set.discs.Add(new Vector3(localCentre.x, localCentre.z, radius));
        var origin = MapGrid.ChunkOrigin(set.coord);
        for (var e = 0; e < set.entries.Count; e++)
        {
            var entry = set.entries[e];
            if (entry.marker == null || !entry.choice.found) continue;
            var p = entry.choice.local;
            var alongZ = Mathf.Abs(Mathf.DeltaAngle(entry.choice.yaw, 90f)) < 45f || Mathf.Abs(Mathf.DeltaAngle(entry.choice.yaw, 270f)) < 45f;
            float hx = alongZ ? PlateHalfShort : PlateHalfLong, hz = alongZ ? PlateHalfLong : PlateHalfShort;
            if (DiscGap(p.x, p.z, hx, hz, localCentre.x, localCentre.z) >= radius + PileClear) continue;
            var choice = entry.assumed
                ? Plan(entry.kind, entry.cells, origin, set.seed, entry.id, noRects, set.discs, noRects)
                : Plan(entry.kind, entry.cells, origin, set.seed, entry.id, set.keepOuts, set.discs, set.structures);
            // (a re-plan that found room only with the discs dropped keeps the tile it had: no move)
            if (!choice.found || (choice.cell == entry.choice.cell && choice.tile == entry.choice.tile && choice.yaw == entry.choice.yaw)) continue;
            entry.choice = choice;
            entry.marker.transform.localPosition = choice.local;
            entry.marker.transform.localRotation = Quaternion.Euler(0f, choice.yaw, 0f);
            Moved++;
        }
    }
}
