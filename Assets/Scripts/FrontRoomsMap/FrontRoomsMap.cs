using System;
using System.Collections.Generic;

namespace FrontRooms.Map
{
    /// <summary>What separates two neighbouring cells.</summary>
    public enum EdgeKind : byte { Open, Arch, Wall, Door, Window }

    /// <summary>
    /// Ceiling class of a zone. Where two heights meet, the taller side decides
    /// the exit: a door into a standard zone, a window into a tall one.
    /// </summary>
    public enum ZoneHeight : byte { Low, Standard, Tall }

    /// <summary>
    /// What a zone is dressed as: Level 0 paper and carpet, or a Level 4 office. Appended (structures scene, RULES 5b; s67_pool
    /// C1): the pool family's club, level and dark zone. Nothing generates them: they exist only where a pool plan forces
    /// them (FrontRoomsMapCache.SetPool, which only a map on a profile with poolFamily accepts), and every existing test of
    /// Office or Level0 reads them as not-Office, that is as Level 0.
    /// </summary>
    public enum ZoneTheme : byte { Level0, Office, PoolClub, PoolLevel, PoolDark }

    /// <summary>A rectangle of cells inside one chunk, in local cell coordinates.</summary>
    [Serializable]
    public struct CellRect
    {
        public int x, y, w, h;
        public CellRect(int x, int y, int w, int h) { this.x = x; this.y = y; this.w = w; this.h = h; }
        public bool Overlaps(CellRect o) => x < o.x + o.w && o.x < x + w && y < o.y + o.h && o.y < y + h;
        public bool Contains(int cx, int cy) => cx >= x && cx < x + w && cy >= y && cy < y + h;
    }

    [Serializable]
    public struct GridCoord : IEquatable<GridCoord>
    {
        public int x;
        public int y;

        public GridCoord(int x, int y) { this.x = x; this.y = y; }

        public bool Equals(GridCoord other) => x == other.x && y == other.y;
        public override bool Equals(object obj) => obj is GridCoord other && Equals(other);
        public override int GetHashCode() => unchecked(x * 73856093 ^ y * 19349663);
        public static bool operator ==(GridCoord a, GridCoord b) => a.Equals(b);
        public static bool operator !=(GridCoord a, GridCoord b) => !a.Equals(b);
        public static GridCoord operator +(GridCoord a, GridCoord b) => new GridCoord(a.x + b.x, a.y + b.y);
        public override string ToString() => "(" + x + ", " + y + ")";
    }

    /// <summary>
    /// World layout of the map. A cell is a 3 m square, one corridor wide; a
    /// chunk is 8 x 8 cells (24 m) and is the unit that is built and dropped
    /// around the player. Cell (x, y) covers world X [3x, 3x+3) and Z [3y, 3y+3).
    /// </summary>
    public static class MapGrid
    {
        public const float CellSize = 3f;
        public const int ChunkCells = 8;
        public const int CellsPerChunk = ChunkCells * ChunkCells;
        public const float ChunkSize = CellSize * ChunkCells;

        public static int FloorDiv(int a, int b) => a >= 0 ? a / b : -((-a + b - 1) / b);
        public static GridCoord ChunkOf(GridCoord cell) => new GridCoord(FloorDiv(cell.x, ChunkCells), FloorDiv(cell.y, ChunkCells));
        public static GridCoord ChunkOrigin(GridCoord chunk) => new GridCoord(chunk.x * ChunkCells, chunk.y * ChunkCells);
        public static int LocalIndex(int i, int j) => i + j * ChunkCells;

        public static float CeilingHeight(ZoneHeight height)
        {
            switch (height)
            {
                case ZoneHeight.Low: return 2.4f;
                case ZoneHeight.Tall: return 5.4f;
                default: return 2.9f;
            }
        }

        public static bool Passable(EdgeKind kind) => kind != EdgeKind.Wall;

        /// <summary>
        /// An edge's id: the lower (west or south) cell and the direction, as FrontRoomsMapWorld.EdgeId. The key of
        /// FrontRoomsMapGenerator.BorderOverride and of the start group's carve (FrontRoomsMapCarve).
        /// </summary>
        public static long EdgeId(GridCoord a, GridCoord b)
        {
            if (b.x < a.x || b.y < a.y) { var t = a; a = b; b = t; }
            var dir = b.x > a.x ? 1L : 0L;
            return ((long)a.x << 33) ^ ((long)(a.y & 0x7fffffff) << 1) ^ dir;
        }
    }

    /// <summary>Designer-facing generation numbers. Every value is a share or a chance from 0 to 1 unless it is a cell count.</summary>
    [Serializable]
    public sealed class MapSettings
    {
        public int seed = 20261001;

        // Zone heights. The design plan raises the tall share with each tier.
        public float lowShare = .35f;
        public float standardShare = .55f;
        public float tallShare = .10f;

        // Each chunk is first carved as a maze: a random spanning tree whose
        // edges are never walls. This share of the maze edges becomes a
        // doorless doorway; the rest stay open corridor.
        public float lowDoorway = .25f, standardDoorway = .30f, tallDoorway = .10f;

        // Every other edge inside a zone is a wall, a doorway or open, in that
        // order. Standard zones are the Level 0 maze, low zones leak, tall
        // zones are halls.
        public float lowWall = .50f, lowArch = .20f;
        public float standardWall = .82f, standardArch = .10f;
        public float tallWall = .30f, tallArch = .10f;

        // Rooms carved into each chunk on top of the maze, sized in cells.
        public int lowRooms = 2, lowRoomMin = 2, lowRoomMax = 3;
        public int standardRooms = 2, standardRoomMin = 2, standardRoomMax = 4;
        public int tallRooms = 1, tallRoomMin = 5, tallRoomMax = 7;

        // Where the ceiling height changes, an edge is a wall unless it is the
        // required connection or this roll opens it as a door or window.
        public float borderOpening = .15f;

        // Columns stand on a world 6 m structural grid (cell corners whose
        // indices are both even), only inside carved rooms of at least
        // columnMinRoomCells on both sides, never in Low zones or corridors.
        // A room that qualifies rolls once; if it hits, every grid corner
        // inside it gets a column. Level 0 rooms take 0.6 m columns; Office
        // rooms and tall halls 0.9 m, Office ones joined by bulkheads.
        public int columnMinRoomCells = 3;
        public float level0ColumnRooms = .25f, officeColumnRooms = .75f, tallColumnHalls = .7f;

        // Share of standard-height zones dressed as a Level 4 office.
        public float officeShare = .3f;

        // Room modules (Level Designer): the chance that a carved room which a
        // module fits (same height and theme, small enough, tier in range) is
        // replaced by one, chosen by weight. The modules come from the level
        // profile; see FrontRoomsMapGenerator.Modules.
        public float moduleChance = .3f;
        // The base module tier: a chunk generated while the run is at tier t
        // takes the modules whose tier range holds moduleTier + t - 1.
        public int moduleTier = 0;

        // Rooms that end at doorways (Red 2026-12-20; FrontRoomsMapRooms.cs). On, a room (cells joined by open floor) holds at
        // most roomCells cells, its passages to the next room are doorways, and no doorway stands inside it; a room under
        // roomMinCells joins a neighbour. A Tall hall is its whole zone. Off: the map as before.
        public bool doorRooms = false;
        public int roomCells = 54, roomMinCells = 8;
        // The share of chunk borders with a room across them, half of it at most on each side.
        public float roomBridges = .7f;
        // Doorways between the same two rooms, at most (0: every one), and the share of the old map's doorways inside a room
        // (they end nothing) that become wall; the rest become open floor.
        public int doorsPerPair = 2;
        public float roomIdleWall = .5f;

