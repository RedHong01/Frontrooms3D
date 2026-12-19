#if FRONTROOMS_RELAY_V2
using System;
using System.Collections.Generic;
using System.Globalization;
using FrontRooms.Map;
using UnityEngine;

/// <summary>
/// A97 item 8, the first lesson (research/relay_pursuit/50_lamp_territory.md 4.1, 4.2; A99, Red 2026-12-09: all as recommended),
/// the hunter's half, compiled only with FRONTROOMS_RELAY_V2.
/// - The learning window (IFrontRoomsRelayHunterLearning: the director's FrontRoomsLearningWindow sets LearningWindow): no lock-on
///   beyond CloseLockOnMetres (LearningCapsV2, read by V4b's meter: held at GateLevel unless the player is within 9 m, measured as
///   C37's hold measures it; no gate hold is logged, the stare drops after 1.5 s; "almost" still plays), and the quiet-player
///   sweep's waypoint 1 at W 16-20 m with the legs into and out of it at W 16 m or more (V3b).
/// - The show stop (4.1), only while the run's wall traces are bound to this map (FrontRoomsRelayTraces.Current, its World this map)
///   and the run has no S3 gallery (RelayTraces.RunHadGallery: S3 teaches A99 there); otherwise nothing here runs and every
///   dispatch is today's. CS5 (Red 2026-12-19 「暗电路交给 W1 的痕迹」; 教程设计's 20_requests.md CS5, 10_proposal.md 3c): the show
///   leaves a wall trace where the shed circuit was (the lamp shed is off: territoryShed); the rules below read "the trace" for
///   "the shed" and the trace areas (FrontRoomsLampCircuits' partition, the traces' own instance) for the circuits. Tried at the run's first encounter that can try (a
///   dispatch: FirstSend, Normal or Relaxed; never a sweep, a handoff or tools) and, while no show has shed, at the dispatches among
///   the encounters after it, within ShowTries encounters from the first that tried or was skipped, its own included (a sweep's
///   encounter counts and tries nothing; ShowStopEncounters): a dispatch whose step-in comes due clear (every Arrive rule kept) holds it, backstage,
///   while it looks for a show circuit: at once, then every ShowRetrySeconds (the re-pick cadence), for at most ShowSearchSeconds
///   of game time from the first step-in that came due (re-picks included). A first send held so keeps its ladder's rules for the
///   player where they stand now, frame by frame (FirstSendHeldKeepsV2: the rung it was placed from or a better one, as FirstSend
///   reads them), else it is placed again (the step-in's re-pick, the search's clock running on); a dispatch's own step-in
///   re-check (W 39 m, unseen) runs every frame as ever, so the step-in (a pick, or the time up) comes only on a frame it passed.
///   A re-placement within the hold's ShowSearchSeconds (the rung lost, or the step-in refused) starts no fresh arrive delay
///   (ShowHoldKeepsDueV2): the new placement is searched from at the search's next ShowRetrySeconds tick; one that ends after
///   them has its arrive delay as ever. One line a try (ShowStopLogged): "show: (circuit) at (m) m from (cell) ..." or "show:
///   none (...)", the none line with its last search's rejections rule by rule (ShowRejections; LastShowRejections).
///   A try is spent only when a show can be reached from where the Relay steps in (the show's reach, ShowReachV2, once, just
///   before the try's first search: the search's own walk from its cell, then rule 2's 15-30 m straight with W at most 30 m and
///   rule 5's way kept off the player; neither the player's view nor the lamps are read). The hold begins as the step-in comes due,
///   its try waiting: a first send held so first keeps its rung or is placed again, so the reach is read where it would search
///   from. With no cell passing, the step-in comes at once, no try is spent and one line says so ("show: skipped (...)"); a hold
///   that ends before its first search (the encounter over) spends no try and says nothing. The ShowTries encounters count from
///   the run's first dispatch that tried or was skipped, its own included (ShowStopEncounters), so the show stays among the
///   run's first encounters whichever way it began.
///   Found: it steps in, listens its 1.5 s, walks to the show cell at hunt pace (no shut door on the
///   way: travel paints nothing), stands ShowStandSeconds (Listen; the head canvasses by standing) and the area takes its trace at presence 3.0 (LeaveTraceAt at
///   the end of the stand if it has not): FrontRoomsRelayTraces marks that trace TraceInfo.show ("show-stop success":
///   ShowStopDone, no more tries). Then its real call: the dispatch's OPEN licences for the way from where it stands added to
///   those it holds, and today's cautious hunt to the estimate. A hunt elsewhere (a noise, a glimpse), a lock-on, a WALL on the
///   walk, a handoff or the encounter's end cuts it short (no trace: the next encounter tries again).
/// - The show circuit (FindShowV2), for the player where they stand now and the Relay where it was placed:
///   (1) the player sees the show cell (its 1.6 m and 1.95 m points, RelayInView's two) from their eye or from one of the next
///       ShowRouteCells cells of their way toward the FLOW target (KeepWayV2, the first send's keep-clear way's own sources: the
///       way the wall arrows point, FrontRoomsWayfinding, from their cell when it is theirs to that target now, on to it or by the
///       frontier rule to the edge of the built map; else a walking
///       route, ShowWalkFieldV2, for a player the FLOW field reaches: no wall, no intact pane, doors at the path field's cost, a
///       diagonal only round a corner of four open edges with no column; the FLOW field's steepest descent, the keep-out's last
///       resort, is never read here) at their eye height, through open edges, arches, door vision panels and window glass
///       (ShowSightV2: a physics line that passes a lite inside its glass and an intact pane);
///   (2) it lies ShowMinMetres-ShowMaxMetres (15-30 m) from the player's feet in a straight line (flat), beyond the 12 m calm
///       sight, and at W FirstSendMaxW (30 m) or less, so stage 1 runs while it stands there; from a route cell that sees it,
///       15-30 m (flat) from that cell too, so it is beyond the calm sight wherever the player sees it;
///   (3) C32's far side and keep-outs as the first send's ladder reads them now (FirstSendExcluded, FarSide: floor 1's station
///       layout with the exit field from N and the walk D..N; else the FLOW target's field, more than 2 cells off the way the
///       ladder keeps clear, FlowRoute, whose first cells rule 1 reads; with neither, behind the player), for the show cell and
///       for every cell its circuit would shed
///       (FrontRoomsRelayTraces.TraceableCellsOf): each on the far side, more than 2 cells (Chebyshev) off that way or the walk
///       D..N (the strip, X's band, the station and its ring; a floor station's walk), off the player's cell and the route cells
///       rule 1 reads (ShowCircuitKeepsOffV2), so the dark never lies on the way the arrows point;
///   (4) at least ShowLitCells lit cells (a lamp Steady, Stutter, Failing or Dim, not shed) on that line between the viewpoint's
///       cell and the circuit, and none shed, so the hole reads;
///   (5) FrontRoomsRelayTraces.CanTrace (LeaveTraceAt's own rules) with the show cell among the cells it traces; reachable from the
///       Relay within ShowWalkCells walking cells with no shut door (Ajar ones it pushes), the way never nearer the player than
///       where it stands or its calm sight, whichever is less; its body fits there.
///   The nearest by walking first (then the search's order); at most ShowSightTests candidates take the sight tests. Nothing here
///   draws from the run's random sequence.
/// </summary>
public sealed partial class FrontRoomsMapHunter : IFrontRoomsRelayHunterLearning
{
    /// <summary>
    /// The show stop is tried this many times at most, within this many encounters from the first try, its own included (the run's
    /// first that can, then the dispatches among the next ones while none has shed; a sweep's encounter counts, untried).
    /// </summary>
    public const int ShowTries = 3;
    /// <summary>The search: every ShowRetrySeconds (the re-pick cadence) for at most ShowSearchSeconds from the step-in it holds; the stand.</summary>
    public const float ShowSearchSeconds = 10f, ShowRetrySeconds = .5f, ShowStandSeconds = 4f;
    /// <summary>Rule 2: straight (flat) metres from the player's feet.</summary>
    public const float ShowMinMetres = 15f, ShowMaxMetres = 30f;
    /// <summary>Rule 1: the route's next cells the player may see it from; rule 5: walking cells from the Relay; rule 4: lit cells between.</summary>
    public const int ShowRouteCells = 4, ShowWalkCells = 8, ShowLitCells = 2;
    /// <summary>Rule 1's bound: at most this many candidates (nearest by walking first, the body fitting) take the sight tests a search; the rest count as untested.</summary>
    public const int ShowSightTests = 32;
    /// <summary>
    /// A40: the way the generic first send keeps clear (FlowRoute, LastFlowRoute) and rule 1 reads (KeepWayV2), at most this many
    /// cells, the player's own first.
    /// </summary>
    public const int KeepWayCells = 64;
    // Glass a sight line may pass, at most.
    const int ShowSightHops = 4;

    /// <summary>A show circuit as the search picked it (LastShowPick; tools and tests).</summary>
    public struct ShowStopPick
    {
        /// <summary>The circuit, and the cell the Relay stands in (its centre: point).</summary>
        public FrontRoomsLampCircuits.Key circuit;
        public GridCoord cell;
        public Vector3 point;
        /// <summary>Straight flat metres from the player's feet, W there, walking cells from the Relay (no shut door).</summary>
        public float metres, w;
        public int walk;
        /// <summary>The player's cell; the viewpoint that sees it (view 0: the player's own eye; k: the k-th cell of their route) and its cell; lit cells on that line.</summary>
        public GridCoord playerCell, viewCell;
        public int view, lit;
        /// <summary>Straight flat metres from that viewpoint's eye to the show cell (rule 2 holds there too).</summary>
        public float viewMetres;
    }

