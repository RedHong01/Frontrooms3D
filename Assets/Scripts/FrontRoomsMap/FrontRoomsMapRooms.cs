using System;
using System.Collections.Generic;

namespace FrontRooms.Map
{
    /// <summary>
    /// Rooms that end at doorways (Red 2026-12-20: "当它走到一个区域的时候，它应该影响的那个范围是一整个所在的房间，但是遇到门的时候会停止";
    /// "确保一定多少的情况下是会有门的，然后形成多大的一个空间"; MAP_GENERATION.md "Rooms that end at doorways"). With
    /// MapSettings.doorRooms on, every floor falls into rooms. A room is the cells joined by open floor; on every other side
    /// stands a doorway, a door, a pane, a wall or an Office border's framed portal. It never holds more than roomCells cells.
    /// No doorway stands inside a room. Off, the map is byte for byte the old one.
    ///
    /// The maze stays: its walls are the old ones, and the doorways move to where they end a room (Open and Arch edges change
    /// places). Walls come only in place of a doorway that ends nothing or is one too many. Every room stays in one piece, inside a
    /// chunk it keeps a doorway to each neighbour it had, and every chunk border keeps a bridge or its gate: every cell still
    /// reaches every other.
    ///
    /// - Across a chunk border (RoomBorder): from the seed alone, so both chunks agree whatever is built first and whatever a
    ///   revisit shift does. Most borders carry a bridge, two or three open cells in a row: the room there lies on both sides,
    ///   half a room at most on each, and a room never holds two bridges. So rooms do not follow the 24 m grid.
    /// - Inside a chunk (CloseRooms): a function of the seed, the chunk and its revision, like the maze.
    /// - Tall zones: a hall is its zone. No doorway inside it, a doorway to the next Tall zone.
    /// - What comes after the generator stays as planned: the start group's carve, Run! rooms, a pool plan.
    /// Plain C#, like FrontRoomsMap.cs.
    /// </summary>
    public sealed partial class FrontRoomsMapGenerator
    {
        const int RoomEdges = 2 * MapGrid.CellsPerChunk;
        // A room by union-find over the chunk's cells: parent, cells, the border (1 east, 2 north, 3 west, 4 south) whose bridge it
        // holds, and as bits the borders of which it holds a doorway beside a bridge (it keeps off that bridge).
        readonly int[] roomOf = new int[MapGrid.CellsPerChunk];
        readonly int[] roomSize = new int[MapGrid.CellsPerChunk];
        readonly byte[] roomBridge = new byte[MapGrid.CellsPerChunk];
        readonly byte[] roomBeside = new byte[MapGrid.CellsPerChunk];
        // Passages to decide, sorted: kind (RoomLink) << 48 | hash << 8 | edge (east 0-63, north 64-127).
        readonly ulong[] roomLinks = new ulong[RoomEdges];
        // Per edge: a module's own (its doorways and walls stay), or a passage that must stay open.
        readonly byte[] roomEdge = new byte[RoomEdges];
        const byte Authored = 1, KeepOpen = 2;
        // The largest carved room (4 x 4 cells) with a bridge's two other cells: half of roomCells holds it from 36 up.
        const int WholeRoomCells = 18;

        /// <summary>The room rule is on (MapSettings.doorRooms).</summary>
        public bool DoorRooms => settings.doorRooms;

        // ---------- Chunk borders ----------

        /// <summary>One chunk border under the room rule, by its 8 edges: bits of the open cells of its bridge and of its doorways.</summary>
        struct RoomBorderPlan { public byte bridge, doorways; }
        readonly Dictionary<(GridCoord, bool), RoomBorderPlan> roomBorders = new Dictionary<(GridCoord, bool), RoomBorderPlan>();

        /// <summary>A chunk-border edge under the room rule (BorderEdge, after the forced ones).</summary>
        EdgeKind BorderRoomEdge(GridCoord cell, bool east)
        {
            switch (RoomSides(cell, east))
            {
                case RoomSide.Other: return BorderRoll(cell, east);
                case RoomSide.Hall: return MapGrid.Passable(BorderRoll(cell, east)) ? EdgeKind.Open : EdgeKind.Wall;
            }
            var chunk = MapGrid.ChunkOf(cell);
            var plan = RoomBorder(chunk, east);
            var bit = 1 << (east ? cell.y - chunk.y * MapGrid.ChunkCells : cell.x - chunk.x * MapGrid.ChunkCells);
            return (plan.bridge & bit) != 0 ? EdgeKind.Open : (plan.doorways & bit) != 0 ? EdgeKind.Arch : EdgeKind.Wall;
        }