        public MapSettings Clone() => (MapSettings)MemberwiseClone();
    }

    /// <summary>
    /// A zone is the set of cells nearest to one site. Every chunk owns exactly
    /// one site, so a zone is named by the chunk its site lies in.
    /// </summary>
    [Serializable]
    public struct ZoneInfo
    {
        public GridCoord id;
        public ZoneHeight height;
        public ZoneTheme theme;
        public float siteX;
        public float siteZ;
    }

    /// <summary>
    /// One generated chunk. East[i + j*8] separates local cell (i, j) from
    /// (i+1, j); North[i + j*8] separates (i, j) from (i, j+1). Index 7 of a
    /// row or column is the chunk border, and West/South repeat the borders
    /// owned by the neighbours so a chunk can be drawn or walked on its own.
    /// </summary>
    [Serializable]
    public sealed class MapChunk
    {
        public GridCoord coord;
        public int revision;
        // The run's difficulty tier when this chunk's coordinate was first generated (1 = base).
        // Kept with the chunk, so a rebuild is identical, and kept by the cache for the
        // coordinate, so a revisit shift keeps it too (D6; V1, 2026-10-29).
        public int tier = 1;
        public GridCoord[] zone = new GridCoord[MapGrid.CellsPerChunk];
        public ZoneHeight[] height = new ZoneHeight[MapGrid.CellsPerChunk];
        public EdgeKind[] east = new EdgeKind[MapGrid.CellsPerChunk];
        public EdgeKind[] north = new EdgeKind[MapGrid.CellsPerChunk];
        public EdgeKind[] west = new EdgeKind[MapGrid.ChunkCells];
        public EdgeKind[] south = new EdgeKind[MapGrid.ChunkCells];
        // Corners (0..8, 0..8), index i + j*9; corner (i, j) is the south-west
        // corner of local cell (i, j). Columns only stand strictly inside
        // rooms, so border corners never carry one.
        public bool[] pillar = new bool[(MapGrid.ChunkCells + 1) * (MapGrid.ChunkCells + 1)];
        // Per corner, for columns: ColumnLarge (0.9 m, else 0.6 m), and
        // ColumnBeamEast / ColumnBeamNorth for a bulkhead to the next column
        // on the 6 m grid (two corners on).
        public byte[] pillarStyle = new byte[(MapGrid.ChunkCells + 1) * (MapGrid.ChunkCells + 1)];
        public const byte ColumnLarge = 1, ColumnBeamEast = 2, ColumnBeamNorth = 4;
        // The key of the zone whose site lies in this chunk. Tall zones are left
        // through windows and carry no key.
        public bool hasKey;
        public GridCoord keyCell;
        // The cell nearest the zone's site (PlaceKey); keyCell differs only when a module's key spot takes the key.
        public GridCoord keySiteCell;
        // A module's key spot (PlaceKeySpot): the key lies there instead of at its cell's centre.
        // Chunk-local metres from the chunk's south-west corner; y above the floor; yaw in degrees.
        public bool keySpot;
        public float keyX, keyZ, keyY, keyYaw;
        public string keyHost;
        public ZoneInfo ownZone;
        // Rooms carved on top of the maze, in carving order. A later room can
        // overlap an earlier one.
        public CellRect[] rooms = new CellRect[0];
        // Per room: the authored module stamped there (RoomModuleStamp), or null for a generated room.
        public RoomModuleData[] roomModules = new RoomModuleData[0];
        // Per cell (i + j*8): a lamp a module set; Auto rolls it from the seed.
        public ModuleLamp[] lamp = new ModuleLamp[MapGrid.CellsPerChunk];
        // Pool family (structures scene; s67_pool C2): per cell (i + j*8) the water, floor and connector a pool plan wrote,
        // and its edge records by MapGrid.EdgeId (in the chunk of the edge's west or south cell). Null with no pool plan.
        [NonSerialized] public ModuleCell[] pool;
        [NonSerialized] public Dictionary<long, ModuleEdgeRecord> poolEdges;

        /// <summary>The module stamped as room r, or null.</summary>
        public RoomModuleData ModuleOf(int r) => roomModules != null && r >= 0 && r < roomModules.Length ? roomModules[r] : null;

        public GridCoord Origin => MapGrid.ChunkOrigin(coord);

        /// <summary>
        /// True when no later room overlaps room r. Later rooms win overlaps,
        /// so only such a room is one open rectangle: an earlier rect keeps
        /// maze edges (walls, arches) where a later one cut into it.
        /// </summary>
        public bool RoomIntact(int r)
        {
            for (var k = r + 1; k < rooms.Length; k++)
                if (rooms[r].Overlaps(rooms[k])) return false;
            return true;
        }
        public GridCoord Cell(int i, int j) => new GridCoord(coord.x * MapGrid.ChunkCells + i, coord.y * MapGrid.ChunkCells + j);
    }

    static class MapHash
    {
        public const int SiteX = 11, SiteZ = 13, Height = 17, EdgeEast = 23, EdgeNorth = 29,
            GateEast = 31, GateNorth = 37, Tree = 41, Pillar = 43, ZoneTint = 47, Rooms = 53, Theme = 59, Columns = 61,
            Modules = 67, ModulePick = 71, ModuleSpot = 73,
            // 79, 83: the EXIT planner's; 89, 97: the map world's.
            RoomEast = 101, RoomNorth = 103;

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

        public static uint Hash(int seed, int a, int b, int salt, int revision = 0)
        {
            unchecked
            {
                var h = Mix((uint)seed ^ 0x9e3779b9u);
                h = Mix(h ^ (uint)a * 0x85ebca6bu);
                h = Mix(h ^ (uint)b * 0xc2b2ae35u);
                h = Mix(h ^ (uint)salt * 0x27d4eb2fu);
                h = Mix(h ^ (uint)revision * 0x165667b1u);
                return h;
            }
        }

        public static float Unit(uint h) => (h >> 8) * (1f / 16777216f);
    }

    /// <summary>
    /// Deterministic, infinite map. Everything that two chunks share (zones,
    /// heights, border edges) is a pure function of the seed and world
    /// coordinates, so neighbours agree no matter which is built first. A
    /// chunk's revision only reshuffles its own interior walls, rooms and
    /// columns, which is how a dropped chunk can come back shifted.
    /// </summary>
    public sealed partial class FrontRoomsMapGenerator
    {
        readonly MapSettings settings;
        readonly Dictionary<GridCoord, ZoneInfo> zones = new Dictionary<GridCoord, ZoneInfo>();
        readonly Dictionary<GridCoord, GridCoord> cellZone = new Dictionary<GridCoord, GridCoord>();
        // C33: each Tall zone's one arch to a lower zone, by zone id (TallExit).
        readonly Dictionary<GridCoord, TallExitEdge> tallExits = new Dictionary<GridCoord, TallExitEdge>();
        struct TallExitEdge { public bool found; public GridCoord a, b; }
        // How far round a Tall zone's site cell TallExit looks: the 5 x 5 chunks round the site hold every cell of the zone (PlaceKey).
        const int TallExitRings = 3 * MapGrid.ChunkCells;
        readonly int[] stack = new int[MapGrid.CellsPerChunk];
        readonly bool[] visited = new bool[MapGrid.CellsPerChunk];
        readonly int[] choices = new int[4];
        readonly byte[] room = new byte[MapGrid.CellsPerChunk];