    /// <summary>
    /// Why a show search found nothing (LastShowRejections, FindShowForTools, ShowReachableForTools): one search's rejections, rule
    /// by rule, in the search's order; each cell counts once, for the first rule that left it out. Fields only, nothing allocated.
    /// </summary>
    public struct ShowRejections
    {
        /// <summary>The searches the try ran (these counts are its last one's); 0 for the show's reach alone (a skipped step-in, ShowReachableForTools).</summary>
        public int searches;
        /// <summary>The cells the Relay's walk reached: ShowWalkCells at most, no shut door (Ajar ones it pushes), its own cell left out.</summary>
        public int walked;
        /// <summary>Not built, or kept out as the first send's ladder keeps them (FirstSendExcluded). The show's reach does not read it.</summary>
        public int excluded;
        /// <summary>Out of ShowMinMetres-ShowMaxMetres (15-30 m) straight (flat) from the player's feet.</summary>
        public int distance;
        /// <summary>W over FirstSendMaxW (30 m).</summary>
        public int w;
        /// <summary>Not on the far side (FarSide). The show's reach does not read it.</summary>
        public int nearSide;
        /// <summary>The way there comes nearer the player than where the Relay stands or its calm sight, whichever is less.</summary>
        public int wayNear;
        /// <summary>FrontRoomsRelayTraces.CanTrace refused (the area, the cell, the cap). The show's reach does not read it.</summary>
        public int cannotShed;
        /// <summary>A cell its circuit would shed lies off the far side or within 2 cells of the player's way (ShowCircuitKeepsOffV2). The show's reach does not read it.</summary>
        public int circuitNear;
        /// <summary>The cells every rule above kept: the candidates, nearest by walking first.</summary>
        public int candidates;
        /// <summary>Candidates, each once: its body does not fit; no viewpoint sees both its points; seen, but each line that sees it has too few lit cells or a shed one; past the ShowSightTests cap, never tested.</summary>
        public int bodyMisfit, notSeen, fewLit, untested;
        /// <summary>
        /// Candidate and route viewpoint pairs left out as out of 15-30 m (flat) from that viewpoint (the player's own eye is never out): a
        /// count of pairs, not of candidates (a candidate also counts in notSeen or fewLit), so the none line names it apart, in times.
        /// </summary>
        public int viewOut;
        /// <summary>The show's reach only: the cells that pass it (walked, within 15-30 m, W at most 30 m, the way kept off the player).</summary>
        public int reachable;
    }

    // Run-level (Park and Disarm keep them): tries spent, encounters since the window opened (the run's first try or first skipped
    // dispatch, its own included; 0 before it), a show shed.
    int showTriesV2, showEncountersV2;
    bool showDoneV2;
    // This dispatch: a show wanted at its step-in, the search holding it (its try still waiting for its first search; its clock, its
    // retry, searches run, the first send placed again meanwhile), a pick to walk to.
    bool showWantedV2, showSearchingV2, showTryPendingV2, showPickedV2;
    float showSearchClockV2, showRetryV2;
    int showSearchesV2, showRepicksV2;
    ShowStopPick showPickV2;
    // The show under way: walking, standing, its trace seen; the wall traces it marked and their show count at the mark.
    bool showWalkV2, showStandV2, showShedV2;
    FrontRoomsRelayTraces showLampsV2;
    int showMarkV2;
    // Scratch: the viewpoints (cells, eyes), the route, the candidates (cells, walking cells, order), the first send's kept-clear way
    // kept round the search (LastFlowRoute), and the player's way rule 1 reads its cells from (KeepWayV2).
    readonly List<GridCoord> showViewCellsV2 = new List<GridCoord>(), showRouteV2 = new List<GridCoord>(), showCandV2 = new List<GridCoord>(), flowKeepV2 = new List<GridCoord>();
    readonly List<GridCoord> showWayReadV2 = new List<GridCoord>();
    readonly List<Vector3> showViewEyesV2 = new List<Vector3>();
    readonly List<int> showDepthV2 = new List<int>(), showOrderV2 = new List<int>();
    // The walking route toward the FLOW target (KeepWayV2's second source: no cue driver on this map, or its arrows not this target's
    // way now): its field and the FLOW field from the same target that says whether there is one where the caller does not know
    // (each made on first use, the walk's only for a player within that field's reach), and the way it gave (the player's cell
    // first, KeepWayCells at most), kept for the player's cell, the target and the passage revision it was worked out for. The walk may run to twice the FLOW field's cap (the show stop survey's walking way reaches as far):
    // where that field's way crosses an intact pane or cuts a column's corner, the walk round is longer.
    const float ShowWayReachMetres = 2f * SourceFieldCap;
    ShowWalkFieldV2 showWayFieldV2;
    FrontRoomsMapPathField showWayFlowV2;
    readonly List<GridCoord> showWayV2 = new List<GridCoord>();
    bool showWayReadyV2;
    GridCoord showWayPlayerV2, showWayTargetV2;
    int showWayRevisionV2;
    // The source the last KeepWayV2 read: 1 the arrows' way, 2 the walking route, 0 neither (KeepWayForTools).
    int keepWaySourceV2;
    // Rule 3 for the circuit: its verdict once per circuit a search, and the cells it would shed (scratch).
    readonly Dictionary<FrontRoomsLampCircuits.Key, bool> showCircuitOkV2 = new Dictionary<FrontRoomsLampCircuits.Key, bool>();
    readonly List<GridCoord> showShedCellsV2 = new List<GridCoord>();
    // The rejections: the search running now (FindShowV2's scratch, a tool's search too), this try's last search, the last show
    // line's (LastShowRejections), and the show's reach at the last step-in it looked at.
    ShowRejections showRejectV2, showTryRejectV2, showLastRejectV2, showReachV2;
    // A first send the search holds (FirstSendHeldKeepsV2): what its ladder reads, kept while the player's cell, the Relay's cell, the
    // passages, the station's layout, the FLOW target and the cue driver's field (the one reading this map, and its rebuild count:
    // the arrows' way its keep-clear way may follow) stay as they were.
    bool heldReadyV2, heldLayoutV2, heldTargetV2, heldExcludedV2, heldByFieldV2, heldFarV2, heldArriveV2;
    GridCoord heldPlayerV2, heldRelayV2, heldFlowV2;
    int heldRevisionV2, heldDepthV2, heldWayRevisionV2;
    FrontRoomsWayfinding heldWayV2;

    /// <summary>IFrontRoomsRelayHunterLearning (A97 item 8, 50_lamp_territory.md 4.2): the run's learning window is open; the director sets it. Park and Disarm keep it.</summary>
    public bool LearningWindow { get; set; }
    /// <summary>Show stop tries spent this run (ShowTries at most), and whether a show has shed (then no more tries).</summary>
    public int ShowStopTries => showTriesV2;
    public bool ShowStopDone => showDoneV2;
    /// <summary>
    /// Encounters since the show stop's window opened, its own included (0 before it): the window opens at the run's first dispatch
    /// whose step-in came due and either tried the show or was skipped (no show could be reached from it); from then on a Dispatch
    /// (skipped ones too) or a sweep placement starts one, a handoff or tools never. Tries come only in the first ShowTries of them.
    /// </summary>
    public int ShowStopEncounters => showEncountersV2;
    /// <summary>The show stop holds the step-in now: its search, or before the try's first search a held first send placed again.</summary>
    public bool ShowStopSearching => showSearchingV2;
    /// <summary>
    /// The searches the show stop's try has run so far (at once as it is spent, then one every ShowRetrySeconds); else the last
    /// try's (a hold before its first search, or a skipped one, leaves it so); 0 before any.
    /// </summary>
    public int ShowStopSearches => showSearchesV2;
    /// <summary>The walk to the show cell or the stand there is under way.</summary>
    public bool ShowStopUnderWay => showWalkV2 || showStandV2;
    /// <summary>The last show circuit picked (default before one).</summary>
    public ShowStopPick LastShowPick => showPickV2;
    /// <summary>The last try's line, and what came of it ("show: skipped (...)" for a step-in no show could be reached from).</summary>
    public string LastShowReport { get; private set; } = "";
    /// <summary>
    /// The rejections behind the last show line (tools and bots): a try's last search (searches: how many it ran; a pick's search
    /// stops at its pick), or for a skipped step-in the show's reach (searches 0). Default before any line.
    /// </summary>
    public ShowRejections LastShowRejections => showLastRejectV2;
    /// <summary>
    /// One line a try ("show: (circuit) at (m) m from (cell) ..." or "show: none (...)"), and one for a step-in no show could be
    /// reached from ("show: skipped (...)": no try), for the game's log.
    /// </summary>
    public event Action<string> ShowStopLogged;

    // CS5: the run's wall traces bound to this map, while the run has no S3 gallery (S3 teaches A99 there); null otherwise (the show
    // stop then never runs).
    FrontRoomsRelayTraces TerritoryV2
    {
        get
        {
            var t = FrontRoomsRelayTraces.Current;
            return t != null && world != null && ReferenceEquals(t.World, world) && !t.RunHadGallery ? t : null;
        }
    }

    // A show is wanted for a dispatch: the wall traces on for this map (and no S3 gallery), no show trace yet, a try left, and this encounter within
    // the ShowTries of the window (any encounter before the window opens may open it).
    bool ShowWantedV2() => !showDoneV2 && showTriesV2 < ShowTries && showEncountersV2 <= ShowTries && TerritoryV2 != null;

    // A new encounter (Dispatch, Sweep): once the window is open (the run's first try, or its first dispatch skipped) it counts
    // toward the ShowTries encounters the tries may use.
    void NoteShowEncounterV2()
    {
        if (showEncountersV2 > 0) showEncountersV2++;
    }