        // What the two cells of a border edge are to each other: rooms that may join, one Tall hall, or neither (another height or theme).
        enum RoomSide : byte { Rooms, Hall, Other }

        RoomSide RoomSides(GridCoord cell, bool east)
        {
            var za = ZoneOf(cell);
            var zb = ZoneOf(east ? new GridCoord(cell.x + 1, cell.y) : new GridCoord(cell.x, cell.y + 1));
            if (za.height != zb.height || za.theme != zb.theme) return RoomSide.Other;
            return za.height == ZoneHeight.Tall && za.id == zb.id ? RoomSide.Hall : RoomSide.Rooms;
        }

        /// <summary>
        /// A chunk's east or north border, from the seed alone. Its bridge (roomBridges of the borders): 2 or 3 edges off the corners,
        /// Low or Standard floor of one theme on both sides. Its doorways: the passages the map's own roll gives, from the gate (or the
        /// bridge) outward, no two side by side. The gate stays a passage where no bridge joins the two chunks.
        /// </summary>
        RoomBorderPlan RoomBorder(GridCoord chunk, bool east)
        {
            var key = (chunk, east);
            if (roomBorders.TryGetValue(key, out var plan)) return plan;
            const int n = MapGrid.ChunkCells;
            var o = MapGrid.ChunkOrigin(chunk);
            GridCoord At(int k) => east ? new GridCoord(o.x + n - 1, o.y + k) : new GridCoord(o.x + k, o.y + n - 1);
            var hash = MapHash.Hash(settings.seed, chunk.x, chunk.y, east ? MapHash.RoomEast : MapHash.RoomNorth);
            if (MapHash.Unit(hash) < settings.roomBridges)
            {
                var span = 2 + (int)(hash & 1);
                var start = 1 + (int)((hash >> 1 & 0x7f) % (uint)(n - 1 - span));
                for (var k = start; k < start + span; k++)
                {
                    var zone = ZoneOf(At(k));
                    if (RoomSides(At(k), east) != RoomSide.Rooms || zone.height == ZoneHeight.Tall) continue;
                    // One height and theme along the border too, in one run.
                    var last = ZoneOf(At(k - 1));
                    if (plan.bridge == 0 || ((plan.bridge >> k - 1 & 1) != 0 && last.height == zone.height && last.theme == zone.theme)) plan.bridge |= (byte)(1 << k);
                }
                // One open cell is a gap, not a bridge: the border keeps its gate instead.
                if ((plan.bridge & plan.bridge - 1) == 0) plan.bridge = 0;
            }
            // The run of edges decided first: the bridge, or the gate.
            int from = BorderGate(chunk, east), to = from;
            if (plan.bridge != 0)
            {
                for (from = 0; (plan.bridge >> from & 1) == 0;) from++;
                for (to = from; (plan.bridge >> to + 1 & 1) != 0;) to++;
            }
            else if (RoomSides(At(from), east) == RoomSide.Rooms) plan.doorways = (byte)(1 << from);
            for (var way = 1; way >= -1; way -= 2)
            {
                var taken = plan.bridge != 0 || (plan.doorways >> from & 1) != 0;
                for (var k = way > 0 ? to + 1 : from - 1; k >= 0 && k < n; k += way)
                {
                    taken = !taken && RoomSides(At(k), east) == RoomSide.Rooms && MapGrid.Passable(BorderRoll(At(k), east));
                    if (taken) plan.doorways |= (byte)(1 << k);
                }
            }
            roomBorders[key] = plan;
            return plan;
        }

        // ---------- One chunk ----------

        int RoomFind(int k) { while (roomOf[k] != k) k = roomOf[k] = roomOf[roomOf[k]]; return k; }

