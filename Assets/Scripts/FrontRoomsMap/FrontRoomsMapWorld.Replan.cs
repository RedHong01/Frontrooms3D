using System.Collections.Generic;
using FrontRooms.Map;
using UnityEngine;

/// <summary>
/// D, the way out comes to you (20_design.md section 9; Red 2026-11-12 21:26 PST "C+D"; MAP_GENERATION.md "Lost-player help"): the
/// map's half of a re-plan round a lost player. The game (FrontRooms3DGame.LostHelp.cs) asks on the lost watch's ReplanWanted and
/// runs three steps over two frames:
/// - ReplanExitStep (frame A): what may move (ReplanScope: the station with its key before the floor key, the EXIT with X when X's
///   piece is gone; only the EXIT after the key or with no station), the revisit shifts that are due taken early (ShiftDueChunks),
///   and the new X (FrontRoomsExitPlanner with a ReplanAsk, the cone widened 1, 2, 4).
/// - ReplanStationStep (frame B): the re-verify, the new station (FrontRoomsFloorStation.Plan with the ask; its carve set keeping the
///   pins' revisions) and the gain rule; any failure puts the carve that stood back on the cache.
/// - ReplanCommit (frame B): the old exit hold released, the new exit area and its inherited lock, the new station, the floor
///   bands retired, the passage revision touched.
/// Rule 11 / section 9: every old and new piece lies in gone chunks (not built, not failed, never dropped or dropped at least
/// shiftAfterSeconds ago) and every new one at least ReplanAsk.ringMin chunk rings from the player's, so nothing in view changes:
/// no RebuildChunk, no lamp mode on a built lamp (the bands' modes on chunks that are not gone wait for that chunk's next shift).
/// </summary>
public sealed partial class FrontRoomsMapWorld
{
    /// <summary>The new goal must be at least this much nearer by walking than the old one is by route (help must help).</summary>
    public const float ReplanGainMetres = 30f;
    /// <summary>The station planner's band tops with an ask: 10-20, 10-30, 10-40, 10-52 walking cells.</summary>
    public static readonly int[] ReplanStationBandTops = { 20, 30, 40, 52 };
    /// <summary>How far a kept X's N is walked for a station-only re-plan (cells).</summary>
    public const int ReplanKeptExitWalk = 128;

    // The cells SetFloorBands gave a mode (BandLamp), so RetireFloorBands can give them back.
    readonly List<GridCoord> floorBandModeCells = new List<GridCoord>();
    // After RetireFloorBands: the retired bands, the chunks that were not gone then (they keep the bands' piles and lamp modes
    // until their next shift: a return within 30 s finds the same room), and the band cells held by chunk.
    FloorBands retiredBands;
    readonly HashSet<GridCoord> retiredBandChunks = new HashSet<GridCoord>();
    readonly Dictionary<GridCoord, List<GridCoord>> retiredHeld = new Dictionary<GridCoord, List<GridCoord>>();

    /// <summary>Raised by every SetStation that holds a station (a floor's, or a re-plan's on the same floor): the cue driver takes the new one up.</summary>
    public int StationRevision { get; private set; }

    /// <summary>shiftAfterSeconds: a chunk left this long comes back rearranged.</summary>
    public float ShiftAfterSeconds => shiftAfterSeconds;

    /// <summary>
    /// D: a chunk nobody can see or remember as it is: not built, not failed, and never dropped on this floor or dropped at least
    /// shiftAfterSeconds ago (its revisit shift would change it anyway). A re-plan only moves pieces whose chunks are all gone.
    /// </summary>
    public bool ChunkGone(GridCoord chunk)
    {
        if (built.ContainsKey(chunk) || failedChunks.Contains(chunk)) return false;
        // H6: a handheld's chunk in flight (FrontRoomsMapWorld.PlaySteps.cs) is being built from the cache as it stands: not gone.
        if (PlayChunkInFlight(chunk)) return false;
        return !droppedAt.TryGetValue(chunk, out var left) || Time.time - left >= shiftAfterSeconds;
    }

    /// <summary>The chunk is built now.</summary>
    public bool ChunkBuilt(GridCoord chunk) => built.ContainsKey(chunk);

    /// <summary>The chunk was dropped on this floor and not built since: how many seconds ago.</summary>
    public bool ChunkDropped(GridCoord chunk, out float secondsAgo)
    {
        secondsAgo = 0f;
        if (!droppedAt.TryGetValue(chunk, out var left)) return false;
        secondsAgo = Time.time - left;
        return true;
    }