    // The window opens at the run's first dispatch that tried the show or was skipped: its encounter is the first of the ShowTries.
    void OpenShowWindowV2()
    {
        if (showEncountersV2 == 0) showEncountersV2 = 1;
    }

    // A try spent; the first opens the window unless a skipped dispatch has.
    void SpendShowTryV2()
    {
        showTriesV2++;
        OpenShowWindowV2();
    }

    // The learning window: the meter held under GateLevel while the player is beyond C37's 9 m (straight, as its hold measures it).
    bool LearningCapsV2(Vector3 playerFeet) => LearningWindow && Vector3.Distance(position, playerFeet) > CloseLockOnMetres;

    // ---------- The search, holding the step-in ----------

    // TickArriveV2's first step: the search's clock (game time from the step-in it holds, re-picks included) and its retry.
    void TickShowSearchClockV2(float dt)
    {
        if (!showSearchingV2) return;
        showSearchClockV2 += dt;
        showRetryV2 -= dt;
    }

    // TickArriveV2's re-pick, once placed: while the search holds the step-in, within its ShowSearchSeconds (a held first send's
    // rung lost, or a step-in refused as seen, or under W 39 m for a dispatch), the step-in stays due: no fresh arrive delay stops
    // the search. The new placement is searched from at the search's next ShowRetrySeconds tick (its retry ran on through the
    // re-pick), the clock running on; StepInClearV2 is still read every frame before it, so the step-in (a pick, or the time up)
    // comes only on a frame it passed, and a refusal then takes the same re-pick. False outside a hold, and once the hold's time
    // is up (a re-pick that ends after it has no search left to keep; a relaxed one, after RepickTimeoutSeconds of trying, always
    // does): the re-placement's own arrive delay, as ever.
    bool ShowHoldKeepsDueV2() => showSearchingV2 && showSearchClockV2 + TimeSlack < ShowSearchSeconds;

    // The step-in came due and clear: true holds it, backstage, while the search runs (or while a held first send is placed again);
    // false lets it come (a pick, or none; or skipped: no show could be reached from here, no try spent).
    bool ShowHoldsStepInV2(Vector3 playerFeet, Vector3 playerEye)
    {
        if (!showWantedV2) return false;
        if (TerritoryV2 == null)
        {
            // Off before the try's first search: nothing spent, nothing to say; off during the try: its none.
            var tried = showSearchingV2 && !showTryPendingV2;
            showWantedV2 = false;
            if (tried) LogShowNoneV2("the wall traces went off");
            showSearchingV2 = showTryPendingV2 = false;
            return false;
        }
        if (!showSearchingV2)
        {
            // The hold begins: its clock runs from this step-in that came due; its try waits for its first search.
            showSearchingV2 = showTryPendingV2 = true;
            showSearchClockV2 = showRetryV2 = 0f;
            showRepicksV2 = 0;
            showTryRejectV2 = default;
            heldReadyV2 = false;
        }
        // A first send held here keeps its ladder's rules for the player where they stand now (the hold may last 10 s where its
        // arrive delay lasted 2-3): else it is placed again through the step-in's re-pick, the search's clock running on and its
        // step-in kept due (ShowHoldKeepsDueV2), so the search goes on from the new placement at its next tick. Before the try
        // too, so the try and its reach are read where it keeps its rung. Once the search's time is up it steps in as today, at a
        // placement this checked a frame ago, or one the re-pick made: a frame ago within the 10 s, an arrive delay ago after them.
        if (firstSendArriveV2 && showSearchClockV2 + TimeSlack < ShowSearchSeconds && !FirstSendHeldKeepsV2(playerFeet))
        {
            showRepicksV2++;
            repickingV2 = true;
            repickClockV2 = repickRetryV2 = 0f;
            LastArriveReport += " - held for the show stop: placed again (rung " + LastFirstSend.rung + " no longer holds where the player stands)";
            return true;
        }
        if (showTryPendingV2)
        {
            // The show's reach, once, just before the try's first search: with no cell a search could pick from where the Relay
            // stands now, the step-in comes at once and no try is spent; the window opens all the same (this encounter is one of
            // the ShowTries, as a sweep's is).
            showTryPendingV2 = false;
            if (!ShowReachV2(playerFeet, out showReachV2))
            {
                showWantedV2 = showSearchingV2 = false;
                OpenShowWindowV2();
                LogShowSkippedV2(playerFeet);
                return false;
            }
            SpendShowTryV2();
            // The try's searches count from its first, run just below (its retry is due from the hold's start): until then
            // ShowStopSearches keeps the last try's (a skipped hold spends no try and changes nothing).
            showSearchesV2 = 0;
        }
        if (showRetryV2 <= 0f)
        {
            showRetryV2 = ShowRetrySeconds;
            showSearchesV2++;
            var found = FindShowV2(playerFeet, playerEye, sightForward, out var pick);
            showTryRejectV2 = showRejectV2;
            showTryRejectV2.searches = showSearchesV2;
            if (found)
            {
                showPickV2 = pick;
                showWantedV2 = showSearchingV2 = false;
                showPickedV2 = true;
                showLastRejectV2 = showTryRejectV2;
                LogShowV2(ShowPickLineV2());
                return false;
            }
        }
        if (showSearchClockV2 + TimeSlack < ShowSearchSeconds) return true;
        showWantedV2 = false;
        LogShowNoneV2("no show circuit in " + showSearchClockV2.ToString("0.0", CultureInfo.InvariantCulture) + " s");
        return false;
    }

    string ShowPickLineV2()
    {
        var inv = CultureInfo.InvariantCulture;
        var p = showPickV2;
        return "show: " + p.circuit + " at " + p.metres.ToString("0.0", inv) + " m from " + p.playerCell + " (stands at " + p.cell + ", " + p.walk + " walking cells from the Relay at "
            + world.CellOf(position) + ", W " + p.w.ToString("0.0", inv) + " m, seen from " + (p.view == 0 ? "the player's cell" : "route cell " + p.view + " " + p.viewCell) + " at "
            + p.viewMetres.ToString("0.0", inv) + " m, " + p.lit + " lit cells between; try " + showTriesV2 + " of " + ShowTries + ", encounter " + showEncountersV2 + " of " + ShowTries + ", "
            + showSearchClockV2.ToString("0.0", inv) + " s after its step-in came due, " + showSearchesV2 + (showSearchesV2 == 1 ? " search" : " searches") + RepicksTextV2() + ")";
    }

    void LogShowNoneV2(string why)
    {
        showSearchingV2 = false;
        showLastRejectV2 = showTryRejectV2;
        showLastRejectV2.searches = showSearchesV2;
        LogShowV2("show: none (" + why + "; try " + showTriesV2 + " of " + ShowTries + ", encounter " + showEncountersV2 + " of " + ShowTries + ", " + showSearchesV2
            + (showSearchesV2 == 1 ? " search" : " searches") + " over " + showSearchClockV2.ToString("0.0", CultureInfo.InvariantCulture) + " s" + RepicksTextV2()
            + (showSearchesV2 > 0 ? "; the last search: " + RejectionsTextV2(showLastRejectV2, false) : "") + ")");
    }

    // A step-in no show could be reached from: not held further, no try spent, one line (the show's reach in the same short words;
    // W where it steps in, as the step-in's re-check reads it; a first send placed again during the hold, said so).
    void LogShowSkippedV2(Vector3 playerFeet)
    {
        var inv = CultureInfo.InvariantCulture;
        var cell = world.CellOf(position);
        var w = "-";
        if (world.Cache != null)
        {
            EnsurePlayerField(world.CellOf(playerFeet));
            w = WAtV2(cell, position, playerFeet).ToString("0.0", inv);
        }
        showLastRejectV2 = showReachV2;
        showLastRejectV2.searches = 0;
        LogShowV2("show: skipped (no cell " + ShowMinMetres.ToString("0", inv) + "-" + ShowMaxMetres.ToString("0", inv) + " m and W " + FirstSendMaxW.ToString("0", inv)
            + " m or less within " + ShowWalkCells + " walking cells of the Relay at " + cell + (showReachV2.wayNear > 0 ? " whose way keeps off the player" : "") + ", W " + w
            + " m; tries left " + ShowTriesLeftV2() + (showEncountersV2 > 0 ? ", encounter " + showEncountersV2 + " of " + ShowTries : "")
            + (showRepicksV2 > 0 ? ", held " + showSearchClockV2.ToString("0.0", inv) + " s" + RepicksTextV2() : "") + "; " + RejectionsTextV2(showReachV2, true) + ")");
    }

    // The tries the show stop may still make this run: ShowTries less those spent and, once the window is open, no more than the
    // encounters it has left after this one.
    int ShowTriesLeftV2() =>
        showDoneV2 ? 0 : showEncountersV2 == 0 ? ShowTries - showTriesV2 : Mathf.Max(0, Mathf.Min(ShowTries - showTriesV2, ShowTries - showEncountersV2));

