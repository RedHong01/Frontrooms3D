using FrontRooms.Map;

/// <summary>
/// Which set a place gets (Red 2026-12-20, "这3个可以取决于玩家在哪个地方死的"): the guard's room where the key is = the wall TV seen from below;
/// an Office zone = the desk monitor; everywhere else (Level 0, the pool, Run! rooms, the start rooms, the stairwells) = the TV on its cart.
/// The guard's room is the map's station on every floor: floor 1's reception (Station_FrontDesk_4x4: the guard's terminal, the stair key on the
/// SILENT ALARM plate) and the rooms below it with the wall key cabinet (Station_Waiting_3x2, Station_Desk_3x3). Each of the three modules
/// hangs Kit_CRTTV_Station on one of its own walls, and InStation is the module's footprint, so it holds in Office zones too.
/// </summary>
internal static class FrontRoomsCaughtTvPlace
{
    internal static FrontRoomsCaughtTvSet Rule(bool station, ZoneTheme theme)
    {
        return station ? FrontRoomsCaughtTvSet.Station : theme == ZoneTheme.Office ? FrontRoomsCaughtTvSet.Office : FrontRoomsCaughtTvSet.Cart;
    }

    /// <summary>The set of the place the player stands in now. A hidden player stands at the spot's hide point, so the spot's place counts. The
    /// start rooms and the stairwells read as the zone their door opens onto (ZoneOf), always Level 0 by the planners' own rule.</summary>
    internal static FrontRoomsCaughtTvSet Of(FrontRoomsMapWorld map)
    {
        if (map == null || map.Cache == null || map.Player == null) return FrontRoomsCaughtTvSet.Cart;
        var cell = map.CellOf(map.Player.position);
        return Rule(map.InStation(cell), map.ZoneOf(cell).theme);
    }
}