    /// <summary>The built chunks' coordinates (tools and tests).</summary>
    public void BuiltChunks(List<GridCoord> into)
    {
        into.Clear();
        into.AddRange(built.Keys);
    }

    /// <summary>A built chunk's root (null when not built): tests compare instance ids across a re-plan.</summary>
    public GameObject ChunkRoot(GridCoord chunk) => built.TryGetValue(chunk, out var c) ? c.root : null;

    /// <summary>
    /// D's pre-shift: every chunk within <paramref name="rings"/> chunks of <paramref name="centerChunk"/> whose revisit shift is due
    /// (dropped at least shiftAfterSeconds ago, not built or failed, not X's chunk, not pinned) is shifted now, as Stream would on its
    /// next build: the planners then read the layout the player will meet. Unbuilt only, so never seen. Returns how many.
    /// </summary>
    public int ShiftDueChunks(GridCoord centerChunk, int rings)
    {
        if (Cache == null) return 0;
        var due = new List<GridCoord>();
        foreach (var pair in droppedAt)
        {
            var c = pair.Key;
            if (ReplanAsk.Chebyshev(c, centerChunk) > rings || built.ContainsKey(c) || failedChunks.Contains(c)) continue;
            if (Time.time - pair.Value < shiftAfterSeconds || IsExitChunk(c) || Cache.IsPinned(c)) continue;
            due.Add(c);
        }
        due.Sort((a, b) => a.x != b.x ? a.x.CompareTo(b.x) : a.y.CompareTo(b.y));
        foreach (var c in due)
        {
            Cache.Shift(c);
            droppedAt.Remove(c);
            ShiftedChunks++;
            RetiredBandsShifted(c);
            // A97 item 6: the territory lamps release this chunk's circuits and work its partition out again (one handler at a
            // time, after the shift's bookkeeping; a handler that throws is logged).
            RaiseChunkShifted(c);
        }
        return due.Count;
    }

    /// <summary>The exit lamp hold round the current N back to Auto (the EXIT moves; its 5 x 5 lies in gone chunks, so no lamp is built there).</summary>
    public void ReleaseExitLamps()
    {
        if (!hasExitArea) return;
        for (var dy = -ExitLampHoldCells; dy <= ExitLampHoldCells; dy++)
        for (var dx = -ExitLampHoldCells; dx <= ExitLampHoldCells; dx++)
            SetLampMode(new GridCoord(exitFront.x + dx, exitFront.y + dy), ModuleLamp.Auto);
    }

    bool InExitHold(GridCoord cell) =>
        hasExitArea && Mathf.Max(Mathf.Abs(cell.x - exitFront.x), Mathf.Abs(cell.y - exitFront.y)) <= ExitLampHoldCells;

    /// <summary>
    /// The EXIT's 5 x 5 Approach: the cell lies within ExitLampHoldCells (Chebyshev) of N, the exit lamp hold's square, while the
    /// floor has an exit area. A97 item 6 never sheds it, so the way out and a Relay at the EXIT door stay readable
    /// (50_lamp_territory.md 2.2). False without an exit area.
    /// </summary>
    public bool InExitApproach(GridCoord cell) => InExitHold(cell);

    /// <summary>
    /// D: the floor bands off for the rest of a re-planned floor (design 1.8: a re-planned floor plays like a floor with no bands,
    /// A35's map; the old Pressure near a vanished EXIT would be darkness that lies). FloorBands is null from now on, so rooms dressed
    /// from now take the default piles; every cell SetFloorBands gave a mode goes back to Auto now when its chunk is gone, else at that
    /// chunk's next revisit shift (its lamps and piles are kept while the player may come back to it within 30 s): no lamp turns in
    /// view and no room changes on a quick return. The exit hold's cells keep the hold. Nothing on a floor without bands.
    /// </summary>
    public ReplanBandsRetired RetireFloorBands()
    {
        var r = new ReplanBandsRetired();
        if (floorBands == null) return r;
        r.had = true;
        retiredBands = floorBands;
        retiredBandChunks.Clear();
        retiredHeld.Clear();
        foreach (var c in built.Keys) retiredBandChunks.Add(c);
        foreach (var c in failedChunks) retiredBandChunks.Add(c);
        foreach (var pair in droppedAt)
            if (!ChunkGone(pair.Key)) retiredBandChunks.Add(pair.Key);
        // H6: a handheld's chunk in flight the player left less than shiftAfterSeconds ago (FrontRoomsMapWorld.PlaySteps.cs).
        PlayStepsBandHolds(retiredBandChunks);
        foreach (var cell in floorBandModeCells)
        {
            if (InExitHold(cell)) continue;
            var chunk = MapGrid.ChunkOf(cell);
            if (retiredBandChunks.Contains(chunk))
            {
                if (!retiredHeld.TryGetValue(chunk, out var list)) retiredHeld[chunk] = list = new List<GridCoord>();
                list.Add(cell);
                r.heldCells++;
                continue;
            }
            SetLampMode(cell, ModuleLamp.Auto);
            r.autoNow++;
        }
        r.heldChunks = retiredHeld.Count;
        floorBandModeCells.Clear();
        floorBands = null;
        floorBandsStation = default;
        return r;
    }