    // A search's rejections in short words, in the rules' order, the rules that left nothing out not named; the show's reach names
    // only its own rules. The cell rules add up to the cells walked less the candidates, the candidate rules to the candidates; the
    // route views out of 15-30 m are (candidate, viewpoint) pairs, named apart in times.
    static string RejectionsTextV2(ShowRejections r, bool reach)
    {
        var inv = CultureInfo.InvariantCulture;
        var band = "out of " + ShowMinMetres.ToString("0", inv) + "-" + ShowMaxMetres.ToString("0", inv) + " m";
        var overW = "W over " + FirstSendMaxW.ToString("0", inv);
        var s = r.walked + (r.walked == 1 ? " cell" : " cells") + " walked" + RejectionV2("excluded", r.excluded) + RejectionV2(band, r.distance) + RejectionV2(overW, r.w)
            + RejectionV2("near side", r.nearSide) + RejectionV2("way too near", r.wayNear) + RejectionV2("cannot take a trace", r.cannotShed)
            + RejectionV2("circuit near the way", r.circuitNear);
        if (reach) return s;
        if (r.candidates == 0) return s + ", no candidate";
        return s + "; " + r.candidates + (r.candidates == 1 ? " candidate" : " candidates") + RejectionV2("body does not fit", r.bodyMisfit) + RejectionV2("not seen", r.notSeen)
            + RejectionV2("too few lit", r.fewLit) + RejectionV2("untested", r.untested)
            + (r.viewOut > 0 ? "; route views " + band + " " + r.viewOut + (r.viewOut == 1 ? " time" : " times") : "");
    }

    static string RejectionV2(string what, int n) => n > 0 ? ", " + what + " " + n : "";

    // A held first send placed again during this try's search, for its line.
    string RepicksTextV2() =>
        showRepicksV2 == 0 ? "" : ", the first send placed again " + showRepicksV2 + (showRepicksV2 == 1 ? " time" : " times") + " to keep its rules";

    void LogShowV2(string line)
    {
        LastShowReport = line;
        ShowStopLogged?.Invoke(line);
    }

    /// <summary>
    /// Tools and tests: the show stop's search now (every rule the step-in's search keeps), for a player at
    /// <paramref name="playerFeet"/> with that eye and look and the Relay where it stands. Changes nothing but the search's scratch.
    /// False with the wall traces off for this map (or an S3 gallery on the run), or with no show area.
    /// </summary>
    public bool FindShowForTools(Vector3 playerFeet, Vector3 playerEye, Vector3 playerForward, out ShowStopPick pick) =>
        FindShowV2(playerFeet, playerEye, playerForward, out pick);

    /// <summary>
    /// Tools and tests: FindShowForTools, with that search's rejections rule by rule (<paramref name="rejections"/>, searches 1; a
    /// pick's search stops at its pick). LastShowRejections is left as it is.
    /// </summary>
    public bool FindShowForTools(Vector3 playerFeet, Vector3 playerEye, Vector3 playerForward, out ShowStopPick pick, out ShowRejections rejections)
    {
        var found = FindShowV2(playerFeet, playerEye, playerForward, out pick);
        rejections = showRejectV2;
        rejections.searches = 1;
        return found;
    }

    /// <summary>
    /// Tools and tests: the show's reach from where the Relay stands now for a player at <paramref name="playerFeet"/>, the check a
    /// step-in makes before a try is spent: the Relay's own walk (ShowWalkCells, no shut door, Ajar ones pushed), then 15-30 m
    /// straight from the feet, W at most FirstSendMaxW and the way never nearer the player than where it stands or its calm sight,
    /// whichever is less. True: at least one cell passes (<paramref name="reach"/>.reachable). Neither the player's view nor the
    /// wall traces are read; nothing changes but the search's scratch.
    /// </summary>
    public bool ShowReachableForTools(Vector3 playerFeet, out ShowRejections reach) => ShowReachV2(playerFeet, out reach);

    /// <summary>
    /// Tools and tests: on the map in the step-in's listen (PlaceOnMapForTools), a show circuit found now becomes this encounter's,
    /// as the step-in's search would take it: a try spent, its line logged, the walk at the listen's end. False, nothing changed,
    /// off the step-in's listen, with the wall traces off (or an S3 gallery on the run), no try left, or none found.
    /// </summary>
    public bool TryShowForTools(Vector3 playerFeet, Vector3 playerEye, Vector3 playerForward)
    {
        if (State != HunterState.Listen || listenKindV2 != ListenKindV2.StepIn || !ShowWantedV2()) return false;
        if (!FindShowV2(playerFeet, playerEye, playerForward, out var pick)) return false;
        SpendShowTryV2();
        showSearchesV2 = 1;
        showRepicksV2 = 0;
        showSearchClockV2 = 0f;
        showPickV2 = pick;
        showPickedV2 = true;
        showLastRejectV2 = showRejectV2;
        showLastRejectV2.searches = 1;
        LogShowV2(ShowPickLineV2());
        return true;
    }

    // ---------- The walk, the stand, the real call ----------

    // TickListenV2's step-in end: with a pick, the walk to the show cell (true); else today's step-in hunt follows (false).
    bool BeginShowWalkV2(GridCoord myCell)
    {
        if (!showPickedV2) return false;
        showPickedV2 = false;
        var t = TerritoryV2;
        var p = showPickV2;
        if (t == null || !t.CanTrace(p.circuit, p.cell))
        {
            LastShowReport += " - not walked (its area can no longer take a trace)";
            return false;
        }
        // No shut door on the way (as the pick's way), at hunt pace: travel paints nothing.
        if (!Plan(RouteCell(myCell), p.cell, p.point, false))
        {
            LastShowReport += " - not walked (no way there without a shut door)";
            return false;
        }
        t.MarkShow(p.circuit);
        showLampsV2 = t;
        showMarkV2 = t.ShowTraces;
        showShedV2 = false;
        showWalkV2 = true;
        ListenPoint = null;
        SetState(HunterState.Hunt);
        return true;
    }

    // BeginSearch's first step: the walk is over (arrived, or held short): it stands in the show circuit (true); short of it the
    // show is over and the real call starts (true). False with no walk under way.
    bool ShowWalkEndsV2()
    {
        if (!showWalkV2) return false;
        showWalkV2 = false;
        var here = world.CellOf(position);
        if (showLampsV2 != null && showLampsV2.Areas.CircuitOf(here) == showPickV2.circuit)
        {
            ResetSteering();
            path.Clear();
            pathIndex = 0;
            SetState(HunterState.Listen);
            listenKindV2 = ListenKindV2.Show;
            showStandV2 = true;
            return true;
        }
        EndShowV2("held short of it at " + here);
        GoAboutCallV2();
        return true;
    }

    // The stand (Listen, kind Show): ShowStandSeconds, then LeaveTraceAt if the area has not taken its trace by presence, then the real call.
    void TickShowStandV2()
    {
        if (StateTime + TimeSlack < ShowStandSeconds) return;
        var refused = showLampsV2 != null && !ShowShedSeenV2() && !showLampsV2.LeaveTraceAt(showPickV2.cell);
        EndShowV2(refused ? "LeaveTraceAt refused at the end of its stand" : null);
        GoAboutCallV2();
    }

    // The show's trace seen: the wall traces' show count past the one at the mark.
    bool ShowShedSeenV2()
    {
        if (!showShedV2 && showLampsV2 != null && showLampsV2.ShowTraces > showMarkV2) showShedV2 = true;
        return showShedV2;
    }

    // The show is over: shed (ShowStopDone, no more tries) or not (the mark goes; the next encounter tries again).
    void EndShowV2(string why)
    {
        if (ShowShedSeenV2())
        {
            showDoneV2 = true;
            LastShowReport += " - traced (the show stop)";
        }
        else
        {
            if (showLampsV2 != null) showLampsV2.ClearShow(showPickV2.circuit);
            LastShowReport += " - no trace" + (why != null ? " (" + why + ")" : "");
        }
        showWalkV2 = showStandV2 = showShedV2 = false;
        showLampsV2 = null;
    }

    // After the show: its real call from where it stands: the dispatch's OPEN licences for this way, added to those it holds, then
    // today's step-in hunt (a cautious look at the estimate), or the give-up beat with no estimate.
    void GoAboutCallV2()
    {
        LicenseToEstimateV2();
        if (hasEstimateV2)
        {
            ListenPoint = estimateV2;
            cautiousLookV2 = true;
            HuntToward(estimateCellV2, estimateV2);
        }
        else BeginGiveUpV2(true);
    }

    // Anything else takes over (HuntToward's first step, TickShowV2): a pick not yet walked is dropped, a show under way ends.
    void ShowCutShortV2(string why)
    {
        if (showPickedV2)
        {
            showPickedV2 = false;
            LastShowReport += " - not walked (" + why + ")";
        }
        if (showWalkV2 || showStandV2) EndShowV2(why);
    }

    // A new Arrive (Dispatch, a handoff, a sweep, tools) or the encounter's end: a search holding the step-in logs its none (a hold
    // whose try still waited for its first search spent none and logs nothing), a pick or a show under way is cut short, and
    // nothing of the dispatch's show is left.
    void EndShowEncounterV2(string why)
    {
        ShowCutShortV2(why);
        if (showSearchingV2 && !showTryPendingV2) LogShowNoneV2(why);
        showWantedV2 = showSearchingV2 = showTryPendingV2 = false;
    }

    // Each on-map tick, after the state's own: a pick whose step-in listen was cut short goes; the walk ends unless it is still
    // this hunt (a WALL across it: the real call from here), the stand unless it is still this Listen. The shed is watched for.
    void TickShowV2()
    {
        if (showPickedV2 && (State != HunterState.Listen || listenKindV2 != ListenKindV2.StepIn)) ShowCutShortV2("its step-in's listen ended as " + State);
        if (!showWalkV2 && !showStandV2) return;
        ShowShedSeenV2();
        if (showWalkV2)
        {
            if (State != HunterState.Hunt) ShowCutShortV2("its walk ended as " + State);
            else if (AtWall)
            {
                // A shut door across the walk (none was on it when picked): the show is over, the real call goes on from here.
                EndShowV2("a shut door on its way");
                EndDoorActV2();
                GoAboutCallV2();
            }
            return;
        }
        if (State != HunterState.Listen || listenKindV2 != ListenKindV2.Show) ShowCutShortV2("its stand ended as " + State);
    }

    // ---------- The show circuit ----------