        // Every module the generator may place, normalised, in each allowed turn: [module][quarter turns], null where not allowed.
        readonly List<RoomModuleData[]> modules = new List<RoomModuleData[]>();

        /// <param name="moduleLibrary">Room modules it may place into carved rooms (in a stable order: the choice depends on it). Copied.</param>
        public FrontRoomsMapGenerator(MapSettings settings, IReadOnlyList<RoomModuleData> moduleLibrary = null)
        {
            this.settings = (settings ?? new MapSettings()).Clone();
            if (moduleLibrary == null) return;
            foreach (var source in moduleLibrary)
            {
                if (source == null) continue;
                var m = source.Clone();
                m.Normalize();
                if (m.weight <= 0f) continue;
                var turns = new RoomModuleData[4];
                turns[0] = m;
                if (m.allowRotate)
                    for (var t = 1; t < 4; t++) turns[t] = m.Rotated(t);
                modules.Add(turns);
            }
        }

        /// <summary>How many modules the generator may place.</summary>
        public int ModuleCount => modules.Count;

        public int Seed => settings.seed;
        public MapSettings Settings => settings.Clone();

        /// <summary>
        /// Chunk-border edges forced by the floor-1 start group's carve (A26), by MapGrid.EdgeId, or null. BorderEdge
        /// returns these first, so both chunks' copies, FrontRoomsMapWorld.EdgeNoGenerate and the validator's border
        /// checks agree with the carve. Set and cleared by FrontRoomsMapCache.SetCarve / ClearCarve only.
        /// </summary>
        public IReadOnlyDictionary<long, EdgeKind> BorderOverride { get; set; }

        /// <summary>
        /// Run! (CR-1): the chunk-border edges inside a planned Run! corridor (the one border its 9 cells cross, Open), by
        /// MapGrid.EdgeId, or null (runRooms off). Read after BorderOverride. Set and cleared by FrontRoomsMapCache.SetRunRooms only.
        /// </summary>
        public IReadOnlyDictionary<long, EdgeKind> RunBorderOverride { get; set; }

        /// <summary>The zone whose site lies in this chunk.</summary>
        public ZoneInfo Zone(GridCoord siteChunk)
        {
            if (zones.TryGetValue(siteChunk, out var zone)) return zone;
            var seed = settings.seed;
            zone.id = siteChunk;
            // Keep sites off the chunk edge so zones do not collapse into slivers.
            zone.siteX = (siteChunk.x + .15f + .7f * MapHash.Unit(MapHash.Hash(seed, siteChunk.x, siteChunk.y, MapHash.SiteX))) * MapGrid.ChunkSize;
            zone.siteZ = (siteChunk.y + .15f + .7f * MapHash.Unit(MapHash.Hash(seed, siteChunk.x, siteChunk.y, MapHash.SiteZ))) * MapGrid.ChunkSize;
            var roll = MapHash.Unit(MapHash.Hash(seed, siteChunk.x, siteChunk.y, MapHash.Height));
            var total = Math.Max(1e-4f, settings.lowShare + settings.standardShare + settings.tallShare);
            roll *= total;
            zone.height = roll < settings.lowShare ? ZoneHeight.Low
                : roll < settings.lowShare + settings.standardShare ? ZoneHeight.Standard
                : ZoneHeight.Tall;
            zone.theme = zone.height == ZoneHeight.Standard && MapHash.Unit(MapHash.Hash(seed, siteChunk.x, siteChunk.y, MapHash.Theme)) < settings.officeShare
                ? ZoneTheme.Office : ZoneTheme.Level0;
            zones[siteChunk] = zone;
            return zone;
        }

        /// <summary>The zone a cell belongs to: the nearest site to the cell centre.</summary>
        public ZoneInfo ZoneOf(GridCoord cell)
        {
            // Pool family (FrontRoomsMapPool.cs): a pool plan's cells take its synthetic zones; null with no plan.
            if (zoneOverride != null && zoneOverride.TryGetValue(cell, out var forced)) return forced;
            if (cellZone.TryGetValue(cell, out var id)) return Zone(id);
            var chunk = MapGrid.ChunkOf(cell);
            var cx = (cell.x + .5f) * MapGrid.CellSize;
            var cz = (cell.y + .5f) * MapGrid.CellSize;
            var best = float.MaxValue;
            var bestId = chunk;
            // A cell's own site is at most ~34 m away; anything two chunks out
            // starts 24 m away, so a 5 x 5 search can never miss the nearest.
            for (var dy = -2; dy <= 2; dy++)
            for (var dx = -2; dx <= 2; dx++)
            {
                var candidate = Zone(new GridCoord(chunk.x + dx, chunk.y + dy));
                var ex = candidate.siteX - cx;
                var ez = candidate.siteZ - cz;
                var d = ex * ex + ez * ez;
                if (d < best - 1e-4f || (Math.Abs(d - best) <= 1e-4f && Less(candidate.id, bestId)))
                {
                    best = d;
                    bestId = candidate.id;
                }
            }
            cellZone[cell] = bestId;
            return Zone(bestId);
        }

        public ZoneHeight HeightOf(GridCoord cell) => ZoneOf(cell).height;

        /// <summary>
        /// C33 (Red, 2026-10-29, 系统设计 chat: "选 2，改地图生成规则：每个高层区至少要有一扇门或一个拱口通向别的区域"): the
        /// one edge of a Tall zone that is an arch to a lower zone, so every Tall hall is on the walking route and the
        /// wall arrows reach it; its windows stay a second way in (pry or break). It is the zone's cell nearest its site
        /// that has a lower neighbour, scanned ring by ring round the site cell (rows from the south, cells from the west;
        /// per cell +x, +z, -x, -z). A function of the seed alone, so shifts, rebuilds and other floors' caches agree.
        /// False for a zone that is not Tall, or a Tall zone walled in by other Tall zones (it opens into them as one height).
        /// </summary>
        public bool TallExit(GridCoord zoneId, out GridCoord a, out GridCoord b)
        {
            if (!tallExits.TryGetValue(zoneId, out var exit))
            {
                var zone = Zone(zoneId);
                if (zone.height == ZoneHeight.Tall)
                {
                    var site = new GridCoord((int)Math.Floor(zone.siteX / MapGrid.CellSize), (int)Math.Floor(zone.siteZ / MapGrid.CellSize));
                    for (var r = 0; r <= TallExitRings && !exit.found; r++)
                    for (var dy = -r; dy <= r && !exit.found; dy++)
                    for (var dx = -r; dx <= r && !exit.found; dx++)
                    {
                        if (Math.Max(Math.Abs(dx), Math.Abs(dy)) != r) continue;
                        var cell = new GridCoord(site.x + dx, site.y + dy);
                        if (ZoneOf(cell).id != zoneId) continue;
                        for (var k = 0; k < 4 && !exit.found; k++)
                        {
                            var next = k == 0 ? new GridCoord(cell.x + 1, cell.y) : k == 1 ? new GridCoord(cell.x, cell.y + 1)
                                : k == 2 ? new GridCoord(cell.x - 1, cell.y) : new GridCoord(cell.x, cell.y - 1);
                            if (HeightOf(next) == ZoneHeight.Tall) continue;
                            exit.found = true;
                            exit.a = cell;
                            exit.b = next;
                        }
                    }
                }
                tallExits[zoneId] = exit;
            }
            a = exit.a;
            b = exit.b;
            return exit.found;
        }

