using System;
using System.Collections.Generic;

namespace FrontRooms.Map
{
    /// <summary>
    /// D, the way out comes to you (20_design.md section 9; Red 2026-11-12 21:26 PST "C+D"; MAP_GENERATION.md "Lost-player help"):
    /// what the shared planners are asked when the goal is planned again round a lost player. Null in every planner call is
    /// today's code path, byte for byte. With an ask:
    /// - the player's cell is the arrival door of both planners (<see cref="from"/>);
    /// - every chunk a new piece touches must be free (<see cref="ChunkFree"/>): gone (not built, not failed, never dropped or
    ///   dropped at least shiftAfterSeconds ago, FrontRoomsMapWorld.ChunkGone) and at least <see cref="ringMin"/> chunk rings
    ///   from the player's chunk (max(buildRadius + 1, 3): the same on every platform), so nobody sees anything appear;
    /// - the direction is seeded, never the player's heading: a 45-degree sector from the floor seed and the re-plan's count
    ///   (<see cref="DirectionSector"/>), candidates within <see cref="cone"/> sectors of it (the caller widens 1, 2, 4);
    /// - the pick hashes the count in, so a second re-plan on the floor picks anew.
    /// Plain C#, no Unity: the same on desktop, iPhone, iPad and WebGL. Salts 263 and 269 are new (the generator's 11-73, the
    /// planners' 79, 83, 233, the map's 89, 97, 211, 223, 307, the pool's 241-244, the band lamps' 251, 257).
    /// </summary>
    public sealed class ReplanAsk
    {
        /// <summary>The direction's and the pick's salts.</summary>
        public const int SaltDirection = 263, SaltPick = 269;
        /// <summary>The last widening's top for both planners, in walking cells (the EXIT: 6-64; the station: 10-52 is its own).</summary>
        public const int BandTop = 64;
        /// <summary>The fewest chunk rings between the player's chunk and any chunk a new piece touches (outside the 5 x 5 kept round them).</summary>
        public const int MinRing = 3;
        /// <summary>The cone's widenings in sectors (45 degrees each): +-1 (135 degrees), +-2, then any direction.</summary>
        public static readonly int[] Cones = { 1, 2, 4 };
        /// <summary>The walkable stair's forced exit shadows reach about 10 m from X1-X2 (FrontRoomsMapWorld.ForcedExitShadowMetres): 4 cells, so those lamps lie in the piece too.</summary>
        public const int StairShadowCells = 4;

        /// <summary>The floor's map seed and this floor's re-plan number (1 for the first).</summary>
        public int floorSeed, count;
        /// <summary>The player's cell (the arrival door of both planners) and its chunk.</summary>
        public GridCoord from, fromChunk;
        public int ringMin = MinRing;
        /// <summary>FrontRoomsMapWorld.ChunkGone; null counts every chunk as gone (pure tests).</summary>
        public Func<GridCoord, bool> chunkGone;
        /// <summary>The seeded sector (0 = +x, counter-clockwise by 45 degrees) and how many sectors off it a candidate may lie.</summary>
        public int sector, cone = 1;
        public int bandTop = BandTop;
        /// <summary>The station's carve is set keeping its pins' current revisions (a mid-floor carve: FrontRoomsMapCache.SetCarve).</summary>
        public bool keepRevisions = true;
        /// <summary>Chunks no new EXIT may touch: the carve that stays on the cache (its chunks are the station's).</summary>
        public HashSet<GridCoord> avoidChunks;
        /// <summary>A station that stays (after the key): the new X keeps ExitGapCells from its footprint, as the station planner's rule.</summary>
        public bool hasKeepAway;
        public CellRect keepAway;
        /// <summary>The station planner's band for this try ([10, stationBandMax] with an ask).</summary>
        public int stationBandMin = FrontRoomsFloorStation.WalkMin, stationBandMax = FrontRoomsFloorStation.WalkMax;

        /// <summary>An ask for the re-plan number <paramref name="count"/> of a floor, from the player's cell.</summary>
        public static ReplanAsk For(int floorSeed, int count, GridCoord from, int buildRadius, Func<GridCoord, bool> chunkGone) => new ReplanAsk
        {
            floorSeed = floorSeed,
            count = count,
            from = from,
            fromChunk = MapGrid.ChunkOf(from),
            ringMin = RingMinFor(buildRadius),
            chunkGone = chunkGone,
            sector = DirectionSector(floorSeed, count),
        };