    // The search: rules 1-5 (the class summary) for the player at playerFeet now and the Relay where it stands; its rejections in
    // showRejectV2.
    bool FindShowV2(Vector3 playerFeet, Vector3 playerEye, Vector3 playerForward, out ShowStopPick pick)
    {
        pick = default;
        showRejectV2 = default;
        var t = TerritoryV2;
        if (t == null || world.Cache == null) return false;
        var from = world.CellOf(position);
        if (!world.IsBuilt(from)) return false;
        var playerCell = world.CellOf(playerFeet);
        // (3) as FirstSend reads it now: the station's layout and the exit field from N, else the FLOW target's field and the
        // way the ladder keeps clear toward it (FlowRoute, FirstSend's scratch; the first send's own, LastFlowRoute, is kept round
        // the search).
        flowKeepV2.Clear();
        flowKeepV2.AddRange(flowRoute);
        flowRoute.Clear();
        var hasLayout = world.HasStation && !world.StationLayout.floorStation;
        var layout = world.StationLayout;
        var playerField = float.PositiveInfinity;
        // Whether the FLOW field reaches the player, for rule 1's walking route (KeepWayV2): known off the layout (the field just
        // built from the FLOW target), not known on it (that field is the exit field from N).
        var flowReach = FlowReachUnknown;
        if (hasLayout)
        {
            sourceField.Build(world, layout.front);
            playerField = sourceField.DistanceTo(playerCell);
        }
        else if (FlowTarget(out var flow))
        {
            sourceField.Build(world, flow);
            playerField = sourceField.DistanceTo(playerCell);
            flowReach = float.IsPositiveInfinity(playerField) ? FlowReachNo : FlowReachYes;
            if (flowReach == FlowReachYes) FlowRoute(playerCell, flow);
        }
        var byField = !float.IsPositiveInfinity(playerField);
        EnsurePlayerField(playerCell);
        ShowViewsV2(playerCell, playerFeet, playerEye, flowReach);
        var found = SearchShowV2(t, hasLayout, layout, playerField, byField, playerFeet, playerForward, playerCell, from, out pick);
        flowRoute.Clear();
        flowRoute.AddRange(flowKeepV2);
        return found;
    }

    // Rule 1's viewpoints: the player's own eye, then the next ShowRouteCells cells of their route (ShowRouteV2) at their eye height.
    void ShowViewsV2(GridCoord playerCell, Vector3 playerFeet, Vector3 playerEye, int flowReach)
    {
        showViewCellsV2.Clear();
        showViewEyesV2.Clear();
        showViewCellsV2.Add(playerCell);
        showViewEyesV2.Add(playerEye);
        ShowRouteV2(playerCell, showRouteV2, flowReach);
        var lift = Mathf.Max(.5f, playerEye.y - playerFeet.y);
        for (var i = 0; i < showRouteV2.Count; i++)
        {
            showViewCellsV2.Add(showRouteV2[i]);
            showViewEyesV2.Add(world.CellCenter(showRouteV2[i]) + Vector3.up * lift);
        }
    }

    // Rule 1's route: the next ShowRouteCells cells after the player's own of their way toward the FLOW target (KeepWayV2, the
    // sources and the test of the arrows' way the first send's keep-clear way reads, FlowRoute), built ones up to the first that
    // is not; none with no FLOW target or neither way. So for a player the FLOW field reaches, these are the first cells of the way
    // rule 3 and the ladder keep clear, unless that way is FlowRoute's last resort, the FLOW field's steepest descent (which asks no
    // edge whether it can be walked through): that is never read here. Past that field's reach (no way kept clear there) the
    // arrows' way is still read, as before (the frontier rule's too, to its seed at the edge of the built map); the walking route is
    // not (its own gate). flowReach: whether the FLOW field reaches the player, as the caller knows it (KeepWayV2).
    void ShowRouteV2(GridCoord playerCell, List<GridCoord> into, int flowReach)
    {
        into.Clear();
        if (!FlowTarget(out var target) || KeepWayV2(playerCell, target, showWayReadV2, flowReach) == 0) return;
        for (var i = 1; i < showWayReadV2.Count && into.Count < ShowRouteCells; i++)
        {
            if (!world.IsBuilt(showWayReadV2[i])) break;
            into.Add(showWayReadV2[i]);
        }
    }

    // KeepWayV2's flowReach: the caller's FLOW field (sourceField, built from this target now) reaches the player, or it does not
    // (no walking route then: nothing is made or built), or the caller does not know (WalkWayV2 builds a path field from the target
    // to see: tools, and the show search on floor 1's station layout, whose field is the exit field from N).
    const int FlowReachYes = 1, FlowReachNo = 0, FlowReachUnknown = -1;

    // A40: the player's way toward the FLOW target, one source order for the way the generic first send keeps clear (FlowRoute,
    // under its gate: the FLOW field reaches the player) and rule 1's route (ShowRouteV2): into, cleared first, the player's cell
    // first, then each next cell toward the target, KeepWayCells at most. (1) The way the wall arrows point (ArrowsWayV2), when it
    // is theirs to this target now; else (2) the walking route (WalkWayV2), for a player the FLOW field reaches (flowReach, as
    // the caller knows it). Returns the source (1 or 2; keepWaySourceV2 too), or 0 with neither, into empty. Draws nothing;
    // allocates nothing once the walking fields exist.
    int KeepWayV2(GridCoord playerCell, GridCoord target, List<GridCoord> into, int flowReach)
    {
        keepWaySourceV2 = ArrowsWayV2(playerCell, target, into) ? 1 : WalkWayV2(playerCell, target, into, flowReach) ? 2 : 0;
        return keepWaySourceV2;
    }

    // (1) The arrows' way: the run's cue driver reads this map (FrontRoomsWayCueDriver.Current, its World this map) and its calm
    // field was last built for this target (FrontRoomsWayfinding.HasTarget and Target: the last Rebuild's; the driver refreshes it
    // in its LateUpdate, after the map and the Relay have ticked, on a trigger only: the map's revision, its window, a target
    // switch, the target's chunk built; so on the frame the station's key is taken it still leads to the TV). Its route from the
    // player's cell (FrontRoomsWayfinding.Route: one side step a cell, never through a wall, glass or a door locked against the
    // player), the player's cell first, every cell built, KeepWayCells cells at most: on to the target (never past it, into the TV's
    // wall or X), or to the frontier seed where it steps out of the built map its build held (the frontier rule's own way on, spec
    // 3: every cell while the target's chunk is not built, and a part of the map joined to the target only through unbuilt chunks,
    // glass or a locked door; the step a seed takes to a cell of no region, RegionAt 0, as FrontRoomsWayfindingTests' walks end),
    // the arrows' way as far as the built map holds it. No route from the player's cell, a dead end, or a step onto a cell the build
    // held that is no longer built (a chunk dropped before the driver's rebuild) is not the arrows' way to this target now: false,
    // into empty.
    bool ArrowsWayV2(GridCoord playerCell, GridCoord target, List<GridCoord> into)
    {
        into.Clear();
        var driver = FrontRoomsWayCueDriver.Current;
        var way = driver != null && ReferenceEquals(driver.World, world) ? driver.Way : null;
        if (way == null || !way.HasTarget || way.Target != target || !world.IsBuilt(playerCell)) return false;
        var cell = playerCell;
        into.Add(cell);
        while (cell != target && into.Count < KeepWayCells)
        {
            if (!way.Route(cell, out var dir))
            {
                into.Clear();
                return false;
            }
            var next = new GridCoord(cell.x + FrontRoomsWayfinding.DirX[dir], cell.y + FrontRoomsWayfinding.DirY[dir]);
            // The frontier rule's step out of the built map: the way ends at its seed.
            if (way.RegionAt(next) == 0 && way.IsFrontierSeed(cell)) return true;
            if (!world.IsBuilt(next))
            {
                into.Clear();
                return false;
            }
            cell = next;
            into.Add(cell);
        }
        return true;
    }

    // (2) The walking route toward the target: the least metres a player walks from their cell to it (ShowWalkFieldV2: no wall, no
    // intact pane, doors at OpeningCostBetween's cost, a diagonal only round a corner of four plain open edges with no column; out to
    // ShowWayReachMetres), for a player the FLOW field reaches (a path field from the same target, out to SourceFieldCap: the
    // caller's own when it knows, flowReach, else one built here), none past that reach: the player's cell, then each next cell on
    // to the target, KeepWayCells at most. Worked out again only when the player's cell, the target or the passage revision (a
    // chunk built or dropped, a door past passable, a pane broken) changed: a hold's searches and frames read it again for nothing.
    // Nothing is made or built where there can be no walking route (the player past the FLOW field's reach as the caller knows it,
    // the target or the player's cell not built); else each field is made on first use, the walk's only for a player within that
    // reach, so nothing is allocated after that. It runs with no cue driver on this map (tools, tests, the show stop survey) and,
    // in play, only while the arrows' way is not this target's (ArrowsWayV2: the frame the station's key is taken or a floor begins,
    // before the driver's rebuild; a chunk dropped under the way; a player's cell the field has no route from). False, into empty,
    // with no walking route.
    bool WalkWayV2(GridCoord playerCell, GridCoord target, List<GridCoord> into, int flowReach)
    {
        into.Clear();
        if (flowReach == FlowReachNo) return false;
        var revision = world.PassageRevision;
        if (!showWayReadyV2 || showWayPlayerV2 != playerCell || showWayTargetV2 != target || showWayRevisionV2 != revision)
        {
            showWayReadyV2 = true;
            showWayPlayerV2 = playerCell;
            showWayTargetV2 = target;
            showWayRevisionV2 = revision;
            showWayV2.Clear();
            var built = world.IsBuilt(target) && world.IsBuilt(playerCell);
            var reached = built && flowReach == FlowReachYes;
            if (built && !reached)
            {
                if (showWayFlowV2 == null) showWayFlowV2 = new FrontRoomsMapPathField(SourceFieldCap);
                showWayFlowV2.Build(world, target);
                reached = !float.IsPositiveInfinity(showWayFlowV2.DistanceTo(playerCell));
            }
            if (reached)
            {
                if (showWayFieldV2 == null) showWayFieldV2 = new ShowWalkFieldV2(ShowWayReachMetres);
                if (showWayFieldV2.Build(world, target, playerCell)) showWayFieldV2.Route(playerCell, showWayV2, KeepWayCells);
            }
        }
        for (var i = 0; i < showWayV2.Count; i++) into.Add(showWayV2[i]);
        return into.Count > 0;
    }