        /// <summary>C33: the edge a-b is a Tall zone's arch to a lower zone (TallExit), from either side.</summary>
        public bool IsTallExit(GridCoord a, GridCoord b)
        {
            // Pool family: a pool plan's edges are its own (null with no plan).
            if (zoneOverride != null && (zoneOverride.ContainsKey(a) || zoneOverride.ContainsKey(b))) return false;
            var ha = HeightOf(a);
            var hb = HeightOf(b);
            if (ha == hb || (ha != ZoneHeight.Tall && hb != ZoneHeight.Tall)) return false;
            var tall = ha == ZoneHeight.Tall ? a : b;
            if (!TallExit(ZoneOf(tall).id, out var ea, out var eb)) return false;
            return (ea == a && eb == b) || (ea == b && eb == a);
        }

        static bool Less(GridCoord a, GridCoord b) => a.x < b.x || (a.x == b.x && a.y < b.y);

        /// <summary>
        /// An edge on a chunk border, between a cell and its east or north
        /// neighbour in the next chunk. Each border has one required opening,
        /// so every chunk always connects to all four neighbours.
        /// </summary>
        public EdgeKind BorderEdge(GridCoord cell, bool east)
        {
            // A26: the carve's forced border edges come first (BorderOverride).
            if (BorderOverride != null && BorderOverride.TryGetValue(MapGrid.EdgeId(cell, east ? new GridCoord(cell.x + 1, cell.y) : new GridCoord(cell.x, cell.y + 1)), out var forced))
                return forced;
            // Run! (CR-1): a planned corridor's crossing edge (null while runRooms is off).
            if (RunBorderOverride != null && RunBorderOverride.TryGetValue(MapGrid.EdgeId(cell, east ? new GridCoord(cell.x + 1, cell.y) : new GridCoord(cell.x, cell.y + 1)), out var run))
                return run;
            // Pool family: a pool plan's border edges, so both chunks' copies agree (null with no plan).
            if (poolBorders != null && poolBorders.TryGetValue(MapGrid.EdgeId(cell, east ? new GridCoord(cell.x + 1, cell.y) : new GridCoord(cell.x, cell.y + 1)), out var poolEdge))
                return poolEdge;
            return settings.doorRooms ? BorderRoomEdge(cell, east) : BorderRoll(cell, east);
        }

        /// <summary>The map's own roll for a chunk-border edge: the gate always a passage, every other edge by its zone's grammar.</summary>
        EdgeKind BorderRoll(GridCoord cell, bool east)
        {
            var chunk = MapGrid.ChunkOf(cell);
            var local = east ? cell.y - chunk.y * MapGrid.ChunkCells : cell.x - chunk.x * MapGrid.ChunkCells;
            var other = east ? new GridCoord(cell.x + 1, cell.y) : new GridCoord(cell.x, cell.y + 1);
            var roll = MapHash.Unit(MapHash.Hash(settings.seed, cell.x, cell.y, east ? MapHash.EdgeEast : MapHash.EdgeNorth));
            return Resolve(cell, other, local == BorderGate(chunk, east), false, roll);
        }

        /// <summary>The required opening of a chunk's east or north border: the local row (east) or column (north).</summary>
        int BorderGate(GridCoord chunk, bool east) =>
            (int)(MapHash.Hash(settings.seed, chunk.x, chunk.y, east ? MapHash.GateEast : MapHash.GateNorth) % MapGrid.ChunkCells);

        EdgeKind Resolve(GridCoord a, GridCoord b, bool required, bool inRoom, float roll)
        {
            var ha = HeightOf(a);
            var hb = HeightOf(b);
            if (ha != hb)
            {
                if (IsTallExit(a, b)) return EdgeKind.Arch;
                var exit = ha == ZoneHeight.Tall || hb == ZoneHeight.Tall ? EdgeKind.Window : EdgeKind.Door;
                return required || roll < settings.borderOpening ? exit : EdgeKind.Wall;
            }
            if (inRoom) return EdgeKind.Open;
            Grammar(ha, out var doorway, out var wall, out var arch);
            if (required) return roll < doorway ? EdgeKind.Arch : EdgeKind.Open;
            return roll < wall ? EdgeKind.Wall : roll < wall + arch ? EdgeKind.Arch : EdgeKind.Open;
        }

        void Grammar(ZoneHeight height, out float doorway, out float wall, out float arch)
        {
            switch (height)
            {
                case ZoneHeight.Low: doorway = settings.lowDoorway; wall = settings.lowWall; arch = settings.lowArch; break;
                case ZoneHeight.Tall: doorway = settings.tallDoorway; wall = settings.tallWall; arch = settings.tallArch; break;
                default: doorway = settings.standardDoorway; wall = settings.standardWall; arch = settings.standardArch; break;
            }
        }

        void Rooms(ZoneHeight height, out int count, out int min, out int max)
        {
            switch (height)
            {
                case ZoneHeight.Low: count = settings.lowRooms; min = settings.lowRoomMin; max = settings.lowRoomMax; break;
                case ZoneHeight.Tall: count = settings.tallRooms; min = settings.tallRoomMin; max = settings.tallRoomMax; break;
                default: count = settings.standardRooms; min = settings.standardRoomMin; max = settings.standardRoomMax; break;
            }
            min = Math.Max(1, Math.Min(min, MapGrid.ChunkCells));
            max = Math.Max(min, Math.Min(max, MapGrid.ChunkCells));
        }

        /// <summary>
        /// True when every cell of the rect has the same ceiling height and
        /// theme. A room may straddle two zones; if they match it is still
        /// one space (the edges between them resolve as open room edges).
        /// </summary>
        public bool Uniform(MapChunk chunk, CellRect rect)
        {
            var first = ZoneOf(chunk.Cell(rect.x, rect.y));
            for (var y = rect.y; y < rect.y + rect.h; y++)
            for (var x = rect.x; x < rect.x + rect.w; x++)
            {
                var zone = ZoneOf(chunk.Cell(x, y));
                if (zone.height != first.height || zone.theme != first.theme) return false;
            }
            return true;
        }

