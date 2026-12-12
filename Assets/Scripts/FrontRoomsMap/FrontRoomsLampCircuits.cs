using System;
using System.Collections.Generic;
using FrontRooms.Map;
using UnityEngine;

/// <summary>
/// A97 item 6, the lamp circuits (research/relay_pursuit/50_lamp_territory.md 2.2, 2.9): the floor's cells split into circuits
/// that go dark together where the Relay lingers (FrontRoomsTerritoryLamps). A pure function of the floor seed, the chunk and its
/// rooms (the cache's MapChunk at its revision) and the station, so every platform and every bot meets the same circuits:
/// - every cell starts in its 4 x 4-cell block (12 m), aligned to the chunk's origin: a chunk's 8 x 8 cells are 2 x 2 blocks,
///   block index (lx / 4) + 2 (ly / 4);
/// - a room (carved or module: MapChunk.rooms, in carving order) owns the cells of its rect that no later room takes (later rooms
///   win overlaps). A room whose owned cells hold a Tall cell, or that owns at most 16 cells, is one circuit and its cells leave
///   their blocks (a room is never half dark; a Tall hall is one circuit); a room of more than 16 cells, none of them Tall, leaves
///   its cells in their blocks;
/// - the station's footprint (HasStation and InStation) is the one station circuit, whatever chunk its cells lie in. Its cells
///   belong to no room or block and the merging below never touches them;
/// - a circuit left with 1-3 cells (a block fragment, or the remnant of a room a later room cut into) joins the first
///   neighbouring circuit of the same zone, found by scanning its cells in row-major order (y, then x) and each cell's 4
///   neighbours inside the chunk in a fixed order (east, west, north, south); none found: it stays (and never sheds:
///   FrontRoomsTerritoryLamps darkens 4 cells or more, never a cell, 2.7). This runs again until no
///   small circuit can join any more (fragments that joined each other get their turn again), in a fixed order (blocks 0-3,
///   then rooms by index); a block left with 0 cells has no circuit.
/// Worked out once per chunk and kept, keyed by the cache, the chunk's revision (Cache.RevisionOf: a revisit shift works it out
/// again), the chunk's data and the station (StationRevision and HasStation: a re-plan's new carve); a new cache (NextFloor)
/// clears every chunk, and so does Clear. Reads the chunk's own arrays only (zone, height, rooms), never Cache.ZoneOf (which
/// records zone tiers); Cache.Get generates a chunk the cache does not hold yet, as any reader of the map does.
/// </summary>
public sealed class FrontRoomsLampCircuits
{
    /// <summary>A block's side in cells (12 m); a room of at most RoomCells owned cells is one circuit; a circuit of at most FragmentCells cells joins a neighbour of its zone.</summary>
    public const int BlockCells = 4, RoomCells = 16, FragmentCells = 3;

    const int N = MapGrid.ChunkCells, Blocks = 4, StationCode = -1, NoCode = int.MinValue;

    /// <summary>What a circuit is: one of a chunk's four 4 x 4 blocks, one of a chunk's rooms, or the station. None: no circuit (the default key).</summary>
    public enum Kind : byte { None, Block, Room, Station }

    /// <summary>
    /// A circuit's name: its chunk and its index there (Block: 0-3, (lx / 4) + 2 (ly / 4); Room: the room's index in
    /// MapChunk.rooms), or the one Station key. The default key is None (no circuit).
    /// </summary>
    public readonly struct Key : IEquatable<Key>
    {
        public readonly GridCoord chunk;
        public readonly Kind kind;
        public readonly int index;

        public Key(GridCoord chunk, Kind kind, int index)
        {
            this.chunk = chunk;
            this.kind = kind;
            this.index = index;
        }

        /// <summary>The one station circuit (chunk (0, 0), index 0, whatever chunks its cells lie in).</summary>
        public static readonly Key Station = new Key(default, Kind.Station, 0);

        /// <summary>A circuit (not the default key).</summary>
        public bool Valid => kind != Kind.None;

        /// <summary>One int per circuit of a chunk: a block 0-3, a room 4 + its index, the station -1 (None: int.MinValue).</summary>
        public int Code => kind == Kind.Block ? index : kind == Kind.Room ? Blocks + index : kind == Kind.Station ? StationCode : NoCode;

        public bool Equals(Key other) => kind == other.kind && index == other.index && chunk == other.chunk;
        public override bool Equals(object obj) => obj is Key other && Equals(other);
        public override int GetHashCode() => unchecked((chunk.GetHashCode() * 31 + index) * 5 + (int)kind);
        public static bool operator ==(Key a, Key b) => a.Equals(b);
        public static bool operator !=(Key a, Key b) => !a.Equals(b);
        public override string ToString() =>
            kind == Kind.Station ? "station" : kind == Kind.Block ? "chunk " + chunk + " block " + index : kind == Kind.Room ? "chunk " + chunk + " room " + index : "none";
    }