    /// <summary>
    /// Tools and tests (A40): the way the generic first send would keep clear for a player at <paramref name="playerFeet"/> now
    /// (FlowRoute, as FirstSend reads it with no station's layout): the player's cell first, then each next cell toward the FLOW
    /// target, KeepWayCells at most, into <paramref name="into"/> (cleared first); its count. <paramref name="source"/>: 1 the way
    /// the wall arrows point (the run's cue driver reads this map and leads to this target now: on to it, KeepWayCells cells, or to
    /// the frontier seed where the arrows step out of the built map), 2 the walking route, 3 the FLOW field's steepest descent (no
    /// walking route), 0 none (no FLOW target, or the player past its field's reach). LastFlowRoute is left as it is; nothing
    /// changes but scratch fields and the walking route's cache.
    /// </summary>
    public int KeepWayForTools(Vector3 playerFeet, List<GridCoord> into, out int source)
    {
        source = 0;
        if (into == null) return 0;
        into.Clear();
        if (world == null || world.Cache == null || !FlowTarget(out var target)) return 0;
        var playerCell = world.CellOf(playerFeet);
        sourceField.Build(world, target);
        if (float.IsPositiveInfinity(sourceField.DistanceTo(playerCell))) return 0;
        flowKeepV2.Clear();
        flowKeepV2.AddRange(flowRoute);
        FlowRoute(playerCell, target);
        source = keepWaySourceV2 > 0 ? keepWaySourceV2 : flowRoute.Count > 0 ? 3 : 0;
        into.AddRange(flowRoute);
        flowRoute.Clear();
        flowRoute.AddRange(flowKeepV2);
        return into.Count;
    }

    /// <summary>
    /// Tools and tests: rule 1's route for a player at <paramref name="playerFeet"/> now, the cells a show search reads after the
    /// player's own (ShowRouteCells at most, built ones; the player's cell left out) of their way toward the FLOW target, as the
    /// first send's keep-clear way reads it (KeepWayForTools' sources 1 and 2): the way the wall arrows point when the run's cue
    /// driver reads this map and its route from the player's cell leads to that target now (ending there, running KeepWayCells
    /// cells, or ending at the frontier seed where it steps out of the built map), else the walking route toward it (no wall, no
    /// intact pane, doors at the path field's opening cost, a diagonal only round a corner of four plain open edges with no column;
    /// for a player the FLOW field reaches, a walk of 180 m at most; none past that field's reach), else none; never past the
    /// target. Into <paramref name="into"/>, cleared first; its count. Neither the wall traces nor the Relay are read, and
    /// nothing changes but the route's cache.
    /// </summary>
    public int ShowRouteForTools(Vector3 playerFeet, List<GridCoord> into)
    {
        if (into == null) return 0;
        into.Clear();
        if (world == null || world.Cache == null) return 0;
        ShowRouteV2(world.CellOf(playerFeet), into, FlowReachUnknown);
        return into.Count;
    }

    // The walking route (WalkWayV2): the least metres from the FLOW target over the edges a player walks through, out to
    // a cap: an orthogonal step through no wall and no intact pane (PassageBetween: an open pane, broken or pried, passes; the
    // start area, X and the pool are walls to it), a door at OpeningCostBetween's cost as FrontRoomsMapPathField takes it; a
    // diagonal only round a corner whose four edges are plain room edges (Open on the map and open now) with no column standing
    // on it, so it never cuts a wall's corner, a door's or a window's frame, or a column. Rooted at the target, each cell keeps
    // its next step toward it; the build stops once the goal (the player's cell) is settled, its whole way being settled by then.
    // Its arrays are made once (a stamp a build, as the path field's), so a build allocates nothing; an edge is read only
    // between two built cells (nothing is generated).
    sealed class ShowWalkFieldV2
    {
        static readonly int[] SideX = { 1, -1, 0, 0 }, SideY = { 0, 0, 1, -1 };
        readonly float cap;
        readonly int radius, side;
        readonly float[] metres, heapKey;
        readonly int[] reached, settled, toward, heapNode;
        int heapCount, stamp;
        GridCoord root;

        public ShowWalkFieldV2(float capMetres)
        {
            cap = Mathf.Max(0f, capMetres);
            radius = Mathf.CeilToInt(cap / FrontRoomsMapPathField.Orthogonal) + 1;
            side = radius * 2 + 1;
            var cells = side * side;
            metres = new float[cells];
            reached = new int[cells];
            settled = new int[cells];
            toward = new int[cells];
            // A cell is reached at most once from each of its 8 neighbours.
            heapNode = new int[cells * 8 + 1];
            heapKey = new float[heapNode.Length];
        }

        // The walking way from target out to goal; true when goal was reached within the cap (Route then reads its way).
        public bool Build(FrontRoomsMapWorld world, GridCoord target, GridCoord goal)
        {
            stamp++;
            if (stamp == int.MaxValue)
            {
                Array.Clear(reached, 0, reached.Length);
                Array.Clear(settled, 0, settled.Length);
                stamp = 1;
            }
            root = target;
            heapCount = 0;
            if (world == null || world.Cache == null || !world.IsBuilt(target) || !world.IsBuilt(goal) || Index(goal) < 0) return false;
            Reach(Index(target), 0f, -1);
            var cache = world.Cache;
            while (heapCount > 0)
            {
                var node = Pop(out var d);
                if (settled[node] == stamp || d > metres[node]) continue;
                settled[node] = stamp;
                var cell = CellAt(node);
                if (cell == goal) return true;
                // Orthogonal steps (sides 0 +x, 1 -x, 2 +y, 3 -y); plain: the sides that are plain room edges, open now.
                var plain = 0;
                for (var k = 0; k < 4; k++)
                {
                    var next = new GridCoord(cell.x + SideX[k], cell.y + SideY[k]);
                    var i = Index(next);
                    if (i < 0 || !world.IsBuilt(next)) continue;
                    var passage = world.PassageBetween(cell, next);
                    if (passage == FrontRoomsMapWorld.Passage.Wall || passage == FrontRoomsMapWorld.Passage.Glass) continue;
                    var cost = world.OpeningCostBetween(cell, next);
                    if (float.IsPositiveInfinity(cost)) continue;
                    if (passage == FrontRoomsMapWorld.Passage.Open && cache.Edge(cell, next) == EdgeKind.Open) plain |= 1 << k;
                    if (settled[i] != stamp) Reach(i, d + FrontRoomsMapPathField.Orthogonal + cost, node);
                }
                // Diagonal steps: round a corner whose four edges are plain and open, with no column on the corner they share.
                for (var k = 0; k < 4; k++)
                {
                    var dx = k < 2 ? 1 : -1;
                    var dy = (k & 1) == 0 ? 1 : -1;
                    if ((plain & (1 << (dx > 0 ? 0 : 1))) == 0 || (plain & (1 << (dy > 0 ? 2 : 3))) == 0) continue;
                    var corner = new GridCoord(cell.x + dx, cell.y + dy);
                    var i = Index(corner);
                    if (i < 0 || settled[i] == stamp || !world.IsBuilt(corner)) continue;
                    if (!Plain(world, new GridCoord(cell.x + dx, cell.y), corner) || !Plain(world, new GridCoord(cell.x, cell.y + dy), corner)) continue;
                    if (ColumnAt(world, cell.x + (dx > 0 ? 1 : 0), cell.y + (dy > 0 ? 1 : 0))) continue;
                    Reach(i, d + FrontRoomsMapPathField.Diagonal, node);
                }
            }
            return false;
        }

        // The goal's way to the target: the goal first, then each next cell on toward the target (the target last, when it fits),
        // at most max cells in all, into a list cleared first. Every step lowers the walking metres (each cell keeps the step it was
        // last reached by, from a settled cell). Read after a Build that reached the goal; empty otherwise.
        public void Route(GridCoord goal, List<GridCoord> into, int max)
        {
            into.Clear();
            var i = Index(goal);
            if (i < 0 || settled[i] != stamp || max <= 0) return;
            into.Add(goal);
            for (var n = toward[i]; n >= 0 && into.Count < max; n = toward[n]) into.Add(CellAt(n));
        }

        // A plain room edge between two built side-by-side cells: Open on the map (no arch, door or window) and open now (not the
        // start area, X, the pool or a receding room's held edge).
        static bool Plain(FrontRoomsMapWorld world, GridCoord a, GridCoord b) =>
            world.Cache.Edge(a, b) == EdgeKind.Open && world.PassageBetween(a, b) == FrontRoomsMapWorld.Passage.Open;