    /// <summary>The bands a re-plan retired (null when none): tests and the BANDS line.</summary>
    public FloorBands RetiredFloorBands => retiredBands;

    /// <summary>Band cells still held by chunk after a retire (tests).</summary>
    public int RetiredHeldCells
    {
        get
        {
            var n = 0;
            foreach (var list in retiredHeld.Values) n += list.Count;
            return n;
        }
    }

    /// <summary>The chunk keeps the retired bands' piles (tests).</summary>
    public bool RetiredBandsHold(GridCoord chunk) => retiredBandChunks.Contains(chunk);

    // A chunk's revisit shift (Stream, ShiftDueChunks): the retired bands' lamp modes held for it go back to Auto (the chunk is not
    // built: no lamp turns in view) and its rooms take the default piles from now on.
    void RetiredBandsShifted(GridCoord chunk)
    {
        retiredBandChunks.Remove(chunk);
        if (!retiredHeld.TryGetValue(chunk, out var list)) return;
        retiredHeld.Remove(chunk);
        foreach (var cell in list)
            if (!InExitHold(cell)) SetLampMode(cell, ModuleLamp.Auto);
    }

    void ForgetRetiredBands()
    {
        floorBandModeCells.Clear();
        retiredBands = null;
        retiredBandChunks.Clear();
        retiredHeld.Clear();
    }

    /// <summary>
    /// The chunks of the EXIT that stands (ReplanAsk.ExitPieceChunks round X), with the chunks of the floor bands' Pressure and
    /// Approach cells (the dark and held lamps that say "EXIT near") and of retired Pressure cells still held: X may move only
    /// when all are gone.
    /// </summary>
    public void ExitPieceNow(HashSet<GridCoord> into)
    {
        if (!hasExitArea) return;
        ReplanAsk.ExitPieceChunks(exitCell, exitStair, into);
        if (floorBands != null)
            foreach (var pair in floorBands.cells)
                if (pair.Value == FloorBand.Pressure || pair.Value == FloorBand.Approach) into.Add(MapGrid.ChunkOf(pair.Key));
        if (retiredBands != null)
            foreach (var pair in retiredHeld)
                foreach (var cell in pair.Value)
                    if (retiredBands.At(cell) == FloorBand.Pressure) { into.Add(pair.Key); break; }
    }

    /// <summary>The station's piece now: every chunk its carve touched.</summary>
    public void StationPieceNow(HashSet<GridCoord> into)
    {
        if (Cache != null) ReplanAsk.StationPieceChunks(Cache.Carve, into);
    }

    // The first chunk of a set that is not gone, for the reasons; false when all are.
    bool FirstNotGone(HashSet<GridCoord> chunks, out GridCoord which)
    {
        which = default;
        var found = false;
        foreach (var c in chunks)
        {
            if (ChunkGone(c)) continue;
            if (!found || c.x < which.x || (c.x == which.x && c.y < which.y)) which = c;
            found = true;
        }
        return found;
    }

    string NotGoneText(GridCoord c)
    {
        if (built.ContainsKey(c)) return "chunk " + c + " built";
        if (failedChunks.Contains(c)) return "chunk " + c + " failed";
        return droppedAt.TryGetValue(c, out var left) ? "chunk " + c + " left " + (Time.time - left).ToString("0") + " s ago" : "chunk " + c;
    }