        /// <summary>
        /// Room modules into carved rooms. Each generated room that is one open
        /// space rolls moduleChance; if it hits, one module that fits it (same
        /// height and theme, tier in range, small enough in some allowed turn)
        /// is chosen by weight, turned, placed at a hashed spot inside the room
        /// and stamped (RoomModuleStamp). Everything is a function of the seed,
        /// the chunk and its revision, so a rebuilt chunk gets the same rooms.
        /// </summary>
        void PlaceModules(MapChunk chunk, int revision)
        {
            if (modules.Count == 0 || settings.moduleChance <= 0f) return;
            var seed = settings.seed;
            var generated = chunk.rooms.Length;
            // The base module tier, raised with the run's tier when this chunk was generated.
            var moduleTier = settings.moduleTier + chunk.tier - 1;
            var fits = new List<(RoomModuleData m, float w)>();
            for (var r = 0; r < generated; r++)
            {
                // A module stamped into an earlier room may have cut into this one.
                if (!chunk.RoomIntact(r) || chunk.ModuleOf(r) != null) continue;
                var rect = chunk.rooms[r];
                if (!Uniform(chunk, rect)) continue;
                if (MapHash.Unit(MapHash.Hash(seed, chunk.coord.x * 16 + r, chunk.coord.y, MapHash.Modules, revision)) >= settings.moduleChance) continue;
                var zone = ZoneOf(chunk.Cell(rect.x, rect.y));
                fits.Clear();
                var total = 0f;
                foreach (var turns in modules)
                {
                    var m = turns[0];
                    if (m.height != zone.height || m.theme != zone.theme || moduleTier < m.minTier || moduleTier > m.maxTier) continue;
                    // Run! (CR-1): a Corridor module is the map's to plan (FrontRoomsRunRooms), never a carved room's.
                    if (m.placement != ModulePlacement.Room) continue;
                    // Every allowed turn that fits counts once; the module's weight is shared between them.
                    var count = 0;
                    foreach (var turned in turns) if (turned != null && turned.width <= rect.w && turned.depth <= rect.h) count++;
                    if (count == 0) continue;
                    foreach (var turned in turns)
                    {
                        if (turned == null || turned.width > rect.w || turned.depth > rect.h) continue;
                        fits.Add((turned, m.weight / count));
                        total += m.weight / count;
                    }
                }
                if (fits.Count == 0) continue;
                var pick = MapHash.Unit(MapHash.Hash(seed, chunk.coord.x * 16 + r, chunk.coord.y, MapHash.ModulePick, revision)) * total;
                var chosen = fits[fits.Count - 1].m;
                foreach (var (m, w) in fits)
                {
                    if (pick < w) { chosen = m; break; }
                    pick -= w;
                }
                // Where in the room: off the chunk border when the room leaves a choice,
                // since the map decides edges there and could open a wall the designer drew.
                // Auto columns stand on the world 6 m grid, so such a module lands on the
                // grid phase the Level Designer preview shows (centred in a chunk).
                var spot = MapHash.Hash(seed, chunk.coord.x * 16 + r, chunk.coord.y, MapHash.ModuleSpot, revision);
                var auto = chosen.columns == ModuleColumns.Auto;
                var x = Spot(rect.x, rect.w, chosen.width, spot, auto ? (MapGrid.ChunkCells - chosen.width) / 2 : -1);
                var y = Spot(rect.y, rect.h, chosen.depth, spot / 97u, auto ? (MapGrid.ChunkCells - chosen.depth) / 2 : -1);
                if (x < 0 || y < 0) continue; // no start on that phase: the generated room stays
                RoomModuleStamp.Apply(this, chunk, chosen, x, y);
            }
        }

        /// <summary>
        /// A hashed start for a span of <paramref name="size"/> inside [from, from + room),
        /// preferring starts that keep it off the chunk border. With a
        /// <paramref name="phase"/>, only starts whose distance from it is even (-1 if none).
        /// </summary>
        static int Spot(int from, int room, int size, uint hash, int phase = -1)
        {
            int lo = from, hi = from + room - size;
            int innerLo = Math.Max(lo, 1), innerHi = Math.Min(hi, MapGrid.ChunkCells - 1 - size);
            if (phase >= 0) return Pick(innerLo, innerHi, phase, hash, out var start) || Pick(lo, hi, phase, hash, out start) ? start : -1;
            if (innerLo <= innerHi) { lo = innerLo; hi = innerHi; }
            return lo + (int)(hash % (uint)(hi - lo + 1));
        }

        /// <summary>A hashed start in [lo, hi] whose distance from <paramref name="phase"/> is even.</summary>
        static bool Pick(int lo, int hi, int phase, uint hash, out int start)
        {
            if (((lo - phase) & 1) != 0) lo++;
            start = -1;
            if (lo > hi) return false;
            start = lo + 2 * (int)(hash % (uint)((hi - lo) / 2 + 1));
            return true;
        }

        /// <summary>True for a cell corner on the 6 m structural grid (both world indices even).</summary>
        public static bool OnColumnGrid(GridCoord corner) => (corner.x & 1) == 0 && (corner.y & 1) == 0;

        /// <summary>
        /// Columns of one chunk: every 6 m grid corner strictly inside a room
        /// that qualifies and wins its roll. See MapSettings for the rule.
        /// </summary>
        public void PlaceColumns(MapChunk chunk, int revision)
        {
            const int n = MapGrid.ChunkCells;
            Array.Clear(chunk.pillar, 0, chunk.pillar.Length);
            Array.Clear(chunk.pillarStyle, 0, chunk.pillarStyle.Length);
            for (var r = 0; r < chunk.rooms.Length; r++)
            {
                var rect = chunk.rooms[r];
                var module = chunk.ModuleOf(r);
                if (module != null && module.columns == ModuleColumns.None) continue;
                if (module != null && module.columns == ModuleColumns.Custom)
                {
                    // A module's own columns stand where it says, inside its room.
                    if (!chunk.RoomIntact(r)) continue;
                    foreach (var c in module.customColumns)
                    {
                        if (c.x <= 0 || c.y <= 0 || c.x >= rect.w || c.y >= rect.h) continue;
                        chunk.pillar[rect.x + c.x + (rect.y + c.y) * (n + 1)] = true;
                        chunk.pillarStyle[rect.x + c.x + (rect.y + c.y) * (n + 1)] = c.large ? MapChunk.ColumnLarge : (byte)0;
                    }
                    continue;
                }
                if (rect.w < settings.columnMinRoomCells || rect.h < settings.columnMinRoomCells || !chunk.RoomIntact(r)) continue;
                var zone = ZoneOf(chunk.Cell(rect.x, rect.y));
                if (zone.height == ZoneHeight.Low || !Uniform(chunk, rect)) continue;
                var office = zone.theme == ZoneTheme.Office;
                var chance = zone.height == ZoneHeight.Tall ? settings.tallColumnHalls : office ? settings.officeColumnRooms : settings.level0ColumnRooms;
                if (MapHash.Unit(MapHash.Hash(settings.seed, chunk.coord.x * 16 + r, chunk.coord.y, MapHash.Columns, revision)) >= chance) continue;
                var style = office || zone.height == ZoneHeight.Tall ? MapChunk.ColumnLarge : (byte)0;
                // In a module, a corner where an inner wall or doorway meets stays free: a column there would stand in it.
                bool Free(int i, int j) => module == null
                    || (chunk.east[MapGrid.LocalIndex(i - 1, j)] == EdgeKind.Open && chunk.east[MapGrid.LocalIndex(i - 1, j - 1)] == EdgeKind.Open
                        && chunk.north[MapGrid.LocalIndex(i - 1, j - 1)] == EdgeKind.Open && chunk.north[MapGrid.LocalIndex(i, j - 1)] == EdgeKind.Open);
                for (var j = rect.y + 1; j < rect.y + rect.h; j++)
                for (var i = rect.x + 1; i < rect.x + rect.w; i++)
                {
                    if (!OnColumnGrid(chunk.Cell(i, j)) || !Free(i, j)) continue;
                    chunk.pillar[i + j * (n + 1)] = true;
                    var flags = style;
                    // Office columns carry a bulkhead to the next column on the grid inside the same room.
                    if (office && i + 2 < rect.x + rect.w && Free(i + 2, j)) flags |= MapChunk.ColumnBeamEast;
                    if (office && j + 2 < rect.y + rect.h && Free(i, j + 2)) flags |= MapChunk.ColumnBeamNorth;
                    chunk.pillarStyle[i + j * (n + 1)] = flags;
                }
            }
        }

