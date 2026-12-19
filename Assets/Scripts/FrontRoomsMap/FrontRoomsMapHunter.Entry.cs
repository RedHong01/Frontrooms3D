using System.Collections.Generic;
using FrontRooms.Map;
using UnityEngine;

/// <summary>
/// The sound layer's read-only hook for the steps (the sound design line's 2026-12-18 proposal, item 5; the shape agreed with
/// the level design line 12-18 23:4x): the doorway the Relay will come through. TryPathEntryToPlayer gives the point where its
/// path toward the player first enters the player's room set, the last opening it crosses on that path: a doorway, a door
/// (shut or open), an arch, a window, or the open edge where the set's walk stopped. The path is the steepest way down the
/// player field (the field W measures, with its edge costs, diagonals by its own rule); the room set is
/// FrontRoomsWayfinding.RoomSet, the W1 lamps' own "your room", so the steps and the lamps agree. The point is the opening's
/// middle on the floor (FrontRoomsMapWorld.CrossingPoint; a diagonal step's shared corner). False while the player sees it
/// (PlayerSeesRelay), when it is not on the map, when it stands in the set, or when the field has no path from it (beyond
/// PlayerFieldCap). Worked out again only when its cell, the player's cell (the last tick's feet) or the map's passages
/// (PassageRevision) change; it builds the player field only as the next tick would (EnsurePlayerField: same root, same
/// revision), so it changes nothing in the hunter. Main thread (RoomSet's shared scratch).
/// </summary>
public sealed partial class FrontRoomsMapHunter
{
    // A path is at most PlayerFieldCap of field metres, at least an orthogonal step each: a bound with room to spare.
    const int EntryMaxSteps = 256;
    static readonly GridCoord[] EntrySides = { new GridCoord(1, 0), new GridCoord(-1, 0), new GridCoord(0, 1), new GridCoord(0, -1) };

    readonly List<GridCoord> entrySet = new List<GridCoord>();
    readonly HashSet<GridCoord> entryInSet = new HashSet<GridCoord>();
    GridCoord entryFrom, entryTo;
    int entryRevision;
    bool entryReady, entryHas;
    Vector3 entryPoint;

    /// <summary>
    /// The point (on the floor, world space) where the Relay's path toward the player first enters the player's room set: the
    /// last opening it crosses before the player's room. False in sight, off the map, in the same set, or with no path.
    /// </summary>
    public bool TryPathEntryToPlayer(out Vector3 point)
    {
        point = default(Vector3);
        if (caught || world == null || world.Cache == null || !OnMap || PlayerSeesRelay) return false;
        var playerCell = world.CellOf(sightFeet);
        var myCell = world.CellOf(position);
        var revision = world.PassageRevision;
        if (!entryReady || entryFrom != myCell || entryTo != playerCell || entryRevision != revision)
        {
            entryHas = WorkOutEntry(myCell, playerCell, out entryPoint);
            entryFrom = myCell;
            entryTo = playerCell;
            entryRevision = revision;
            entryReady = true;
        }
        point = entryPoint;
        return entryHas;
    }

    // Down the player field from the Relay's cell, a cell at a time, to the first cell inside the player's room set.
    bool WorkOutEntry(GridCoord from, GridCoord player, out Vector3 point)
    {
        point = default(Vector3);
        FrontRoomsWayfinding.RoomSet(world, player, entrySet);
        if (entrySet.Count == 0) return false;
        entryInSet.Clear();
        foreach (var c in entrySet) entryInSet.Add(c);
        if (entryInSet.Contains(from)) return false;
        EnsurePlayerField(player);
        var here = playerField.DistanceTo(from);
        if (float.IsPositiveInfinity(here)) return false;
        var cell = from;
        for (var i = 0; i < EntryMaxSteps; i++)
        {
            if (!EntryStep(cell, here, out var next, out var nextMetres, out var diagonal)) return false;
            if (entryInSet.Contains(next))
            {
                point = diagonal ? (world.CellCenter(cell) + world.CellCenter(next)) * .5f : world.CrossingPoint(cell, next);
                return true;
            }
            cell = next;
            here = nextMetres;
        }
        return false;
    }

    // The neighbour the field reached this cell from: the least of its distance plus the step's cost (the field's own edge
    // costs, from the neighbour's side as the field was built), strictly nearer the player. An orthogonal step wins a tie.
    bool EntryStep(GridCoord cell, float here, out GridCoord best, out float bestMetres, out bool diagonal)
    {
        best = cell;
        bestMetres = here;
        diagonal = false;
        var bestKey = float.PositiveInfinity;
        var cache = world.Cache;
        foreach (var s in EntrySides)
        {
            var n = new GridCoord(cell.x + s.x, cell.y + s.y);
            if (!world.IsBuilt(n) || cache.Edge(n, cell) == EdgeKind.Wall) continue;
            var cost = world.OpeningCostBetween(n, cell);
            if (float.IsPositiveInfinity(cost)) continue;
            var d = playerField.DistanceTo(n);
            if (float.IsPositiveInfinity(d) || d >= here - 1e-4f) continue;
            var key = d + FrontRoomsMapPathField.Orthogonal + cost;
            if (key >= bestKey - 1e-4f) continue;
            bestKey = key;
            best = n;
            bestMetres = d;
            diagonal = false;
        }
        for (var k = 0; k < 4; k++)
        {
            var n = new GridCoord(cell.x + (k < 2 ? 1 : -1), cell.y + ((k & 1) == 0 ? 1 : -1));
            if (!EntryDiagonalOpen(cell, n)) continue;
            var d = playerField.DistanceTo(n);
            if (float.IsPositiveInfinity(d) || d >= here - 1e-4f) continue;
            var key = d + FrontRoomsMapPathField.Diagonal;
            if (key >= bestKey - 1e-4f) continue;
            bestKey = key;
            best = n;
            bestMetres = d;
            diagonal = true;
        }
        return best != cell;
    }

    // The field's diagonal rule (FrontRoomsMapPathField.Build): the four cells of the 2 x 2 block built, its four inner edges Open.
    bool EntryDiagonalOpen(GridCoord a, GridCoord b)
    {
        var s1 = new GridCoord(b.x, a.y);
        var s2 = new GridCoord(a.x, b.y);
        if (!world.IsBuilt(a) || !world.IsBuilt(b) || !world.IsBuilt(s1) || !world.IsBuilt(s2)) return false;
        var cache = world.Cache;
        return cache.Edge(a, s1) == EdgeKind.Open && cache.Edge(a, s2) == EdgeKind.Open
            && cache.Edge(s1, b) == EdgeKind.Open && cache.Edge(s2, b) == EdgeKind.Open;
    }
}