    // One chunk worked out: what it was worked out from, and each local cell's circuit code (Key.Code).
    sealed class Part
    {
        public FrontRoomsMapCache cache;
        public MapChunk data;
        public int revision, stationRevision;
        public bool station;
        public readonly int[] code = new int[MapGrid.CellsPerChunk];
        public int circuits;
    }

    readonly FrontRoomsMapWorld world;
    readonly Dictionary<GridCoord, Part> parts = new Dictionary<GridCoord, Part>();
    FrontRoomsMapCache cacheSeen;
    // Compute's scratch (a chunk is worked out once per revision, never per frame), and Centre's. A circuit's cells never pass
    // CellsPerChunk (a block or a room lies in one chunk; the station is at most 4 x 4), so the lists made at that size never grow.
    readonly int[] owner = new int[MapGrid.CellsPerChunk];
    readonly List<GridCoord> centreCells = new List<GridCoord>(MapGrid.CellsPerChunk);

    public FrontRoomsLampCircuits(FrontRoomsMapWorld world)
    {
        this.world = world;
    }

    /// <summary>The circuit a cell belongs to (the default key when the map has no cache). Generates the cell's chunk if the cache does not hold it.</summary>
    public Key CircuitOf(GridCoord cell)
    {
        var chunk = MapGrid.ChunkOf(cell);
        var p = Partition(chunk);
        if (p == null) return default;
        var o = MapGrid.ChunkOrigin(chunk);
        return KeyOf(chunk, p.code[MapGrid.LocalIndex(cell.x - o.x, cell.y - o.y)]);
    }

    /// <summary>
    /// The circuit's cells into <paramref name="into"/> (cleared first), in row-major order (y, then x): a block's or a room's within
    /// its chunk, the station's over its footprint. Empty for None, for a block or room left with no cell, and for the station on a
    /// floor without one. Returns how many.
    /// </summary>
    public int CellsOf(Key key, List<GridCoord> into)
    {
        into.Clear();
        if (!key.Valid) return 0;
        if (key.kind == Kind.Station)
        {
            if (world == null || !world.HasStation) return 0;
            var r = world.StationRect;
            for (var y = r.yMin; y < r.yMax; y++)
            for (var x = r.xMin; x < r.xMax; x++)
                into.Add(new GridCoord(x, y));
            return into.Count;
        }
        var p = Partition(key.chunk);
        if (p == null) return 0;
        var code = key.Code;
        var o = MapGrid.ChunkOrigin(key.chunk);
        for (var j = 0; j < N; j++)
        for (var i = 0; i < N; i++)
            if (p.code[MapGrid.LocalIndex(i, j)] == code) into.Add(new GridCoord(o.x + i, o.y + j));
        return into.Count;
    }

    /// <summary>The mean of the circuit's cell centres (world space, on the floor); Vector3.zero for a circuit with no cell.</summary>
    public Vector3 Centre(Key key)
    {
        CellsOf(key, centreCells);
        if (centreCells.Count == 0) return Vector3.zero;
        var sum = Vector3.zero;
        foreach (var c in centreCells) sum += world.CellCenter(c);
        return sum / centreCells.Count;
    }

    // MainOpening's scratch, made at a circuit's most cells (CellsPerChunk) so it never grows inside a caller's frame (the game
    // visual line's shed plans call it in their first slice), and the sides it looks across in order: east, west, north, south.
    readonly List<GridCoord> openingCells = new List<GridCoord>(MapGrid.CellsPerChunk);
    readonly HashSet<GridCoord> openingSet = new HashSet<GridCoord>(MapGrid.CellsPerChunk);
    static readonly GridCoord[] OpeningSides = { new GridCoord(1, 0), new GridCoord(-1, 0), new GridCoord(0, 1), new GridCoord(0, -1) };