        /// <summary>
        /// Build one chunk. Revision 0 is the first build; a higher revision reshuffles only the interior.
        /// <paramref name="tier"/> (1 = base) only changes the interior too: which modules may come.
        /// </summary>
        public MapChunk Generate(GridCoord coord, int revision = 0, int tier = 1)
        {
            const int n = MapGrid.ChunkCells;
            var seed = settings.seed;
            var chunk = new MapChunk { coord = coord, revision = revision, tier = Math.Max(1, tier), ownZone = Zone(coord) };
            for (var j = 0; j < n; j++)
            for (var i = 0; i < n; i++)
            {
                var zone = ZoneOf(chunk.Cell(i, j));
                chunk.zone[MapGrid.LocalIndex(i, j)] = zone.id;
                chunk.height[MapGrid.LocalIndex(i, j)] = zone.height;
            }

            // A random depth-first maze over the chunk's cells: its edges are
            // never walls, so every cell of the chunk stays reachable, and its
            // long winding branches read as corridors.
            var treeEast = new bool[MapGrid.CellsPerChunk];
            var treeNorth = new bool[MapGrid.CellsPerChunk];
            var rng = MapHash.Hash(seed, coord.x, coord.y, MapHash.Tree, revision) | 1u;
            Array.Clear(visited, 0, visited.Length);
            var top = 0;
            var start = (int)(Next(ref rng) % MapGrid.CellsPerChunk);
            stack[top++] = start;
            visited[start] = true;
            while (top > 0)
            {
                var current = stack[top - 1];
                int ci = current % n, cj = current / n, count = 0;
                if (ci + 1 < n && !visited[current + 1]) choices[count++] = current + 1;
                if (ci > 0 && !visited[current - 1]) choices[count++] = current - 1;
                if (cj + 1 < n && !visited[current + n]) choices[count++] = current + n;
                if (cj > 0 && !visited[current - n]) choices[count++] = current - n;
                if (count == 0) { top--; continue; }
                var next = choices[(int)(Next(ref rng) % (uint)count)];
                if (next == current + 1) treeEast[current] = true;
                else if (next == current - 1) treeEast[next] = true;
                else if (next == current + n) treeNorth[current] = true;
                else treeNorth[next] = true;
                visited[next] = true;
                stack[top++] = next;
            }

            // Rooms on top of the maze: every edge inside one is open, so the
            // maze opens into rooms of different sizes. Later rooms overwrite
            // earlier ones where they overlap.
            Array.Clear(room, 0, room.Length);
            Rooms(chunk.ownZone.height, out var roomCount, out var roomMin, out var roomMax);
            var roomRng = MapHash.Hash(seed, coord.x, coord.y, MapHash.Rooms, revision) | 1u;
            chunk.rooms = new CellRect[Math.Max(0, roomCount)];
            chunk.roomModules = new RoomModuleData[chunk.rooms.Length];
            for (var r = 1; r <= roomCount; r++)
            {
                var w = roomMin + (int)(Next(ref roomRng) % (uint)(roomMax - roomMin + 1));
                var h = roomMin + (int)(Next(ref roomRng) % (uint)(roomMax - roomMin + 1));
                var x0 = (int)(Next(ref roomRng) % (uint)(n - w + 1));
                var y0 = (int)(Next(ref roomRng) % (uint)(n - h + 1));
                StepOffBridges(coord, ref x0, ref y0, w, h);
                chunk.rooms[r - 1] = new CellRect(x0, y0, w, h);
                for (var y = y0; y < y0 + h; y++)
                for (var x = x0; x < x0 + w; x++)
                    room[MapGrid.LocalIndex(x, y)] = (byte)r;
            }

            for (var j = 0; j < n; j++)
            for (var i = 0; i < n; i++)
            {
                var index = MapGrid.LocalIndex(i, j);
                var cell = chunk.Cell(i, j);
                chunk.east[index] = i < n - 1
                    ? Resolve(cell, new GridCoord(cell.x + 1, cell.y), treeEast[index], room[index] != 0 && room[index] == room[index + 1], MapHash.Unit(MapHash.Hash(seed, cell.x, cell.y, MapHash.EdgeEast, revision)))
                    : BorderEdge(cell, true);
                chunk.north[index] = j < n - 1
                    ? Resolve(cell, new GridCoord(cell.x, cell.y + 1), treeNorth[index], room[index] != 0 && room[index] == room[index + n], MapHash.Unit(MapHash.Hash(seed, cell.x, cell.y, MapHash.EdgeNorth, revision)))
                    : BorderEdge(cell, false);
            }
            for (var k = 0; k < n; k++)
            {
                chunk.west[k] = BorderEdge(chunk.Cell(-1, k), true);
                chunk.south[k] = BorderEdge(chunk.Cell(k, -1), false);
            }
            PlaceColumns(chunk, revision);
            PlaceModules(chunk, revision);
            CloseRooms(chunk, revision);

            PlaceKey(chunk);
            return chunk;
        }

        /// <summary>
        /// The zone's key goes in the zone cell nearest its site. The search
        /// covers the 5 x 5 chunks around the site, which contains every cell
        /// that can belong to the zone.
        /// </summary>
        void PlaceKey(MapChunk chunk)
        {
            var zone = chunk.ownZone;
            chunk.hasKey = false;
            if (zone.height == ZoneHeight.Tall) return;
            var best = float.MaxValue;
            for (var y = (chunk.coord.y - 2) * MapGrid.ChunkCells; y < (chunk.coord.y + 3) * MapGrid.ChunkCells; y++)
            for (var x = (chunk.coord.x - 2) * MapGrid.ChunkCells; x < (chunk.coord.x + 3) * MapGrid.ChunkCells; x++)
            {
                var cell = new GridCoord(x, y);
                if (ZoneOf(cell).id != zone.id) continue;
                var ex = (x + .5f) * MapGrid.CellSize - zone.siteX;
                var ez = (y + .5f) * MapGrid.CellSize - zone.siteZ;
                var d = ex * ex + ez * ez;
                if (d >= best) continue;
                best = d;
                chunk.keyCell = cell;
                chunk.keySiteCell = cell;
                chunk.hasKey = true;
            }
            PlaceKeySpot(chunk);
        }

        /// <summary>
        /// A module's key spot takes the zone key: when the key's site cell lies in an
        /// intact module room whose module has a key spot (the first) in a cell of the
        /// chunk's own zone, the key moves to that spot and cell. Runs again after
        /// every stamp (the cache's hand placements), so it is a function of the chunk
        /// as built; on a revisit shift the key may move within its room.
        /// </summary>
        public void PlaceKeySpot(MapChunk chunk)
        {
            chunk.keySpot = false;
            chunk.keyHost = null;
            if (!chunk.hasKey) return;
            chunk.keyCell = chunk.keySiteCell;
            var cs = MapGrid.CellSize;
            var site = chunk.keySiteCell;
            int si = site.x - chunk.Origin.x, sj = site.y - chunk.Origin.y;
            // Later rooms are on top: look from the last.
            for (var r = chunk.rooms.Length - 1; r >= 0; r--)
            {
                var module = chunk.ModuleOf(r);
                var room = chunk.rooms[r];
                if (!room.Contains(si, sj)) continue;
                if (module == null || !chunk.RoomIntact(r)) return;
                foreach (var mk in module.markers ?? new ModuleMarker[0])
                {
                    if (mk.kind != ModuleMarkerKind.KeySpot) continue;
                    // A spot in or beyond a wall (a module shrunk under its marker, an ignored check): the key stays at its site cell.
                    var lo = ModuleUnits.WallHalf + .05f;
                    if (!(mk.x >= lo && mk.z >= lo && mk.x <= module.WidthMetres - lo && mk.z <= module.DepthMetres - lo)) return;
                    int ci = room.x + Math.Min(module.width - 1, Math.Max(0, (int)Math.Floor(mk.x / cs)));
                    int cj = room.y + Math.Min(module.depth - 1, Math.Max(0, (int)Math.Floor(mk.z / cs)));
                    var cell = chunk.Cell(ci, cj);
                    if (ZoneOf(cell).id != chunk.ownZone.id) return;
                    chunk.keyCell = cell;
                    chunk.keySpot = true;
                    chunk.keyX = room.x * cs + mk.x;
                    chunk.keyZ = room.y * cs + mk.z;
                    chunk.keyY = mk.y;
                    chunk.keyYaw = mk.yaw;
                    chunk.keyHost = string.IsNullOrEmpty(mk.host) ? null : mk.host;
                    return;
                }
                return;
            }
        }