    /// <summary>
    /// D's frame A. What may move, the pre-shift, and the new X. <paramref name="player"/> is the player's cell (built, not reserved:
    /// the game's gate), <paramref name="startArea"/> the floor's start area while it stands (else empty), <paramref name="currentExit"/>
    /// the game's exitPlan, <paramref name="stairRun"/> whether EXITs are walkable stairs, <paramref name="oldMetres"/> the lost watch's
    /// route metres to the old goal. The proposal's why is null when frame B may go on; scope Wait when a piece is not gone yet.
    /// Writes nothing but the pre-shift's revisit shifts and the chunk records the walks generate.
    /// </summary>
    public ReplanProposal ReplanExitStep(int floor, int floorSeed, int count, GridCoord player, CellRect startArea, ExitPlan currentExit, bool stairRun, float oldMetres)
    {
        var watch = System.Diagnostics.Stopwatch.StartNew();
        var p = new ReplanProposal
        {
            oldExit = currentExit,
            oldMetres = oldMetres,
            hadStation = hasStation && FloorHasStation,
            wasLocked = ExitLocked,
            oldExitCell = exitCell,
            oldStationE1 = hasStation ? station.e1In : default,
            ask = ReplanAsk.For(floorSeed, count, player, BuildRadius, ChunkGone),
        };
        if (Cache == null || !hasExitArea || !currentExit.found || currentExit.exitCell != exitCell)
        {
            p.why = "the floor has no EXIT";
            return p;
        }
        var stationMoves = p.hadStation && !StationKeyIsTaken;
        var exitPiece = new HashSet<GridCoord>();
        ExitPieceNow(exitPiece);
        var exitGone = !FirstNotGone(exitPiece, out var exitHeld);
        if (stationMoves)
        {
            var stationPiece = new HashSet<GridCoord>();
            StationPieceNow(stationPiece);
            if (FirstNotGone(stationPiece, out var stationHeld))
            {
                p.scope = ReplanScope.Wait;
                p.why = "the station's piece is not gone: " + NotGoneText(stationHeld);
                return p;
            }
            p.scope = ReplanScope.Station;
            p.moveStation = true;
            p.moveExit = exitGone;
            foreach (var c in stationPiece) p.oldChunks.Add(c);
        }
        else
        {
            if (!exitGone)
            {
                p.scope = ReplanScope.Wait;
                p.why = "X's piece is not gone: " + NotGoneText(exitHeld);
                return p;
            }
            p.scope = ReplanScope.Exit;
            p.moveExit = true;
        }
        // The revisit shifts due within the walks' reach, taken early (unbuilt chunks only).
        p.preShifted = ShiftDueChunks(p.ask.fromChunk, (p.ask.bandTop + MapGrid.ChunkCells - 1) / MapGrid.ChunkCells);
        if (p.moveExit)
        {
            // The new X keeps off every chunk the standing carve touches, and off a station that stays.
            if (Cache.Carve != null) p.ask.avoidChunks = new HashSet<GridCoord>(Cache.Carve.Touched);
            if (hasStation && !stationMoves)
            {
                p.ask.hasKeepAway = true;
                p.ask.keepAway = station.station;
            }
            FrontRoomsExitPlanner.BandFor(floor, out var lo, out var hi);
            var exit = default(ExitPlan);
            foreach (var cone in ReplanAsk.Cones)
            {
                p.ask.cone = cone;
                exit = stairRun
                    ? FrontRoomsExitPlanner.ChooseStairExit(Cache, startArea, player, floorSeed, lo, hi, p.ask)
                    : FrontRoomsExitPlanner.ChooseExit(Cache, startArea, player, floorSeed, lo, hi, p.ask);
                if (!exit.found) continue;
                p.exitCone = cone;
                break;
            }
            p.ask.avoidChunks = null;
            p.ask.hasKeepAway = false;
            if (exit.found)
            {
                p.exit = exit;
                foreach (var c in exitPiece) p.oldChunks.Add(c);
                ReplanAsk.ExitPieceChunks(exit.exitCell, exit.stair, p.newChunks);
            }
            else if (stationMoves) p.moveExit = false;
            else p.why = "no EXIT site in any band or cone";
        }
        p.msA = (float)watch.Elapsed.TotalMilliseconds;
        return p;
    }

    /// <summary>
    /// D's frame B, before any write the player could meet: the re-verify (the player may have crossed a chunk border; every old piece
    /// still gone, every new one still free), the new station (before the key; its carve set on the cache), and the gain rule. False,
    /// with the proposal's why, leaves the cache as it stood (the old carve put back). True: ReplanCommit may run this frame.
    /// </summary>
    public bool ReplanStationStep(ReplanProposal p, GridCoord player, CellRect startArea, FloorStationTemplate waiting, FloorStationTemplate desk)
    {
        var watch = System.Diagnostics.Stopwatch.StartNew();
        try { return StationStep(p, player, startArea, waiting, desk); }
        finally { p.msB = (float)watch.Elapsed.TotalMilliseconds; }
    }