        // A column on the corner (cx, cy), the south-west corner of that cell, read from its chunk's data as FrontRoomsShedPlacement
        // reads it (nothing generated).
        static bool ColumnAt(FrontRoomsMapWorld world, int cx, int cy)
        {
            var chunk = MapGrid.ChunkOf(new GridCoord(cx, cy));
            if (!world.Cache.TryGetGenerated(chunk, out var data) || data == null || data.pillar == null) return false;
            var o = MapGrid.ChunkOrigin(chunk);
            var i = (cx - o.x) + (cy - o.y) * (MapGrid.ChunkCells + 1);
            return i >= 0 && i < data.pillar.Length && data.pillar[i];
        }

        int Index(GridCoord cell)
        {
            var x = cell.x - root.x + radius;
            var y = cell.y - root.y + radius;
            return x < 0 || y < 0 || x >= side || y >= side ? -1 : x + y * side;
        }

        GridCoord CellAt(int node) => new GridCoord(node % side - radius + root.x, node / side - radius + root.y);

        // A cell reached at fewer metres than before (within the cap) steps on toward the target through "from" (-1: the target).
        void Reach(int i, float d, int from)
        {
            if (i < 0 || d > cap || (reached[i] == stamp && d >= metres[i] - 1e-4f)) return;
            reached[i] = stamp;
            metres[i] = d;
            toward[i] = from;
            var at = heapCount++;
            while (at > 0)
            {
                var parent = (at - 1) / 2;
                if (heapKey[parent] <= d) break;
                heapNode[at] = heapNode[parent];
                heapKey[at] = heapKey[parent];
                at = parent;
            }
            heapNode[at] = i;
            heapKey[at] = d;
        }

        int Pop(out float d)
        {
            var top = heapNode[0];
            d = heapKey[0];
            var lastNode = heapNode[--heapCount];
            var lastKey = heapKey[heapCount];
            var at = 0;
            while (true)
            {
                var child = at * 2 + 1;
                if (child >= heapCount) break;
                if (child + 1 < heapCount && heapKey[child + 1] < heapKey[child]) child++;
                if (heapKey[child] >= lastKey) break;
                heapNode[at] = heapNode[child];
                heapKey[at] = heapKey[child];
                at = child;
            }
            heapNode[at] = lastNode;
            heapKey[at] = lastKey;
            return top;
        }
    }

    bool SearchShowV2(FrontRoomsRelayTraces t, bool hasLayout, StartGroupLayout layout, float playerField, bool byField, Vector3 playerFeet,
        Vector3 playerForward, GridCoord playerCell, GridCoord from, out ShowStopPick pick)
    {
        pick = default;
        // (5) the Relay's own search from where it stands, no shut door (Ajar ones pass: it pushes them), ShowWalkCells at most;
        // the way there never nearer the player than where it stands or its calm sight, whichever is less.
        SearchV2(from, ShowWalkCells, 0);
        var near = ShowNearV2(from, playerFeet);
        showCandV2.Clear();
        showDepthV2.Clear();
        showCircuitOkV2.Clear();
        // Each cell is counted once in showRejectV2, for the first rule that leaves it out (the rules' order as ever).
        foreach (var pair in depth)
        {
            var cell = pair.Key;
            if (pair.Value < 1) continue;
            showRejectV2.walked++;
            if (!world.IsBuilt(cell) || FirstSendExcluded(hasLayout, layout, cell))
            {
                showRejectV2.excluded++;
                continue;
            }
            var centre = world.CellCenter(cell);
            var metres = Flat(centre - playerFeet).magnitude;
            // (2) 15-30 m straight, W at most 30 m; (3) the far side; (5) the way, the shed; (3) for every cell the circuit would shed.
            if (metres < ShowMinMetres || metres > ShowMaxMetres)
            {
                showRejectV2.distance++;
                continue;
            }
            if (WAtV2(cell, centre, playerFeet) > FirstSendMaxW)
            {
                showRejectV2.w++;
                continue;
            }
            if (!FarSide(cell, playerField, byField, playerFeet, playerForward))
            {
                showRejectV2.nearSide++;
                continue;
            }
            if (!ShowWayKeepsOffV2(cell, from, playerFeet, near))
            {
                showRejectV2.wayNear++;
                continue;
            }
            var key = t.Areas.CircuitOf(cell);
            if (!t.CanTrace(key, cell))
            {
                showRejectV2.cannotShed++;
                continue;
            }
            if (!ShowCircuitKeepsOffV2(t, key, hasLayout, layout, playerField, byField, playerFeet, playerForward))
            {
                showRejectV2.circuitNear++;
                continue;
            }
            showCandV2.Add(cell);
            showDepthV2.Add(pair.Value);
        }
        showRejectV2.candidates = showCandV2.Count;
        showOrderV2.Clear();
        for (var i = 0; i < showCandV2.Count; i++) showOrderV2.Add(i);
        showOrderV2.Sort((a, b) =>
        {
            var byDepth = showDepthV2[a].CompareTo(showDepthV2[b]);
            return byDepth != 0 ? byDepth : a.CompareTo(b);
        });
        var tests = 0;
        for (var i = 0; i < showOrderV2.Count; i++)
        {
            if (tests >= ShowSightTests)
            {
                showRejectV2.untested += showOrderV2.Count - i;
                break;
            }
            var k = showOrderV2[i];
            var cell = showCandV2[k];
            var centre = world.CellCenter(cell);
            if (!BodyFits(centre))
            {
                showRejectV2.bodyMisfit++;
                continue;
            }
            tests++;
            var key = t.Areas.CircuitOf(cell);
            var low = centre + Vector3.up * RelayLowPoint;
            var high = centre + Vector3.up * RelayHighPoint;
            var seen = false;
            for (var v = 0; v < showViewCellsV2.Count; v++)
            {
                // (2) from a route cell too: 15-30 m (flat), beyond the calm sight wherever the player sees it from; (1) both points
                // seen from this viewpoint; (4) lit cells on that line, none shed.
                var eye = showViewEyesV2[v];
                var viewMetres = Flat(centre - eye).magnitude;
                if (v > 0 && (viewMetres < ShowMinMetres || viewMetres > ShowMaxMetres))
                {
                    showRejectV2.viewOut++;
                    continue;
                }
                if (!ShowSightV2(eye, low) || !ShowSightV2(eye, high)) continue;
                seen = true;
                var lit = ShowLitBetweenV2(t, showViewCellsV2[v], eye, cell, key);
                if (lit < ShowLitCells) continue;
                pick = new ShowStopPick
                {
                    circuit = key,
                    cell = cell,
                    point = centre,
                    metres = Flat(centre - playerFeet).magnitude,
                    w = WAtV2(cell, centre, playerFeet),
                    walk = showDepthV2[k],
                    playerCell = playerCell,
                    viewCell = showViewCellsV2[v],
                    view = v,
                    lit = lit,
                    viewMetres = viewMetres,
                };
                return true;
            }
            if (seen) showRejectV2.fewLit++;
            else showRejectV2.notSeen++;
        }
        return false;
    }

    // Rule 5's "near": the way never comes nearer the player than where the Relay stands or its calm sight, whichever is less
    // (half a metre of slack).
    float ShowNearV2(GridCoord from, Vector3 playerFeet) => Mathf.Min(Flat(world.CellCenter(from) - playerFeet).magnitude, tuning.sightRange) - .5f;

    // The show's reach (a try is spent only when a show can be reached from where the Relay steps in): the search's structural part
    // alone, rule by rule as the search counts them: its walk from where the Relay stands (ShowWalkCells, no shut door), then rule
    // 2's 15-30 m straight and W at most FirstSendMaxW, and rule 5's way never nearer than near. Neither the player's view nor the
    // lamps are read, so every cell a search made at the same moment could pick passes it. False with none (or no world, or an
    // unbuilt cell under it).
    bool ShowReachV2(Vector3 playerFeet, out ShowRejections reach)
    {
        reach = default;
        if (world == null || world.Cache == null) return false;
        var from = world.CellOf(position);
        if (!world.IsBuilt(from)) return false;
        EnsurePlayerField(world.CellOf(playerFeet));
        SearchV2(from, ShowWalkCells, 0);
        var near = ShowNearV2(from, playerFeet);
        foreach (var pair in depth)
        {
            if (pair.Value < 1) continue;
            reach.walked++;
            var cell = pair.Key;
            var centre = world.CellCenter(cell);
            var metres = Flat(centre - playerFeet).magnitude;
            if (metres < ShowMinMetres || metres > ShowMaxMetres) reach.distance++;
            else if (WAtV2(cell, centre, playerFeet) > FirstSendMaxW) reach.w++;
            else if (!ShowWayKeepsOffV2(cell, from, playerFeet, near)) reach.wayNear++;
            else reach.reachable++;
        }
        return reach.reachable > 0;
    }

    // Rule 5's way: every cell from the show cell back to where the Relay stands (its own excepted), by the last search, at least
    // near flat metres from the player.
    bool ShowWayKeepsOffV2(GridCoord cell, GridCoord from, Vector3 playerFeet, float near)
    {
        for (var c = cell; c != from; )
        {
            if (Flat(world.CellCenter(c) - playerFeet).magnitude < near) return false;
            if (!cameFrom.TryGetValue(c, out var back)) return false;
            c = back;
        }
        return true;
    }