        static uint Next(ref uint state)
        {
            state ^= state << 13;
            state ^= state >> 17;
            state ^= state << 5;
            return state;
        }
    }

    /// <summary>
    /// The chunks currently built, keyed by coordinate. The runtime streams
    /// through this; the debug map and the verification read it the same way.
    /// </summary>
    public sealed partial class FrontRoomsMapCache
    {
        readonly Dictionary<GridCoord, MapChunk> chunks = new Dictionary<GridCoord, MapChunk>();
        readonly Dictionary<GridCoord, int> revisions = new Dictionary<GridCoord, int>();
        // RELAY 12 / D6 (V1, 2026-10-29): the tier each chunk coordinate and each zone was first generated or met at.
        // Never changed once set; a new cache (a new run or floor) starts empty.
        readonly Dictionary<GridCoord, int> chunkTiers = new Dictionary<GridCoord, int>();
        readonly Dictionary<GridCoord, int> zoneTiers = new Dictionary<GridCoord, int>();

        public FrontRoomsMapCache(MapSettings settings, IReadOnlyList<RoomModuleData> modules = null) { Generator = new FrontRoomsMapGenerator(settings, modules); }

        public FrontRoomsMapGenerator Generator { get; }
        public int Count => chunks.Count;

        /// <summary>
        /// The run's difficulty tier (1 = base) given to chunks generated from now on. Chunks already generated keep
        /// theirs, through a revisit shift too (TierOf), and so do zones already met (ZoneTier).
        /// </summary>
        public int Tier { get; set; } = 1;
        public IEnumerable<MapChunk> Built => chunks.Values;

        // Modules placed by hand (the Level Designer preview), per chunk.
        readonly Dictionary<GridCoord, List<(RoomModuleData module, int x, int y)>> placements = new Dictionary<GridCoord, List<(RoomModuleData, int, int)>>();

        /// <summary>A chunk the cache already holds, without generating one.</summary>
        public bool TryGetGenerated(GridCoord coord, out MapChunk chunk) => chunks.TryGetValue(coord, out chunk);

        public MapChunk Get(GridCoord coord)
        {
            if (chunks.TryGetValue(coord, out var chunk)) return chunk;
            revisions.TryGetValue(coord, out var revision);
            // D6 (V1): every revision of a coordinate (a revisit shift, a carve or placement that dropped it) takes the
            // tier of its first generation, so walking back never finds an area worse than it was.
            if (!chunkTiers.TryGetValue(coord, out var tier)) chunkTiers[coord] = tier = Math.Max(1, Tier);
            // Run! (CR-1, CR-5): every zone of this chunk is met before it is generated, so a corridor planned for one of
            // them (FrontRoomsRunRooms.Meet) is known to the generator's border override and to Apply below.
            if (Run != null) MeetZonesOf(coord, tier);
            chunk = Generator.Generate(coord, revision, tier);
            if (placements.TryGetValue(coord, out var list))
            {
                foreach (var p in list) RoomModuleStamp.Apply(Generator, chunk, p.module, p.x, p.y);
                // A hand-placed module can take the key.
                Generator.PlaceKeySpot(chunk);
            }
            // A26: the start group's carve last, after the placements and PlaceKeySpot (which resets keyCell).
            Carve?.Apply(Generator, chunk);
            // Run! (CR-1, CR-3, CR-4): the corridors planned through this chunk, after the carve (null while runRooms is off).
            Run?.Apply(chunk);
            // Pool family: a pool plan's chunks, last (null with no plan).
            Pool?.Apply(Generator, chunk);
            chunks[coord] = chunk;
            // Its own zone and every zone its cells belong to are met now, at the chunk's tier (the first record stays).
            if (!zoneTiers.ContainsKey(chunk.ownZone.id)) zoneTiers[chunk.ownZone.id] = tier;
            foreach (var id in chunk.zone) if (!zoneTiers.ContainsKey(id)) zoneTiers[id] = tier;
            return chunk;
        }

        /// <summary>
        /// The tier the chunk at <paramref name="coord"/> is generated at: its first generation's, kept through every
        /// revisit shift, or the current Tier for a coordinate never generated. Pure: it records nothing.
        /// </summary>
        public int TierOf(GridCoord coord) => chunkTiers.TryGetValue(coord, out var tier) ? tier : Math.Max(1, Tier);

        /// <summary>
        /// The tier a zone keeps for the run (RELAY 12, D6; V1 2026-10-29): the cache's Tier the first time it met the
        /// zone, when a chunk holding it was first generated or at its first ZoneOf, ZoneTier included. It never
        /// changes after, so a revisit shift never moves it. C13's foil reads it; nothing else does yet.
        /// </summary>
        public int ZoneTier(GridCoord zoneId)
        {
            if (!zoneTiers.TryGetValue(zoneId, out var tier))
            {
                zoneTiers[zoneId] = tier = Math.Max(1, Tier);
                Run?.Meet(zoneId, tier);
            }
            return tier;
        }

        // ---------- Run! rooms (CR-1 to CR-6; FrontRoomsRunRooms) ----------

        /// <summary>The Run! planner every Get applies after the carve, or null (the level profile's runRooms off: today's map).</summary>
        public FrontRoomsRunRooms Run { get; private set; }

        /// <summary>
        /// Hold <paramref name="run"/> (null clears): the generator's RunBorderOverride takes its border edges. Call on a fresh
        /// cache, before any chunk is generated: zones met before it get no Run! room.
        /// </summary>
        public void SetRunRooms(FrontRoomsRunRooms run)
        {
            Run = run;
            Generator.RunBorderOverride = run?.BorderOverride;
            run?.Attach(this);
        }

        // ---------- The trigger budget and C13's foiled windows (RELAY 6, 10, 12; Relay v2 step V7a) ----------

        /// <summary>
        /// The map's one trigger budget (RELAY 6, 12), shared by every device planner (Run! rooms, foiled windows, alarm doors):
        /// null until a planner asks for it (UseBudget), so with Run! rooms, foil and alarm doors all off there is none.
        /// </summary>
        public FrontRoomsTriggerBudget Budget { get; private set; }

        /// <summary>The budget, made on the first call with this table (the level profile's zonesPerDevice per tier); later calls get the same one.</summary>
        public FrontRoomsTriggerBudget UseBudget(float[] zonesPerDevice)
        {
            if (Budget == null) Budget = new FrontRoomsTriggerBudget(Generator.Seed, zonesPerDevice);
            return Budget;
        }

        /// <summary>C13's planner (which windows are foiled), or null (the level profile's foil off: today's map).</summary>
        public FrontRoomsFoil Foil { get; private set; }

        /// <summary>Hold <paramref name="foil"/> (null clears). It changes no edge; it shares the trigger budget with the Run! planner.</summary>
        public void SetFoil(FrontRoomsFoil foil)
        {
            Foil = foil;
            foil?.Attach(this);
        }

        /// <summary>C16's planner (which doors are alarm push-bar doors; V7b), or null (the level profile's alarmDoor off: today's map).</summary>
        public FrontRoomsAlarmDoors AlarmDoors { get; private set; }