        // The most cells a room may hold in this chunk: half a room where its other half lies across a border.
        int RoomCap(bool bridge) => bridge ? settings.roomCells / 2 : settings.roomCells;

        bool RoomFits(int a, int b)
        {
            var bridge = roomBridge[a] != 0 ? roomBridge[a] : roomBridge[b];
            if (roomBridge[b] != 0 && roomBridge[b] != bridge) return false;
            if (bridge != 0 && ((roomBeside[a] | roomBeside[b]) >> bridge & 1) != 0) return false;
            return roomSize[a] + roomSize[b] <= RoomCap(bridge != 0);
        }

        void RoomJoin(int a, int b)
        {
            a = RoomFind(a);
            b = RoomFind(b);
            if (a == b) return;
            if (b < a) { var t = a; a = b; b = t; }
            roomOf[b] = a;
            roomSize[a] += roomSize[b];
            if (roomBridge[a] == 0) roomBridge[a] = roomBridge[b];
            roomBeside[a] |= roomBeside[b];
        }

        /// <summary>The bridge of one of the chunk's borders (1 east, 2 north, 3 west, 4 south), as bits along it.</summary>
        byte BridgeOf(GridCoord chunk, int side) =>
            side == 1 ? RoomBorder(chunk, true).bridge : side == 2 ? RoomBorder(chunk, false).bridge
            : side == 3 ? RoomBorder(new GridCoord(chunk.x - 1, chunk.y), true).bridge : RoomBorder(new GridCoord(chunk.x, chunk.y - 1), false).bridge;

        static int BridgeCell(int side, int k) =>
            side == 1 ? MapGrid.LocalIndex(MapGrid.ChunkCells - 1, k) : side == 2 ? MapGrid.LocalIndex(k, MapGrid.ChunkCells - 1) : side == 3 ? MapGrid.LocalIndex(0, k) : MapGrid.LocalIndex(k, 0);

        /// <summary>
        /// A carved room may hold one bridge at most: one that would hold two steps a cell off the border of the second
        /// (Generate, as the room is rolled). A hall too wide to step stays; CloseRooms then keeps its second bridge out of it.
        /// </summary>
        void StepOffBridges(GridCoord chunk, ref int x0, ref int y0, int w, int h)
        {
            if (!settings.doorRooms) return;
            for (var tries = 0; tries < 2; tries++)
            {
                int sides = 0, last = 0;
                for (var side = 1; side <= 4; side++)
                    if (HoldsBridge(chunk, side, x0, y0, w, h)) { sides++; last = side; }
                if (sides < 2) return;
                if (last == 1 && x0 > 0) x0--;
                else if (last == 2 && y0 > 0) y0--;
                else if (last == 3 && x0 + w < MapGrid.ChunkCells) x0++;
                else if (last == 4 && y0 + h < MapGrid.ChunkCells) y0++;
                else return;
            }
        }

        bool HoldsBridge(GridCoord chunk, int side, int x0, int y0, int w, int h)
        {
            var bits = BridgeOf(chunk, side);
            for (var k = 0; k < MapGrid.ChunkCells; k++)
            {
                if ((bits >> k & 1) == 0) continue;
                var c = BridgeCell(side, k);
                int i = c % MapGrid.ChunkCells, j = c / MapGrid.ChunkCells;
                if (i >= x0 && i < x0 + w && j >= y0 && j < y0 + h) return true;
            }
            return false;
        }