    // Rule 3 for the circuit (C32: never block the way the arrows point): every cell its trace would take now (LeaveTraceAt's own) lies on the
    // far side (FarSide, as the show cell), more than 2 cells (Chebyshev) off the way FirstSendExcluded keeps clear
    // (OnFirstSendWayV2) and off the viewpoints rule 1 reads (the player's cell, the next cells of their way: the first cells of
    // that same way whenever the ladder keeps one that is not the FLOW field's descent). Once per circuit a search (many
    // candidates share one).
    bool ShowCircuitKeepsOffV2(FrontRoomsRelayTraces t, FrontRoomsLampCircuits.Key key, bool hasLayout, StartGroupLayout layout, float playerField, bool byField,
        Vector3 playerFeet, Vector3 playerForward)
    {
        if (showCircuitOkV2.TryGetValue(key, out var ok)) return ok;
        ok = t.TraceableCellsOf(key, showShedCellsV2) > 0;
        for (var i = 0; ok && i < showShedCellsV2.Count; i++)
        {
            var c = showShedCellsV2[i];
            if (!FarSide(c, playerField, byField, playerFeet, playerForward) || OnFirstSendWayV2(hasLayout, layout, c)) ok = false;
            for (var v = 0; ok && v < showViewCellsV2.Count; v++)
                if (Mathf.Abs(c.x - showViewCellsV2[v].x) <= 2 && Mathf.Abs(c.y - showViewCellsV2[v].y) <= 2) ok = false;
        }
        showCircuitOkV2[key] = ok;
        return ok;
    }

    // The part of FirstSendExcluded that keeps the player's way clear, 2 cells (Chebyshev) round it: off the station's layout the way
    // toward the FLOW target (A40, FlowRoute, as FirstSend or the search built it last) and a floor station's walk (BS3); with it the
    // walk D..N, the strip, X and its band, the station and its ring.
    bool OnFirstSendWayV2(bool hasLayout, StartGroupLayout l, GridCoord cell)
    {
        if (!hasLayout)
        {
            for (var i = 0; i < flowRoute.Count; i++)
                if (Mathf.Abs(cell.x - flowRoute[i].x) <= 2 && Mathf.Abs(cell.y - flowRoute[i].y) <= 2) return true;
            return StationWalkGap(cell) <= FirstSendWalkGap;
        }
        if (FrontRoomsExitPlanner.InAreaOrRing(l.station, cell) || l.InStrip(cell)) return true;
        if (Mathf.Abs(cell.x - l.exit.x) <= 2 && Mathf.Abs(cell.y - l.exit.y) <= 2) return true;
        var walk = world.StationExitWalk;
        for (var i = 0; i < walk.Count; i++)
            if (Mathf.Abs(cell.x - walk[i].x) <= 2 && Mathf.Abs(cell.y - walk[i].y) <= 2) return true;
        return false;
    }

    // ---------- A first send the search holds ----------

    // A first send the search holds keeps its ladder's rules for the player where they stand now (C32's W fix, A40's way, rung 1's
    // side, the rungs' walking cells; FirstSend's own reading): the Relay's cell passes the rung it was placed from or a better one
    // (rung 4: Arrive's 9-15 walking cells and its keep-outs). Its walking cells from the player, the keep-outs and the field's side
    // are worked out again when the player's cell, the Relay's cell, the passages, the station's layout, the FLOW target or the cue
    // driver's field (a rebuild: the arrows' way the keep-clear way follows, caught up the frame after a target switch) change; W
    // and the behind test every frame. Unseen is StepInClearV2's; the body fits where the ladder placed it. Draws nothing.
    bool FirstSendHeldKeepsV2(Vector3 playerFeet)
    {
        var start = world.CellOf(playerFeet);
        var cell = world.CellOf(position);
        var revision = world.PassageRevision;
        var hasLayout = world.HasStation && !world.StationLayout.floorStation;
        var target = default(GridCoord);
        var hasTarget = !hasLayout && FlowTarget(out target);
        var driver = FrontRoomsWayCueDriver.Current;
        var way = driver != null && ReferenceEquals(driver.World, world) ? driver.Way : null;
        var wayRevision = way != null ? way.Revision : -1;
        if (!heldReadyV2 || heldPlayerV2 != start || heldRelayV2 != cell || heldRevisionV2 != revision || heldLayoutV2 != hasLayout || heldTargetV2 != hasTarget
            || (hasTarget && heldFlowV2 != target) || !ReferenceEquals(heldWayV2, way) || heldWayRevisionV2 != wayRevision)
        {
            heldReadyV2 = true;
            heldPlayerV2 = start;
            heldRelayV2 = cell;
            heldRevisionV2 = revision;
            heldLayoutV2 = hasLayout;
            heldTargetV2 = hasTarget;
            heldFlowV2 = target;
            heldWayV2 = way;
            heldWayRevisionV2 = wayRevision;
            // FirstSend's reading now; the way its placement kept clear (LastFlowRoute) is kept round it.
            flowKeepV2.Clear();
            flowKeepV2.AddRange(flowRoute);
            flowRoute.Clear();
            var fieldAtPlayer = float.PositiveInfinity;
            if (hasLayout || hasTarget)
            {
                sourceField.Build(world, hasLayout ? world.StationLayout.front : target);
                fieldAtPlayer = sourceField.DistanceTo(start);
                if (!hasLayout && !float.IsPositiveInfinity(fieldAtPlayer)) FlowRoute(start, target);
            }
            heldByFieldV2 = !float.IsPositiveInfinity(fieldAtPlayer);
            heldFarV2 = heldByFieldV2 && sourceField.DistanceTo(cell) >= fieldAtPlayer + FrontRoomsStartGroup.FarSideMetres;
            heldExcludedV2 = !world.IsBuilt(cell) || FirstSendExcluded(hasLayout, world.StationLayout, cell);
            flowRoute.Clear();
            flowRoute.AddRange(flowKeepV2);
            firstSendArrive = !hasLayout;
            heldArriveV2 = world.IsBuilt(cell) && !IsArriveExcluded(cell);
            firstSendArrive = false;
            Search(start, FrontRoomsStartGroup.Rung3Max, true);
            heldDepthV2 = depth.TryGetValue(cell, out var d) ? d : -1;
        }
        var near = !heldExcludedV2 && heldDepthV2 >= FrontRoomsStartGroup.Rung2Min && heldDepthV2 <= FrontRoomsStartGroup.Rung2Max;
        if (near && !FirstSendNoWForTools)
        {
            EnsurePlayerField(start);
            near = WAtV2(cell, position, playerFeet) <= FirstSendMaxW;
        }
        var side = heldByFieldV2 ? heldFarV2 : Vector3.Dot(Flat(world.CellCenter(cell) - playerFeet), Flat(sightForward)) < 0f;
        var rung = near && heldDepthV2 >= FrontRoomsStartGroup.Rung1Min && heldDepthV2 <= FrontRoomsStartGroup.Rung1Max && side ? 1
            : near ? 2
            : !heldExcludedV2 && heldDepthV2 >= FrontRoomsStartGroup.Rung3Min && heldDepthV2 <= FrontRoomsStartGroup.Rung3Max ? 3
            : heldArriveV2 && heldDepthV2 >= SpawnMinCells && heldDepthV2 <= SpawnMaxCells ? 4 : 0;
        return rung > 0 && rung <= Mathf.Max(1, LastFirstSend.rung);
    }

    // Rule 1's line: a physics line from a viewpoint's eye that passes a door's vision panel inside its glass
    // (FrontRoomsDoorLite.PassesPlayerSight) and an intact window pane (the map's glass), ShowSightHops of them at most; the
    // player's own body and the Relay's rig are never in the way. Anything else stops it.
    bool ShowSightV2(Vector3 from, Vector3 to)
    {
        var origin = from;
        for (var hop = 0; hop <= ShowSightHops; hop++)
        {
            var dir = to - origin;
            var distance = dir.magnitude;
            if (distance < .01f) return true;
            dir /= distance;
            var count = Physics.RaycastNonAlloc(origin, dir, hits, distance, ~0, QueryTriggerInteraction.Ignore);
            var nearest = float.MaxValue;
            Collider blocker = null;
            var point = Vector3.zero;
            for (var i = 0; i < count; i++)
            {
                var c = hits[i].collider;
                if (c == null || c == playerCollider || (rig != null && c.transform.IsChildOf(rig))) continue;
                if (hits[i].distance < nearest)
                {
                    nearest = hits[i].distance;
                    blocker = c;
                    point = hits[i].point;
                }
            }
            if (blocker == null) return true;
            if (hop == ShowSightHops || !(FrontRoomsDoorLite.PassesPlayerSight(blocker, point) || WindowPaneV2(blocker, point))) return false;
            origin = point + dir * .06f;
        }
        return false;
    }

    // An intact window's pane (the map's glass collider: E aims at it to break it).
    bool WindowPaneV2(Collider c, Vector3 at)
    {
        var kind = world.Kind(c, at, out _, out _);
        return kind == FrontRoomsMapWorld.AimKind.Glass || kind == FrontRoomsMapWorld.AimKind.GlassTap;
    }

    // Rule 4: the lit cells (a lamp Steady, Stutter, Failing or Dim, not shed) on the flat line from a viewpoint's eye to the show
    // cell, between the viewpoint's cell and the show circuit; -1 when a cell on it is shed (the hole would not read).
    int ShowLitBetweenV2(FrontRoomsRelayTraces t, GridCoord viewCell, Vector3 eye, GridCoord cell, FrontRoomsLampCircuits.Key key)
    {
        var to = world.CellCenter(cell);
        var samples = Mathf.Max(1, Mathf.CeilToInt(Flat(to - eye).magnitude / (MapGrid.CellSize * .25f)));
        var last = viewCell;
        var lit = 0;
        for (var i = 1; i <= samples; i++)
        {
            var c = world.CellOf(Vector3.Lerp(eye, to, i / (float)samples));
            if (c == last) continue;
            last = c;
            if (c == viewCell || t.Areas.CircuitOf(c) == key) continue;
            if (world.IsShed(c)) return -1;
            var mode = world.LampModeOf(c);
            if (mode == ModuleLamp.Steady || mode == ModuleLamp.Stutter || mode == ModuleLamp.Failing || mode == ModuleLamp.Dim) lit++;
        }
        return lit;
    }
}
#endif