        /// <summary>Hold <paramref name="alarmDoors"/> (null clears). It changes no edge; it shares the one trigger budget with Run! rooms and foil.</summary>
        public void SetAlarmDoors(FrontRoomsAlarmDoors alarmDoors)
        {
            AlarmDoors = alarmDoors;
            alarmDoors?.Attach(this);
        }

        /// <summary>The zone keys moved by the carve (A26), for the Run! planner's key rule; false when the zone's key did not move.</summary>
        public bool CarveKeyMove(GridCoord zoneId, out GridCoord to)
        {
            to = default;
            if (Carve == null) return false;
            foreach (var m in Carve.Moves)
                if (m.zone == zoneId) { to = m.to; return true; }
            return false;
        }

        // Every zone of a chunk's cells and its own zone, met at the chunk's tier (the values Get records after Generate).
        void MeetZonesOf(GridCoord coord, int tier)
        {
            var own = coord;
            if (!zoneTiers.ContainsKey(own)) { zoneTiers[own] = tier; Run.Meet(own, tier); }
            var o = MapGrid.ChunkOrigin(coord);
            for (var j = 0; j < MapGrid.ChunkCells; j++)
            for (var i = 0; i < MapGrid.ChunkCells; i++)
            {
                var id = Generator.ZoneOf(new GridCoord(o.x + i, o.y + j)).id;
                if (zoneTiers.ContainsKey(id)) continue;
                zoneTiers[id] = tier;
                Run.Meet(id, tier);
            }
        }

        // ---------- The floor-1 start group's carve (A26, notes/floor1_start_group_plan.md 4.2) ----------

        /// <summary>The carve every Get applies last, or null (every floor but a station floor 1). It dies with the cache.</summary>
        public FrontRoomsMapCarve Carve { get; private set; }

        /// <summary>
        /// Hold <paramref name="carve"/> (null clears): the generator's BorderOverride takes its border edges, and every
        /// chunk it touches is dropped so the next Get builds it carved. Its pinned chunks go back to revision 0, the
        /// revision the carve was planned on.
        /// </summary>
        public void SetCarve(FrontRoomsMapCarve carve)
        {
            ClearCarve();
            if (carve == null) return;
            Carve = carve;
            Generator.BorderOverride = carve.BorderOverride;
            foreach (var coord in carve.Touched) chunks.Remove(coord);
            foreach (var coord in carve.Pins) revisions.Remove(coord);
        }

        /// <summary>
        /// D (MAP_GENERATION.md "Lost-player help"): SetCarve for a carve planned mid-floor. The planner read the cache's records at
        /// each chunk's CURRENT revision (Get), so with <paramref name="keepRevisions"/> the pins keep the revision they have (a pin
        /// that shifted before keeps its shifted interior); without it, SetCarve(carve) exactly (pins back to revision 0, right for
        /// a fresh floor, whose every revision is 0).
        /// </summary>
        public void SetCarve(FrontRoomsMapCarve carve, bool keepRevisions)
        {
            if (!keepRevisions)
            {
                SetCarve(carve);
                return;
            }
            ClearCarve();
            if (carve == null) return;
            Carve = carve;
            Generator.BorderOverride = carve.BorderOverride;
            foreach (var coord in carve.Touched) chunks.Remove(coord);
        }

        /// <summary>A chunk's revision now (0 until its first revisit shift); tools, tests and logs.</summary>
        public int RevisionOf(GridCoord coord) => revisions.TryGetValue(coord, out var revision) ? revision : 0;

        /// <summary>Forget the carve: the border overrides go and the chunks it touched are dropped, so they build raw again.</summary>
        public void ClearCarve()
        {
            var carve = Carve;
            if (carve == null) return;
            Carve = null;
            Generator.BorderOverride = null;
            foreach (var coord in carve.Touched) chunks.Remove(coord);
        }

        /// <summary>A chunk the carve pins (D's chunk c and X's chunk c'): it must never shift (the world skips it, 4.4).</summary>
        public bool IsPinned(GridCoord chunk) => Carve != null && Carve.IsPinned(chunk);

        /// <summary>The skin a cell is drawn in: the station's footprint, or its zone's own (never generates a chunk).</summary>
        public MapSkin SkinOf(GridCoord cell) => Carve != null ? Carve.SkinOf(cell) : MapSkin.Zone;

        /// <summary>The carve's authored arch span on the edge a-b (E1, E2), read before the edge's hash; false for any other edge.</summary>
        public bool ArchOverride(GridCoord a, GridCoord b, out float width, out float center)
        {
            if (Carve != null && Carve.TryArch(a, b, out width, out center)) return true;
            // Pool family: a pool plan's authored arch widths (null with no plan).
            if (Pool != null && PoolArch(a, b, out width, out center)) return true;
            // Run! (CR-1): the corridor's entrance arch, 1.4 m and centred (10_run_directions 1.2).
            if (Run != null) return Run.TryArch(a, b, out width, out center);
            width = center = 0f;
            return false;
        }

        /// <summary>
        /// Stamp a module into a chunk, with its south-west cell at chunk-local
        /// (x, y), every time that chunk is generated (and again after a shift).
        /// </summary>
        public void Place(GridCoord chunk, RoomModuleData module, int x, int y)
        {
            if (!placements.TryGetValue(chunk, out var list)) placements[chunk] = list = new List<(RoomModuleData, int, int)>();
            list.Add((module, x, y));
            chunks.Remove(chunk);
        }

        /// <summary>Replace a chunk's hand placements with one module (the Level Designer preview in Play) and drop the chunk, so its next Get stamps that.</summary>
        public void ReplacePlacements(GridCoord chunk, RoomModuleData module, int x, int y)
        {
            placements[chunk] = new List<(RoomModuleData, int, int)> { (module, x, y) };
            chunks.Remove(chunk);
        }

        public bool IsBuilt(GridCoord coord) => chunks.ContainsKey(coord);
        public void Drop(GridCoord coord) => chunks.Remove(coord);

        /// <summary>Drop a chunk and make its next build a different interior.</summary>
        public void Shift(GridCoord coord)
        {
            revisions.TryGetValue(coord, out var revision);
            revisions[coord] = revision + 1;
            chunks.Remove(coord);
        }

        /// <summary>The edge between two side-by-side cells.</summary>
        public EdgeKind Edge(GridCoord a, GridCoord b)
        {
            if (b.x < a.x || b.y < a.y) { var t = a; a = b; b = t; }
            var east = b.x == a.x + 1 && b.y == a.y;
            if (!east && !(b.x == a.x && b.y == a.y + 1)) throw new ArgumentException("Cells " + a + " and " + b + " are not neighbours.");
            var chunk = Get(MapGrid.ChunkOf(a));
            var o = chunk.Origin;
            var index = MapGrid.LocalIndex(a.x - o.x, a.y - o.y);
            return east ? chunk.east[index] : chunk.north[index];
        }

        /// <summary>The zone a cell belongs to (pure in the seed); the first lookup of a zone records its tier (ZoneTier).</summary>
        public ZoneInfo ZoneOf(GridCoord cell)
        {
            var zone = Generator.ZoneOf(cell);
            if (!zoneTiers.ContainsKey(zone.id))
            {
                zoneTiers[zone.id] = Math.Max(1, Tier);
                // Run! (CR-5): a zone's Run! room is decided when it is first met, at the tier it keeps.
                Run?.Meet(zone.id, zoneTiers[zone.id]);
            }
            return zone;
        }
    }
}