    bool StationStep(ReplanProposal p, GridCoord player, CellRect startArea, FloorStationTemplate waiting, FloorStationTemplate desk)
    {
        p.why = null;
        if (p.scope == ReplanScope.Wait || (!p.moveExit && !p.moveStation)) { p.why = "nothing to move"; return false; }
        p.ask.from = player;
        p.ask.fromChunk = MapGrid.ChunkOf(player);
        foreach (var c in p.oldChunks)
            if (!ChunkGone(c)) { p.why = "an old piece came back into reach: " + NotGoneText(c); return false; }
        foreach (var c in p.newChunks)
            if (!p.ask.ChunkFree(c)) { p.why = "the new X came into reach: " + NotGoneText(c); return false; }
        if (p.moveStation)
        {
            if (waiting == null && desk == null) { p.why = "no station module"; return false; }
            var exit = p.moveExit ? p.exit : p.oldExit;
            if (!p.moveExit)
            {
                // The kept X: the walk from the player's cell to its N, so the planner's reach covers it.
                var steps = exit.stair
                    ? FrontRoomsExitPlanner.WalkStepsAround(Cache, startArea, player, exit.frontCell, exit.ExitArea, ReplanKeptExitWalk)
                    : FrontRoomsExitPlanner.WalkStepsTo(Cache, startArea, player, exit.frontCell, exit.exitCell, ReplanKeptExitWalk);
                if (steps < 0) { p.why = "the kept EXIT's N is not on foot within " + ReplanKeptExitWalk + " cells"; return false; }
                exit.distance = steps + 1;
            }
            p.oldCarve = Cache.Carve;
            StartGroupPlan plan = null;
            try
            {
                foreach (var cone in ReplanAsk.Cones)
                {
                    foreach (var top in ReplanStationBandTops)
                    {
                        p.ask.cone = cone;
                        p.ask.stationBandMin = FrontRoomsFloorStation.WalkMin;
                        p.ask.stationBandMax = top;
                        plan = FrontRoomsFloorStation.Plan(Cache, waiting, desk, startArea, player, exit, 1, false, false, p.ask);
                        if (!plan.Ready) continue;
                        p.stationCone = cone;
                        p.stationBandMax = top;
                        break;
                    }
                    if (plan != null && plan.Ready) break;
                }
            }
            catch (System.Exception e)
            {
                Debug.LogException(e);
                plan = null;
            }
            if (plan == null || !plan.Ready)
            {
                Cache.SetCarve(p.oldCarve, true);
                p.why = "no station fits" + (plan != null ? " (" + plan.floor.miss + ")" : " (an exception)");
                return false;
            }
            p.station = plan;
            foreach (var c in plan.mapCarve.Touched) p.newChunks.Add(c);
            p.goalWalkCells = plan.floor.walkCells;
        }
        else p.goalWalkCells = p.exit.distance;
        p.newMetres = p.goalWalkCells * MapGrid.CellSize;
        if (p.newMetres + ReplanGainMetres > p.oldMetres)
        {
            if (p.moveStation) Cache.SetCarve(p.oldCarve, true);
            p.station = null;
            p.why = "not nearer: " + p.newMetres.ToString("0") + " m by walk against " + p.oldMetres.ToString("0") + " m by route (" + ReplanGainMetres.ToString("0") + " m gain asked)";
            return false;
        }
        return true;
    }

    /// <summary>
    /// D's commit (frame B, after ReplanStationStep): the old exit hold released and the new exit area set (its lock inherited: the
    /// new EXIT is locked when the old one was and the floor key rule stands), the new station held (the old set forgotten, its
    /// key at the new KeySpot), the floor bands retired, the passage revision touched. Touches only gone chunks and objects hidden
    /// by construction. The game makes the stairwell or shell, the logs, the event and the cue driver's step.
    /// </summary>
    public ReplanBandsRetired ReplanCommit(ReplanProposal p)
    {
        var watch = System.Diagnostics.Stopwatch.StartNew();
        var wasLocked = ExitLocked;
        if (p.moveExit)
        {
            ReleaseExitLamps();
            SetExitArea(p.exit.exitCell, p.exit.stair);
        }
        if (p.moveStation && !SetStation(p.station, p.station.floor.module))
            Debug.LogError("[FrontRoomsMap] REPLAN: the map refused the new station (its carve is not the cache's)");
        if (wasLocked && floorKey) SetExitLocked(true);
        var bands = RetireFloorBands();
        TouchPassageRevision();
        p.msCommit = (float)watch.Elapsed.TotalMilliseconds;
        return bands;
    }
}