        /// <summary>max(buildRadius + 1, 3): outside the chunks kept round the player on any platform.</summary>
        public static int RingMinFor(int buildRadius) => Math.Max(buildRadius + 1, MinRing);

        /// <summary>The seeded direction, 0..7: a function of the floor seed and the re-plan number only.</summary>
        public static int DirectionSector(int floorSeed, int count) => (int)(MapHash.Hash(floorSeed, count, 0, SaltDirection) % 8u);

        /// <summary>
        /// The 45-degree sector of <paramref name="to"/> seen from <paramref name="from"/>, in integers (tan 22.5 = 0.41421 as 414 /
        /// 1000), so every platform agrees: 0 +x, 1 +x+y, 2 +y, ... 7 +x-y. The cell itself is sector 0.
        /// </summary>
        public static int SectorOf(GridCoord from, GridCoord to)
        {
            long dx = to.x - from.x, dy = to.y - from.y;
            long ax = Math.Abs(dx), ay = Math.Abs(dy);
            if (ax == 0 && ay == 0) return 0;
            if (ay * 1000 <= ax * 414) return dx > 0 ? 0 : 4;
            if (ax * 1000 <= ay * 414) return dy > 0 ? 2 : 6;
            if (dx > 0) return dy > 0 ? 1 : 7;
            return dy > 0 ? 3 : 5;
        }

        /// <summary>Sectors between two sectors, 0..4.</summary>
        public static int SectorGap(int a, int b)
        {
            var d = Math.Abs(a - b) % 8;
            return d > 4 ? 8 - d : d;
        }

        /// <summary>How many sectors a cell lies off the seeded direction, seen from the player's cell.</summary>
        public int SectorDistance(GridCoord cell) => SectorGap(SectorOf(from, cell), sector);

        public static int Chebyshev(GridCoord a, GridCoord b) => Math.Max(Math.Abs(a.x - b.x), Math.Abs(a.y - b.y));

        /// <summary>A chunk a new piece may touch: gone, at least ringMin rings out, and not one the standing carve holds.</summary>
        public bool ChunkFree(GridCoord chunk) =>
            (chunkGone == null || chunkGone(chunk)) && Chebyshev(chunk, fromChunk) >= ringMin && (avoidChunks == null || !avoidChunks.Contains(chunk));

        /// <summary>The pick's hash for a cell (the count in it: a second re-plan picks anew).</summary>
        public uint Pick(GridCoord cell, int salt2) => MapHash.Hash(floorSeed, cell.x, cell.y, SaltPick + salt2, count);

        /// <summary>
        /// The re-plan's own rules for a candidate X (after the planner's cell rules): within the cone, every chunk of the EXIT's
        /// piece free (ExitPieceChunks), and ExitGapCells from a station that stays.
        /// </summary>
        public bool ExitFits(GridCoord exit, bool stair)
        {
            if (SectorDistance(exit) > cone) return false;
            if (hasKeepAway)
            {
                var top = stair ? exit.y + 1 : exit.y;
                for (var y = exit.y; y <= top; y++)
                    if (GapToRect(keepAway, new GridCoord(exit.x, y)) < FrontRoomsFloorStation.ExitGapCells) return false;
            }
            var chunks = new HashSet<GridCoord>();
            ExitPieceChunks(exit, stair, chunks);
            foreach (var c in chunks)
                if (!ChunkFree(c)) return false;
            return true;
        }

        /// <summary>Chebyshev cells from a cell to the nearest cell of a rect (0 inside it).</summary>
        public static int GapToRect(CellRect r, GridCoord c) =>
            Math.Max(Math.Max(Math.Max(r.x - c.x, c.x - (r.x + r.w - 1)), 0), Math.Max(Math.Max(r.y - c.y, c.y - (r.y + r.h - 1)), 0));