        /// <summary>
        /// The doorways of one chunk put where they end a room: cells are joined from the openest passage to the narrowest until a
        /// room is full, small rooms join a neighbour, then every passage inside a room is open floor and every passage between two
        /// rooms is a doorway. Called by Generate after the modules, before the key.
        /// </summary>
        void CloseRooms(MapChunk chunk, int revision)
        {
            if (!settings.doorRooms) return;
            const int n = MapGrid.ChunkCells;
            for (var k = 0; k < MapGrid.CellsPerChunk; k++) { roomOf[k] = k; roomSize[k] = 1; roomBridge[k] = roomBeside[k] = 0; }
            Array.Clear(roomEdge, 0, roomEdge.Length);
            for (var r = 0; r < chunk.rooms.Length; r++)
            {
                if (chunk.ModuleOf(r) == null) continue;
                var rc = chunk.rooms[r];
                for (var j = rc.y; j < rc.y + rc.h; j++)
                for (var i = rc.x; i < rc.x + rc.w; i++)
                {
                    var k = MapGrid.LocalIndex(i, j);
                    roomEdge[k] = roomEdge[MapGrid.CellsPerChunk + k] = Authored;
                    if (i == rc.x && i > 0) roomEdge[k - 1] = Authored;
                    if (j == rc.y && j > 0) roomEdge[MapGrid.CellsPerChunk + k - n] = Authored;
                }
            }

            // 1. The bridges: the open cells of one border lie in one room (joined across the border where not here), open along the border.
            for (var side = 1; side <= 4; side++)
            {
                var bits = BridgeOf(chunk.coord, side);
                for (var k = 0; k < n; k++)
                {
                    if ((bits >> k & 1) == 0) continue;
                    var c = BridgeCell(side, k);
                    roomBridge[RoomFind(c)] = (byte)side;
                    if (k + 1 >= n || (bits >> k + 1 & 1) == 0) continue;
                    var d = side == 1 || side == 3 ? 1 : 0;                // along an east or west border the next cell lies north
                    RoomJoin(c, BridgeCell(side, k + 1));
                    if (roomEdge[d * MapGrid.CellsPerChunk + c] == Authored) continue;
                    Put(chunk, d, c, EdgeKind.Open);
                    roomEdge[d * MapGrid.CellsPerChunk + c] = KeepOpen;
                }
                // A doorway beside the bridge must not lead from the bridge's room back into it: the room on this side (the border's own
                // chunk, east and north) keeps off the cells behind the border's doorways.
                if (side > 2 || bits == 0) continue;
                var doorways = RoomBorder(chunk.coord, side == 1).doorways;
                for (var k = 0; k < n; k++) if ((doorways >> k & 1) != 0) roomBeside[BridgeCell(side, k)] |= (byte)(1 << side);
            }

            // 2. Every passage between two cells of one height and theme, by how open the floor is there (RoomLink), then by hash.
            var links = 0;
            for (var d = 0; d < 2; d++)
            for (var j = 0; j < n - d; j++)
            for (var i = 0; i < n - 1 + d; i++)
            {
                var a = MapGrid.LocalIndex(i, j);
                var b = d == 0 ? a + 1 : a + n;
                var e = d * MapGrid.CellsPerChunk + a;
                var kind = d == 0 ? chunk.east[a] : chunk.north[a];
                if (kind != EdgeKind.Open && kind != EdgeKind.Arch) continue;
                if (chunk.height[a] != chunk.height[b]) continue;          // C33's arch
                if (chunk.height[a] == ZoneHeight.Tall)
                {
                    // A hall is its zone; inside it a module's own doorways stay.
                    if (chunk.zone[a] != chunk.zone[b]) Put(chunk, d, a, EdgeKind.Arch);
                    else if (roomEdge[e] != Authored) Put(chunk, d, a, EdgeKind.Open);
                    continue;
                }
                if (Zone(chunk.zone[a]).theme != Zone(chunk.zone[b]).theme) continue; // a framed portal or a cased arch: it ends the room
                if (roomEdge[e] == Authored && kind == EdgeKind.Arch) continue;        // a designer's doorway stays one
                var link = InOneRoom(chunk, i, j, d) ? 0 : RoomLink(chunk, i, j, d, kind, chunk.zone[a] != chunk.zone[b]);
                var hash = MapHash.Hash(settings.seed, chunk.coord.x * n + i, chunk.coord.y * n + j, d == 0 ? MapHash.RoomEast : MapHash.RoomNorth, revision + 1);
                roomLinks[links++] = (ulong)link << 48 | (ulong)hash << 8 | (uint)e;
            }
            Array.Sort(roomLinks, 0, links);

            // 3. Join, openest first, while the room stays within its cap. A doorway the map already had joins no rooms here.
            // A carved or module room (link 0) stays whole; only a hall carved over lower floor can be too big for a room, and is cut.
            for (var l = 0; l < links && roomLinks[l] >> 48 < LinkDoorway; l++)
            {
                Ends(roomLinks[l], out var a, out var b);
                var ra = RoomFind(a);
                var rb = RoomFind(b);
                if (ra == rb) continue;
                if (RoomFits(ra, rb) || (roomLinks[l] >> 48 == 0 && roomSize[ra] + roomSize[rb] <= WholeRoomCells && (roomBridge[ra] == 0 || roomBridge[rb] == 0 || roomBridge[ra] == roomBridge[rb]))) RoomJoin(ra, rb);
            }

            // 4. A room under roomMinCells joins the smallest neighbour it has a passage to, again while it fits.
            for (var pass = 0; pass < MapGrid.CellsPerChunk; pass++)
            {
                int bestLink = -1, best = int.MaxValue;
                for (var l = 0; l < links; l++)
                {
                    Ends(roomLinks[l], out var a, out var b);
                    var ra = RoomFind(a);
                    var rb = RoomFind(b);
                    if (ra == rb) continue;
                    var least = Math.Min(roomSize[ra], roomSize[rb]);
                    if (least >= settings.roomMinCells || !RoomFits(ra, rb)) continue;
                    // The smallest room first, into its smallest neighbour; then the openest passage (the links' order).
                    var cost = least * 256 + roomSize[ra] + roomSize[rb];
                    if (cost < best) { best = cost; bestLink = l; }
                }
                if (bestLink < 0) break;
                Ends(roomLinks[bestLink], out var ja, out var jb);
                RoomJoin(ja, jb);
                var joined = (int)(roomLinks[bestLink] & 0xff);
                if (roomEdge[joined] != Authored) roomEdge[joined] = KeepOpen; // it may be the only way in
            }

            // 5. Inside a room open floor; between two rooms a doorway.
            for (var l = 0; l < links; l++)
            {
                Ends(roomLinks[l], out var a, out var b);
                var d = b == a + 1 ? 0 : 1;
                if (RoomFind(a) != RoomFind(b)) { Put(chunk, d, a, EdgeKind.Arch); continue; }
                // A doorway the map had inside the room ends nothing: wall or open floor, so the floor keeps about as much wall as before.
                var idle = roomLinks[l] >> 48 >= LinkDoorway && roomEdge[(int)(roomLinks[l] & 0xff)] != KeepOpen;
                Put(chunk, d, a, idle && MapHash.Unit((uint)(roomLinks[l] >> 8)) < settings.roomIdleWall ? EdgeKind.Wall : EdgeKind.Open);
            }
            ThinDoorways(chunk, links);
        }

