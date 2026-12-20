using System.Collections.Generic;
using FrontRooms.Map;

// Rooms that end at doorways (Red 2026-12-20; FrontRoomsMapRooms.cs, MAP_GENERATION.md "Rooms that end at doorways"): the floor as it stands,
// read room by room. Read-only, no allocation once warm; on any map, with the room rule or without it (without it a room is whatever open floor
// joins, hundreds of cells at worst). Asked for by the zone look (分区光照), whose black and white fills the room the Relay is in and stops at its doorways.
public sealed partial class FrontRoomsMapWorld
{
    static readonly GridCoord[] RoomSteps = { new GridCoord(1, 0), new GridCoord(0, 1), new GridCoord(-1, 0), new GridCoord(0, -1) };
    readonly HashSet<GridCoord> roomSeen = new HashSet<GridCoord>();

    /// <summary>The map was generated with the room rule (MapSettings.doorRooms).</summary>
    public bool HasDoorRooms => Cache != null && Cache.Generator.DoorRooms;

    /// <summary>
    /// Two neighbouring cells lie in one room: both built, open floor between them, one theme on both sides. A doorway, a door (open, shut or
    /// broken), a pane, a wall, an Office border's framed portal and the floor-1 station's edge each end a room.
    /// </summary>
    public bool SameRoom(GridCoord a, GridCoord b) =>
        IsBuilt(a) && IsBuilt(b) && EffectiveEdge(a, b) == EdgeKind.Open && Cache.Generator.ZoneOf(a).theme == Cache.Generator.ZoneOf(b).theme && InStation(a) == InStation(b);

    /// <summary>
    /// The room round <paramref name="cell"/>, nearest cells first, into <paramref name="cells"/> (cleared first). With the room rule it holds at
    /// most MapSettings.roomCells cells, a Tall hall its zone (about 100), floor 1's first corridor a few more. False when the room holds more than
    /// <paramref name="cap"/> (the first cap cells are listed) or the cell is not built (none).
    /// </summary>
    public bool RoomCells(GridCoord cell, List<GridCoord> cells, int cap = 128)
    {
        cells.Clear();
        if (Cache == null || !IsBuilt(cell)) return false;
        roomSeen.Clear();
        roomSeen.Add(cell);
        cells.Add(cell);
        for (var q = 0; q < cells.Count; q++)
            foreach (var step in RoomSteps)
            {
                var next = cells[q] + step;
                if (roomSeen.Contains(next) || !SameRoom(cells[q], next)) continue;
                if (cells.Count >= cap) return false;
                roomSeen.Add(next);
                cells.Add(next);
            }
        return true;
    }
}