    /// <summary>
    /// 游戏视觉's ask for A97 item 7 (2026-12-11; 50_lamp_territory.md 2.4: one emergency unit by a shed circuit's main opening):
    /// the circuit's boundary opening with the most passable width. An opening is an edge, as built (FrontRoomsMapWorld.EffectiveEdge),
    /// between one of the circuit's cells and a cell outside it: a door (ModuleUnits.DoorWidth), an arch (its built span,
    /// ArchWidthBetween) or an open edge (the cell's side, MapGrid.CellSize); open edges side by side on one line of the boundary are
    /// one opening, their widths summed, while nothing meets that line between them (no wall or opening between the two inside cells
    /// or the two outside cells). Windows and walls are not openings, nor an edge into a reserved cell (the start area, X, a pool:
    /// walls to the map's passage), nor one of a reserved cell in the circuit (the start area's north edges and X's EXIT door are
    /// passable as built, never a circuit's opening). Ties go to the first found in the circuit's cell order (row-major: y, then x) and the
    /// sides east, west, north, south. <paramref name="point"/>: the opening's middle on the floor (world; an open run's middle);
    /// <paramref name="inward"/>: horizontal, unit, across the opening into the circuit; <paramref name="width"/>: metres. False
    /// (and zeros) for a circuit with no cell or no opening. Reads the map's edges as they stand; reuses its own lists.
    /// </summary>
    public bool MainOpening(Key key, out Vector3 point, out Vector3 inward, out float width)
    {
        point = Vector3.zero;
        inward = Vector3.zero;
        width = 0f;
        if (world == null || CellsOf(key, openingCells) == 0) return false;
        openingSet.Clear();
        foreach (var c in openingCells) openingSet.Add(c);
        foreach (var c in openingCells)
            foreach (var side in OpeningSides)
            {
                var n = new GridCoord(c.x + side.x, c.y + side.y);
                if (!Opening(c, n, out var kind, out var w)) continue;
                var from = world.CrossingPoint(c, n);
                var to = from;
                if (kind == EdgeKind.Open)
                {
                    // An open run along the boundary line counts once, from its first cell in cell order (south or west end).
                    var along = side.x != 0 ? new GridCoord(0, 1) : new GridCoord(1, 0);
                    var before = new GridCoord(c.x - along.x, c.y - along.y);
                    if (OpenAcross(before, side) && JoinsAlong(before, c, side)) continue;
                    var last = c;
                    while (true)
                    {
                        var next = new GridCoord(last.x + along.x, last.y + along.y);
                        if (!OpenAcross(next, side) || !JoinsAlong(last, next, side)) break;
                        w += MapGrid.CellSize;
                        last = next;
                    }
                    to = world.CrossingPoint(last, new GridCoord(last.x + side.x, last.y + side.y));
                }
                if (w <= width + 1e-4f) continue;
                width = w;
                point = (from + to) * .5f;
                var into = world.CellCenter(c) - world.CellCenter(n);
                into.y = 0f;
                inward = into.normalized;
            }
        return width > 0f;
    }

    // An opening between a circuit cell and the cell across one of its sides: its kind and its passable width (none: false).
    bool Opening(GridCoord inside, GridCoord outside, out EdgeKind kind, out float width)
    {
        kind = EdgeKind.Wall;
        width = 0f;
        if (openingSet.Contains(outside) || world.IsReserved(outside) || world.IsReserved(inside)) return false;
        kind = world.EffectiveEdge(inside, outside);
        switch (kind)
        {
            case EdgeKind.Door: width = ModuleUnits.DoorWidth; return true;
            case EdgeKind.Arch: width = world.ArchWidthBetween(inside, outside); return width > 0f;
            case EdgeKind.Open: width = MapGrid.CellSize; return true;
            default: return false;
        }
    }

    // Two open edges side by side (prev and next along the boundary line, both across side) are one opening only when nothing meets
    // the line at their shared corner: the edge between the two inside cells and the one between the two outside cells are open.
    bool JoinsAlong(GridCoord prev, GridCoord next, GridCoord side) =>
        world.EffectiveEdge(prev, next) == EdgeKind.Open
        && world.EffectiveEdge(new GridCoord(prev.x + side.x, prev.y + side.y), new GridCoord(next.x + side.x, next.y + side.y)) == EdgeKind.Open;

    // A circuit cell whose edge across side is an open opening (an open run's member).
    bool OpenAcross(GridCoord cell, GridCoord side) =>
        openingSet.Contains(cell) && Opening(cell, new GridCoord(cell.x + side.x, cell.y + side.y), out var kind, out _) && kind == EdgeKind.Open;

    /// <summary>Tools and tests: how many circuits the chunk holds (the station not counted), worked out now if it is not yet.</summary>
    public int CircuitsIn(GridCoord chunk)
    {
        var p = Partition(chunk);
        return p != null ? p.circuits : 0;
    }

    /// <summary>Tools and tests: the chunks worked out and kept now.</summary>
    public int CachedChunks => parts.Count;

    /// <summary>Forget every chunk (a floor change; the next read works each out again).</summary>
    public void Clear()
    {
        parts.Clear();
        cacheSeen = null;
    }

    /// <summary>Forget one chunk (its revisit shift): the next read works it out again.</summary>
    public void Invalidate(GridCoord chunk) => parts.Remove(chunk);

    static Key KeyOf(GridCoord chunk, int code) =>
        code == StationCode ? Key.Station : code < Blocks ? new Key(chunk, Kind.Block, code) : new Key(chunk, Kind.Room, code - Blocks);