        // 6. Between the same two rooms at most doorsPerPair doorways, no two side by side in one wall: the others are walled, the ones
        // the map already had kept first. Both rooms are whole (open floor inside), so one doorway keeps everything reachable.
        void ThinDoorways(MapChunk chunk, int links)
        {
            if (settings.doorsPerPair <= 0) return;
            for (var l = links - 1; l >= 0; l--)
            {
                Ends(roomLinks[l], out var a, out var b);
                var ra = RoomFind(a);
                var rb = RoomFind(b);
                if (ra == rb) continue;
                var d = b == a + 1 ? 0 : 1;
                if (roomEdge[d * MapGrid.CellsPerChunk + a] == Authored) continue;
                // Doorways of this pair that come later in the order: decided already.
                var kept = 0;
                for (var m = l + 1; m < links && kept < settings.doorsPerPair; m++)
                {
                    Ends(roomLinks[m], out var c, out var e);
                    var dm = e == c + 1 ? 0 : 1;
                    if ((dm == 0 ? chunk.east[c] : chunk.north[c]) != EdgeKind.Arch) continue;
                    var rc = RoomFind(c);
                    var re = RoomFind(e);
                    if (!((rc == ra && re == rb) || (rc == rb && re == ra))) continue;
                    var beside = dm == d && (d == 0 ? Math.Abs(c - a) == MapGrid.ChunkCells : Math.Abs(c - a) == 1 && c / MapGrid.ChunkCells == a / MapGrid.ChunkCells);
                    kept += beside ? settings.doorsPerPair : 1;
                }
                if (kept >= settings.doorsPerPair) Put(chunk, d, a, EdgeKind.Wall);
            }
        }