        /// <summary>
        /// The chunks an EXIT's piece touches: X (and X2 with the walkable stair), every cell of the exit lamp hold's 5 x 5 round N, and
        /// with the walkable stair every cell within StairShadowCells of X1-X2 (the forced exit shadows' lamps). Whatever changes when an
        /// EXIT comes or goes lies in these chunks.
        /// </summary>
        public static void ExitPieceChunks(GridCoord exit, bool stair, HashSet<GridCoord> into)
        {
            var front = FrontRoomsExitPlanner.FrontOf(exit);
            const int hold = 2;
            for (var dy = -hold; dy <= hold; dy++)
            for (var dx = -hold; dx <= hold; dx++)
                into.Add(MapGrid.ChunkOf(new GridCoord(front.x + dx, front.y + dy)));
            into.Add(MapGrid.ChunkOf(exit));
            if (!stair) return;
            into.Add(MapGrid.ChunkOf(new GridCoord(exit.x, exit.y + 1)));
            for (var dy = -StairShadowCells; dy <= StairShadowCells + 1; dy++)
            for (var dx = -StairShadowCells; dx <= StairShadowCells; dx++)
                into.Add(MapGrid.ChunkOf(new GridCoord(exit.x + dx, exit.y + dy)));
        }

        /// <summary>The station's piece: every chunk its carve touched (pins, forced edges, moved keys); the footprint lies inside it.</summary>
        public static void StationPieceChunks(FrontRoomsMapCarve carve, HashSet<GridCoord> into)
        {
            if (carve == null) return;
            foreach (var c in carve.Touched) into.Add(c);
        }

        /// <summary>Every chunk of a piece is free.</summary>
        public bool AllFree(HashSet<GridCoord> chunks)
        {
            foreach (var c in chunks)
                if (!ChunkFree(c)) return false;
            return true;
        }

        /// <summary>A compass name of a sector (logs).</summary>
        public static string SectorName(int sector)
        {
            switch (((sector % 8) + 8) % 8)
            {
                case 0: return "E";
                case 1: return "NE";
                case 2: return "N";
                case 3: return "NW";
                case 4: return "W";
                case 5: return "SW";
                case 6: return "S";
                default: return "SE";
            }
        }
    }

    /// <summary>What moves in one re-plan (FrontRoomsMapWorld.ReplanScopeOf).</summary>
    public enum ReplanScope : byte
    {
        /// <summary>Nothing may move yet (the reason says why); the request waits.</summary>
        Wait,
        /// <summary>Before the floor key: the station with its key, and the EXIT with X when X's piece is gone.</summary>
        Station,
        /// <summary>After the floor key, or on a floor with no station: the EXIT with X only.</summary>
        Exit,
    }

    /// <summary>
    /// One re-plan between its two frames (FrontRoomsMapWorld.ReplanExitStep, ReplanStationStep, ReplanCommit): what was chosen,
    /// what moves, the carve that stood before (restored on any failure), the times and the reasons for the logs and the tests.
    /// </summary>
    public sealed class ReplanProposal
    {
        public ReplanAsk ask;
        public ReplanScope scope;
        public bool moveExit, moveStation;
        /// <summary>The EXIT that stood, and the new one (meaningful with moveExit).</summary>
        public ExitPlan oldExit, exit;
        /// <summary>The new station's plan (Ready, its carve on the cache) with moveStation.</summary>
        public StartGroupPlan station;
        /// <summary>The carve that stood before frame B (restored when the station plan or the gain rule fails).</summary>
        public FrontRoomsMapCarve oldCarve;
        public GridCoord oldExitCell, oldStationE1;
        public bool hadStation, wasLocked;
        /// <summary>Walking cells from the player's cell to the new goal (the station before the key, else into X).</summary>
        public int goalWalkCells;
        /// <summary>The old goal's route metres at the player's cell (the lost watch's Metres) and the new goal's walk in metres.</summary>
        public float oldMetres, newMetres;
        public int preShifted, exitCone, stationCone, stationBandMax;
        public float msA, msB, msCommit;
        /// <summary>Why the step failed or waits (null on success).</summary>
        public string why;
        /// <summary>The new pieces' chunks (tests and the re-verify).</summary>
        public readonly HashSet<GridCoord> newChunks = new HashSet<GridCoord>();
        /// <summary>The old pieces' chunks that moved.</summary>
        public readonly HashSet<GridCoord> oldChunks = new HashSet<GridCoord>();
    }

    /// <summary>What FrontRoomsMapWorld.RetireFloorBands did: lamp modes set back to Auto now, held until their chunk's shift, rooms that keep their piles.</summary>
    public struct ReplanBandsRetired
    {
        public bool had;
        public int autoNow, heldCells, heldChunks;
    }
}