    // The chunk's partition, worked out again when the cache, the chunk's revision or data, or the station changed.
    Part Partition(GridCoord chunk)
    {
        var cache = world != null ? world.Cache : null;
        if (cache == null) return null;
        if (cache != cacheSeen)
        {
            parts.Clear();
            cacheSeen = cache;
        }
        var revision = cache.RevisionOf(chunk);
        var stationRevision = world.StationRevision;
        var station = world.HasStation;
        if (!cache.TryGetGenerated(chunk, out var data)) data = cache.Get(chunk);
        if (parts.TryGetValue(chunk, out var p) && p.cache == cache && p.data == data && p.revision == revision
            && p.stationRevision == stationRevision && p.station == station) return p;
        if (p == null)
        {
            p = new Part();
            parts[chunk] = p;
        }
        p.cache = cache;
        p.data = data;
        p.revision = revision;
        p.stationRevision = stationRevision;
        p.station = station;
        Compute(p, chunk, data);
        return p;
    }

    void Compute(Part p, GridCoord chunk, MapChunk data)
    {
        var code = p.code;
        var o = MapGrid.ChunkOrigin(chunk);
        var hasStation = world.HasStation;
        // Blocks, and the station's cells over them.
        for (var j = 0; j < N; j++)
        for (var i = 0; i < N; i++)
        {
            var k = MapGrid.LocalIndex(i, j);
            code[k] = hasStation && world.InStation(new GridCoord(o.x + i, o.y + j)) ? StationCode : i / BlockCells + 2 * (j / BlockCells);
        }
        // Rooms: each cell's last room (later rooms win overlaps).
        var rooms = data.rooms ?? Array.Empty<CellRect>();
        for (var k = 0; k < owner.Length; k++) owner[k] = -1;
        for (var r = 0; r < rooms.Length; r++)
        {
            var rect = rooms[r];
            for (var y = Mathf.Max(0, rect.y); y < Mathf.Min(N, rect.y + rect.h); y++)
            for (var x = Mathf.Max(0, rect.x); x < Mathf.Min(N, rect.x + rect.w); x++)
                owner[MapGrid.LocalIndex(x, y)] = r;
        }
        for (var r = 0; r < rooms.Length; r++)
        {
            int owned = 0;
            var tall = false;
            for (var k = 0; k < owner.Length; k++)
            {
                if (owner[k] != r || code[k] == StationCode) continue;
                owned++;
                if (data.height[k] == ZoneHeight.Tall) tall = true;
            }
            if (owned == 0 || (!tall && owned > RoomCells)) continue;
            for (var k = 0; k < owner.Length; k++)
                if (owner[k] == r && code[k] != StationCode) code[k] = Blocks + r;
        }
        Merge(code, data.zone, Blocks + rooms.Length);
        // How many circuits (tools): the distinct codes left, the station apart.
        var circuits = 0;
        for (var c = 0; c < Blocks + rooms.Length; c++)
            if (Array.IndexOf(code, c) >= 0) circuits++;
        p.circuits = circuits;
    }

    // Small circuits (1-3 cells) join the first same-zone neighbour, in a fixed order, until none can.
    static void Merge(int[] code, GridCoord[] zone, int codes)
    {
        bool merged;
        do
        {
            merged = false;
            for (var c = 0; c < codes && !merged; c++)
            {
                var n = 0;
                for (var k = 0; k < code.Length; k++) if (code[k] == c) n++;
                if (n == 0 || n > FragmentCells) continue;
                var into = Neighbour(code, zone, c);
                if (into == NoCode) continue;
                for (var k = 0; k < code.Length; k++) if (code[k] == c) code[k] = into;
                merged = true;
            }
        }
        while (merged);
    }

    // The first circuit (not c, not the station) beside a cell of c in the same zone: c's cells row by row, each cell's east,
    // west, north and south neighbour inside the chunk. NoCode when there is none.
    static int Neighbour(int[] code, GridCoord[] zone, int c)
    {
        for (var j = 0; j < N; j++)
        for (var i = 0; i < N; i++)
        {
            var k = MapGrid.LocalIndex(i, j);
            if (code[k] != c) continue;
            for (var d = 0; d < 4; d++)
            {
                int ni = i + (d == 0 ? 1 : d == 1 ? -1 : 0), nj = j + (d == 2 ? 1 : d == 3 ? -1 : 0);
                if (ni < 0 || ni >= N || nj < 0 || nj >= N) continue;
                var nk = MapGrid.LocalIndex(ni, nj);
                var t = code[nk];
                if (t == c || t == StationCode || zone[nk] != zone[k]) continue;
                return t;
            }
        }
        return NoCode;
    }
}