        const int LinkDoorway = 8;

        /// <summary>
        /// How open the floor is at a passage: 1 part of an open 2 x 2 bay, 2 an opening two cells wide or more, 3 a step along a
        /// corridor, 4 other, 5 a gap in a wall line (a doorway's place), then 6 across a zone border, and 8 a doorway the map had.
        /// (0: inside a carved or module room.)
        /// </summary>
        static int RoomLink(MapChunk chunk, int i, int j, int d, EdgeKind kind, bool zoneBorder)
        {
            if (kind == EdgeKind.Arch) return LinkDoorway;
            bool lineA = LineOpen(chunk, i, j, d, 1), lineB = LineOpen(chunk, i, j, d, -1);
            bool a1 = SideOpen(chunk, i, j, d, 0, 1), b1 = SideOpen(chunk, i, j, d, 1, 1), a2 = SideOpen(chunk, i, j, d, 0, -1), b2 = SideOpen(chunk, i, j, d, 1, -1);
            if ((lineA && a1 && b1) || (lineB && a2 && b2)) return 1;
            if (zoneBorder) return 6;
            if (lineA || lineB) return 2;
            if (!a1 && !b1 && !a2 && !b2) return 3;
            return (!a1 || !b1) && (!a2 || !b2) ? 5 : 4;
        }

        // The next edge of the same wall line, one cell up (or right) with s = 1, down (or left) with s = -1; the chunk's outside is shut.
        static bool LineOpen(MapChunk c, int i, int j, int d, int s)
        {
            if (d == 0) { j += s; return j >= 0 && j < MapGrid.ChunkCells && c.east[MapGrid.LocalIndex(i, j)] == EdgeKind.Open; }
            i += s;
            return i >= 0 && i < MapGrid.ChunkCells && c.north[MapGrid.LocalIndex(i, j)] == EdgeKind.Open;
        }

        // The edge beside the passage on its near (side 0) or far (side 1) cell, up (or right) with s = 1, down (or left) with s = -1.
        static bool SideOpen(MapChunk c, int i, int j, int d, int side, int s)
        {
            if (d == 0)
            {
                i += side;
                if (s < 0) j--;
                return j >= 0 && j < MapGrid.ChunkCells - 1 && c.north[MapGrid.LocalIndex(i, j)] == EdgeKind.Open;
            }
            j += side;
            if (s < 0) i--;
            return i >= 0 && i < MapGrid.ChunkCells - 1 && c.east[MapGrid.LocalIndex(i, j)] == EdgeKind.Open;
        }

        // Both cells lie in the same carved or module room (the last one over each) and the edge is open floor there.
        static bool InOneRoom(MapChunk c, int i, int j, int d)
        {
            var k = MapGrid.LocalIndex(i, j);
            if ((d == 0 ? c.east[k] : c.north[k]) != EdgeKind.Open) return false;
            int x = d == 0 ? i + 1 : i, y = d == 0 ? j : j + 1;
            for (var r = c.rooms.Length - 1; r >= 0; r--)
            {
                bool a = c.rooms[r].Contains(i, j), b = c.rooms[r].Contains(x, y);
                if (a || b) return a && b;
            }
            return false;
        }

        static void Ends(ulong link, out int a, out int b)
        {
            var e = (int)(link & 0xff);
            a = e % MapGrid.CellsPerChunk;
            b = e < MapGrid.CellsPerChunk ? a + 1 : a + MapGrid.ChunkCells;
        }

        static void Put(MapChunk chunk, int d, int a, EdgeKind kind)
        {
            if (d == 0) chunk.east[a] = kind; else chunk.north[a] = kind;
        }
    }

    public sealed partial class FrontRoomsMapCache
    {
        /// <summary>
        /// Two neighbouring cells lie in one room of the generated map: open floor between them and one theme on both sides (an Office border's
        /// framed portal ends a room). The world's own reading, with the start area, the EXIT and the station, is FrontRoomsMapWorld.SameRoom.
        /// </summary>
        public bool SameRoom(GridCoord a, GridCoord b) => Edge(a, b) == EdgeKind.Open && Generator.ZoneOf(a).theme == Generator.ZoneOf(b).theme;
    }
}
