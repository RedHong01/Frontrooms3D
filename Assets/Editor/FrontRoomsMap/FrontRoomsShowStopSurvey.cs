using System;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.Linq;
using System.Text;
using FrontRooms.Map;
using UnityEditor;
using UnityEngine;

/// <summary>
/// A97 item 8, the show stop on real maps (research/relay_pursuit/50_lamp_territory.md 4.1; FrontRoomsMapHunter.FirstLesson.cs):
/// how often the run's first send stages a show, and which rule stops it most.
/// HOW TO RUN. Menu FrontRooms/Map/Survey show stop (A97 item 8) (the defaults), or headless: Unity -batchmode -nographics -quit
/// -projectPath (project) -executeMethod FrontRoomsShowStopSurvey.RunBatch, with any of -surveySeeds N (12), -surveyFloor F (2;
/// 2-5), -surveyStride K (2), -surveyMode hold|single (hold), -surveySpeed v[,v...] (3.2,1.6: walking speeds in m/s, 0-8, at most
/// 4, a pass of the hold each) and -surveyOut path. The report goes to the log ("[ShowStopSurvey]" lines) and to path when given;
/// RunBatch throws when a seed threw or no point could be surveyed. Run time: the default about 3-6 minutes (every first send's
/// hold walked at both speeds, the map streamed round the walk); -surveyMode single under a minute (12 seeds took 43 s on 12-11).
/// Needs FRONTROOMS_RELAY_V2; refuses Play mode. Editor script: ASCII only, no tuples.
/// THE MAPS. The first send most often comes on a floor below the first (the 2026-12-11 11:15 run: floor 2, its station's key not
/// yet taken), so each of N run seeds (the level profile's own seed first, then fixed ones) gives floor F built as the game's
/// ChangeFloor builds it, on a map made as the map interaction tests make one (their SurveyWorld, BuildForCapture), with the BS
/// rows' steps (BsWorld, FloorBandsWorld): the floor's seed, start area and door from the validator's chain (SurveyFloorBelow:
/// SeedFor from each X, tier = floor), NextFloor, ZoneKeysOff (a station run), the EXIT in the floor's band (ChooseExit,
/// SetExitArea), the floor's station as HoldFloorStation holds it (FrontRoomsFloorStation.Plan with the profile's own floor station
/// modules and its floorBands and floorBandStation switches, SetStation, SetFloorBands at the profile's strength), the EXIT locked
/// by the floor key, then Begin; a floor whose station does not fit plays with none (A35), as in the game. The territory lamps are
/// on.
/// THE POINTS. The player walks the floor as the FLOW target leads (the hunter's own FlowTarget): from the arrival door to the
/// station's TV while its key is not taken, then, the key taken (TakeStationKey), on to the EXIT's N (with no station, from the door
/// to N); each leg the steepest descent of a path field from its target (the hunter's FlowRoute before 2026-12-11, now its last
/// resort; its reach RouteFieldMetres), worked out over the chunks round the door and both targets. That descent never asks whether
/// the edge to the neighbour it steps to can be walked through, so by the station (the TV and its inner cells hold the least metres)
/// it can step through the station's wall: the points keep it, so the one search's numbers stay those from before the hold, but the
/// hold's walk does not
/// (THE HOLD). The player stands at every K-th cell of it, looking along it, with the map streamed round them as the game streams it
/// (StreamForTools); there a hunter of its own (seeded from the seed's and the point's index) places a first send with its own
/// ladder (Dispatch, FirstSend: on a floor station the generic ladder, FLOW on the TV or N, the walk to the station kept clear).
/// ONE SEARCH (both modes; the numbers the survey gave before the hold). From where the player stands, the show's reach
/// (ShowReachableForTools: the check made before a try is spent) and one search (FindShowForTools) run. Per seed and in total: the
/// share of points with a first send placed (by its ladder's rung), of those the share a show can be reached from and the share
/// that found one, the same by leg, the rejections summed rule by rule (the reach's over the first sends no show can be reached
/// from, the search's over the reachable ones that found none), "emptied by" (each first send with no show: the rule that left out
/// its last cells), and one example pick a seed (else its nearest miss).
/// THE HOLD (the default mode; -surveyMode single leaves it out). Play does not search once: it holds a first send's step-in up to
/// ShowSearchSeconds (10 s) and searches every ShowRetrySeconds (0.5 s) while the player walks on. So each first send placed is then
/// held as the game holds it, once a speed, by the hunter's own Tick at a fixed frame of 1/32 s (0.5 s is 16 frames exactly), so
/// every rule of the hold is the game's own code (TickArriveV2, ShowHoldsStepInV2). The player stands at the point, looking along
/// the FLOW route (the one search's eye and look), until the step-in comes due (the arrive delay, tier 1's 3 s): the hold begins
/// where the send was placed, its first search at once. Then the player walks on toward the same leg's target (the TV, or N) at the
/// pass's speed along a walking way (WalkWay: the least metres from the point to the target over the cells built for the legs,
/// crossing only what a player walks through: an Open or Arch edge, a door at the path field's opening cost (no inner door is locked
/// on these floors: ZoneKeysOff), a diagonal only round a corner whose four edges are Open and that carries no column; never a wall,
/// a window or a reserved cell), through its cells' centres in turn, looking along each step (the eye at ModuleUnits.PlayerEye, the
/// capsule with them), and at the target stands for what is left; where no walking way leads on from the point (counted), they stand
/// there through the hold. The map is streamed round them at each chunk they cross. Meanwhile the hunter keeps the game's rules: the
/// step-in's re-check (unseen) every frame; the first send's rung re-checked every frame for the player where they stand now
/// (FirstSendHeldKeepsV2) and, when it no longer holds, the send placed again by its ladder with a fresh arrive delay, the hold's
/// clock running on; the show's reach once, just before the try's first search (none reachable: the try is skipped, the step-in
/// comes at once, no search); then a search at once and every 0.5 s while the hold's clock is under 10 s, and one more on the frame
/// it runs out (21 in a full hold), until a pick or none. The walk lasts as long as the hold: 10 s, more only when a re-placement's
/// arrive delay or re-pick runs past them (HoldCapSeconds at most). A later speed's pass streams the map round the point again and
/// places the first send afresh (the same hunter seed, so the same cell; "placed elsewhere" counts any that is not).
/// THE HOLD'S NUMBERS. First, per seed, the walk's line: the walking way's cells from the door to the TV and on to N (beside the
/// FLOW route's above), and the first sends held where no walking way leads on; in total that count. Then, per seed and in total, a
/// block a speed. "A show found for X of Y": Y the first sends held, X those whose hold ended in a pick (the hunter's "show:
/// (circuit) ..." line), beside the one search's share at the point (a floor for it). "The first pick": seconds from the step-in
/// coming due (the hold's start) to the search that picked it: how many at once (0 s), the median, the 90th percentile and the
/// latest (nearest rank), and how many came past 10 s (a search after a re-placement's arrive delay ran past the hold; the game
/// stages those too). "Skipped by the reach": tries the reach check skipped. "Found none": tries whose every search found nothing,
/// and the searches each ran on average (21 for a full 10 s; tries cut short by Away apart). "Placed again": first sends the hold
/// placed again as their rung no longer held where the player had walked (the times, those that then found a show, the median metres
/// walked at the first), and those whose step-in was refused as seen. "Gone Away" (no cell to place it again within the re-pick's
/// 10 s), "still held" (at HoldCapSeconds), "never due" (no step-in within StandCapSeconds). Found by leg. "The rule that emptied
/// the last search" of each first send that never found one: its last search's rule as "emptied by" reads it; "skipped (the reach:
/// rule)" for a skipped try; how it ended where no search ran. In total: on how many maps a hold found at least one. Per seed one
/// example: its first pick on the route in the hunter's own line, else its nearest miss (the none line whose last search had the
/// most candidates).
/// THE KEEP-CLEAR WAY (A40, 2026-12-11; both modes, two lines at the end of each seed's block and of the total). The generic first
/// send keeps its rungs 1-3 more than 2 cells (Chebyshev) off the player's way toward the FLOW target (FlowRoute: here, with no cue
/// driver, the hunter's walking route, else the FLOW field's descent), and the show's rule 3 keeps the dark off the same way. Against
/// the survey's own walking way from the point to the leg's target (WalkWay, the hold's own rule, its first KeepWayCells cells): (i)
/// of the rung 1-3 first sends anchored on the FLOW target (the report's flow: its field reaches the player) at a point that walking
/// way leads on from, how many stand within 2 cells of it (0 or near it expected: the hunter's walking route and the survey's may
/// break a tie of equal metres apart, as in an open room), each listed (the first few, with the way the hunter kept and their
/// distance from it), and which way the hunter itself kept for them (KeepWayForTools: the walking route, or the FLOW field's
/// descent where it has none); (ii) of the points the FLOW field reaches
/// (built at the point as the hunter builds it, SourceFieldCap from the leg's target) with that walking way leading on, at how many
/// the field's steepest descent from the point (the way the ladder kept clear before) leaves cells of the walking way more than 2
/// cells off its route, and how many such cells.
/// It touches nothing outside its own temporary objects, as the interaction tests: the maps, bodies and profile copies it makes are
/// released and destroyed and the render settings put back; each hunter is sent Away after its hold;
/// FrontRoomsRelayTraces.Current is let go (CS5: the show stop reads the wall traces; GalleryForTools back to null), as those tests do. No prefs. Nothing is drawn
/// but by each point's own hunter, so the numbers repeat run to run. Not modelled: floor 1's start group (the ForStation ladder);
/// the wall arrows (no cue driver is bound: rule 1 and the first send's keep-clear way read the walking route toward the leg's
/// target); the player's walk during the arrive delay before the hold
/// (they stand where the send was placed); the doors on the route (they stay as built: the player opens none); the take at the TV (a
/// walk toward it ends there); props on a room's floor (the walk runs straight from cell centre to cell centre); the lamps' own
/// clock (nothing sheds during a hold).
/// </summary>
public static class FrontRoomsShowStopSurvey
{
    /// <summary>The seeds surveyed, the floor below the first built for each, and the route's stride in cells, unless -surveySeeds / -surveyFloor / -surveyStride say otherwise.</summary>
    public const int DefaultSeeds = 12, DefaultFloor = 2, DefaultStride = 2;
    /// <summary>The hold's walking speeds (m/s), a pass each, unless -surveySpeed says otherwise: the tests' walk, then a cautious one.</summary>
    public const float WalkSpeed = 3.2f, CautiousSpeed = 1.6f;

    [MenuItem("FrontRooms/Map/Survey show stop (A97 item 8)")]
    public static void Run() => Execute(false);

    public static void RunBatch() => Execute(true);

    static void Execute(bool batch)
    {
#if FRONTROOMS_RELAY_V2
        if (EditorApplication.isPlayingOrWillChangePlaymode)
        {
            Debug.LogWarning(Tag + "not in Play mode: the survey builds its own maps in edit mode.");
            return;
        }
        var seeds = Mathf.Clamp(ArgInt("-surveySeeds", DefaultSeeds), 1, 200);
        var floor = Mathf.Clamp(ArgInt("-surveyFloor", DefaultFloor), 2, MaxFloor);
        var stride = Mathf.Clamp(ArgInt("-surveyStride", DefaultStride), 1, 16);
        var speeds = SingleMode() ? new float[0] : ArgSpeeds();
        var outPath = ArgString("-surveyOut");
        var watch = System.Diagnostics.Stopwatch.StartNew();
        var report = new StringBuilder();
        var total = new Tally(speeds.Length);
        var profiles = new List<FrontRoomsLevelProfile>();
        var errors = 0;
        // BuildForCapture applies the game's ambient: put the editor's back afterwards (as the interaction tests do).
        var ambientMode = RenderSettings.ambientMode;
        var sky = RenderSettings.ambientSkyColor;
        var equator = RenderSettings.ambientEquatorColor;
        var ground = RenderSettings.ambientGroundColor;
        var reflection = RenderSettings.reflectionIntensity;
        var fog = RenderSettings.fog;
        var fogMode = RenderSettings.fogMode;
        var fogColor = RenderSettings.fogColor;
        var fogDensity = RenderSettings.fogDensity;
        var skybox = RenderSettings.skybox;
        try
        {
            var head = new StringBuilder();
            Say(head, "the show stop on floor " + floor + " of " + seeds + " Level 0 runs (the profile's own seed, then fixed ones), each built as ChangeFloor builds it (the profile's floor"
                + " station and bands); the player at every " + Nth(stride) + " cell of the FLOW route from the arrival door to the station's TV, then, the key taken, to the EXIT's N; a first"
                + " send placed there by the hunter's own ladder, then the show's reach and one search");
            Say(head, speeds.Length == 0 ? "-surveyMode single: one search a point, no hold"
                : "then each first send held as the game holds it (the hunter's own Tick, a frame of 1/32 s): the player stands at the point until its step-in comes due (the arrive"
                  + " delay), then walks on to the leg's target along a walking way (no wall, no glass) at " + SpeedsText(speeds) + " (a pass each), looking along it, while"
                  + " the Relay waits backstage up to "
                  + Seconds(FrontRoomsMapHunter.ShowSearchSeconds) + " s, searching at once and every " + Seconds(FrontRoomsMapHunter.ShowRetrySeconds) + " s; a first send whose rung no"
                  + " longer holds where the player walked is placed again, as in the game");
            report.Append(head);
            Debug.Log(head.ToString().TrimEnd('\n'));
            for (var k = 0; k < seeds; k++)
            {
                var shipped = k == 0;
                var seed = shipped ? FrontRoomsLevelProfiles.Resolve().generation.seed : SeedAt(k);
                var block = new StringBuilder();
                try
                {
                    total.Add(SurveySeed(k, seed, shipped, floor, stride, speeds, block, profiles));
                }
                catch (Exception e)
                {
                    errors++;
                    Say(block, "seed " + seed + ": " + e.GetType().Name + " " + e.Message);
                    Debug.LogException(e);
                }
                report.Append(block);
                Debug.Log(block.ToString().TrimEnd('\n'));
            }
            var totals = new StringBuilder();
            Totals(totals, total, floor, speeds, errors, watch.Elapsed.TotalSeconds);
            report.Append(totals);
            Debug.Log(totals.ToString().TrimEnd('\n'));
        }
        finally
        {
            foreach (var p in profiles)
                if (p != null) UnityEngine.Object.DestroyImmediate(p);
            RenderSettings.ambientMode = ambientMode;
            RenderSettings.ambientSkyColor = sky;
            RenderSettings.ambientEquatorColor = equator;
            RenderSettings.ambientGroundColor = ground;
            RenderSettings.reflectionIntensity = reflection;
            RenderSettings.fog = fog;
            RenderSettings.fogMode = fogMode;
            RenderSettings.fogColor = fogColor;
            RenderSettings.fogDensity = fogDensity;
            RenderSettings.skybox = skybox;
            DynamicGI.UpdateEnvironment();
        }
        if (!string.IsNullOrEmpty(outPath))
        {
            var full = Path.GetFullPath(outPath);
            var dir = Path.GetDirectoryName(full);
            if (!string.IsNullOrEmpty(dir)) Directory.CreateDirectory(dir);
            File.WriteAllText(full, report.ToString());
            Debug.Log(Tag + "written to " + full);
        }
        if (batch && (errors > 0 || total.points == 0))
            throw new Exception(Tag + (errors > 0 ? errors + " seed(s) threw" : "no point surveyed") + " (see the log)");
#else
        const string why = "[ShowStopSurvey] needs FRONTROOMS_RELAY_V2: the show stop is compiled only with it.";
        Debug.LogError(why);
        if (batch) throw new Exception(why);
#endif
    }

#if FRONTROOMS_RELAY_V2
    const string Tag = "[ShowStopSurvey] ";
    // World periods far from the open scene and from the interaction tests' maps, one a seed; the route's field reach (metres) and
    // length (cells, each leg); the hunters' seeds (odd: the hunter's generator takes seed | 1); the deepest floor -surveyFloor takes.
    const float Period = -601f, RouteFieldMetres = 180f;
    const int RouteMaxCells = 96, HunterSeedBase = 900001, MaxFloor = 5;
    // The legs: toward the station's TV (its key not taken), toward N (after the take, or with no station).
    const int LegTv = 0, LegN = 1;
    // WalkWay's sides: 0 +x, 1 +y, 2 -x, 3 -y.
    static readonly int[] SideX = { 1, 0, -1, 0 }, SideY = { 0, 1, 0, -1 };
    // The hold (WalkHold): a fixed frame of 1/32 s (the hunter's 0.5 s retry is 16 frames exactly, and every clock on it is exact);
    // the longest the player stands for the step-in to come due (the arrive delay, 3 s at tier 1, and a refused step-in's re-pick);
    // the longest a hold is walked (its 10 s, then a re-placement's arrive delay and the re-pick's 10 s past them); -surveySpeed's
    // bounds (m/s, speeds).
    const float Dt = 1f / 32f, StandCapSeconds = 20f, HoldCapSeconds = 30f, MaxSpeed = 8f;
    const int StandFrames = (int)(StandCapSeconds / Dt), HoldFrames = (int)(HoldCapSeconds / Dt), MaxSpeeds = 4;
    // The hunter's words the hold reads: a show line's heads (none, skipped; any other line is a pick) and the note a held first
    // send's re-placement leaves on LastArriveReport (FrontRoomsMapHunter.FirstLesson.cs, ShowHoldsStepInV2).
    const string NoneHead = "show: none (", SkippedHead = "show: skipped (", RungAgainNote = "held for the show stop: placed again";
    // THE KEEP-CLEAR WAY: the FLOW field's reach as the hunter builds it at a first send (its SourceFieldCap, metres); the sends
    // within 2 cells of the walking way listed in words, at most, a seed and in the total.
    const float KeepFlowMetres = 90f;
    const int KeepNearListed = 6, KeepNearListedTotal = 12;

    static readonly string Band = "out of " + FrontRoomsMapHunter.ShowMinMetres.ToString("0", CultureInfo.InvariantCulture) + "-"
        + FrontRoomsMapHunter.ShowMaxMetres.ToString("0", CultureInfo.InvariantCulture) + " m";
    static readonly string OverW = "W over " + FrontRoomsMapHunter.FirstSendMaxW.ToString("0", CultureInfo.InvariantCulture);

    // The fixed run seeds after the profile's own.
    static int SeedAt(int k) => 20261211 + 104729 * k;

    static int HunterSeed(int seedIndex, int point) => HunterSeedBase + 2 * (1000 * seedIndex + point);

    // The first send's call: a Summon to the player's feet (the survey's dispatch, as before the hold).
    static FrontRoomsRelayCall SummonAt(Vector3 feet) => new FrontRoomsRelayCall(feet, 0, FrontRoomsRelayCallCause.Summon, false, false, 0f);

    // One seed's counts, or the total's.
    sealed class Tally
    {
        public int maps, noFloor, noExit, noStation, banded, routeCells, points, placed, reachable, found, foundUnreachable, reachSummed, searchSummed;
        // First sends placed and those a show can be reached from, by the ladder's rung (1-4; 0: none).
        public readonly int[] rungs = new int[5], rungsReachable = new int[5];
        // By leg (LegTv, LegN): points, first sends placed, a show reachable, a show found.
        public readonly int[] legPoints = new int[2], legPlaced = new int[2], legReachable = new int[2], legFound = new int[2];
        public FrontRoomsMapHunter.ShowRejections reach, search;
        public readonly Dictionary<string, int> emptied = new Dictionary<string, int>();
        // The holds, one a walking speed (-surveySpeed), each over the same first sends; none with -surveyMode single. noWalk: the
        // first sends placed (and held) at a point no walking way leads on from (WalkWay), where the player stands through the hold.
        public readonly Hold[] holds;
        public int noWalk;
        // THE KEEP-CLEAR WAY. (i) Rung 1-3 first sends anchored on the FLOW target at a point the walking way leads on from; of them,
        // within 2 cells (Chebyshev) of that walking way (the first KeepNearListed in words); the way the hunter kept for them: its
        // walking route, the FLOW field's descent. (ii) Points the FLOW field reaches with the walking way leading on; of them, those
        // whose FLOW descent left cells of the walking way more than 2 cells off its route, and those cells.
        public int keepSends, keepNear, keepByWalk, keepByDescent, flowPoints, flowLeft, flowLeftCells;
        public readonly List<string> keepNearList = new List<string>();

        public Tally(int speeds)
        {
            holds = new Hold[speeds];
            for (var i = 0; i < speeds; i++) holds[i] = new Hold();
        }

        public void Emptied(string rule, int n)
        {
            emptied.TryGetValue(rule, out var had);
            emptied[rule] = had + n;
        }

        public void Add(Tally o)
        {
            maps += o.maps;
            noFloor += o.noFloor;
            noExit += o.noExit;
            noStation += o.noStation;
            banded += o.banded;
            routeCells += o.routeCells;
            points += o.points;
            placed += o.placed;
            reachable += o.reachable;
            found += o.found;
            foundUnreachable += o.foundUnreachable;
            reachSummed += o.reachSummed;
            searchSummed += o.searchSummed;
            for (var i = 0; i < rungs.Length; i++)
            {
                rungs[i] += o.rungs[i];
                rungsReachable[i] += o.rungsReachable[i];
            }
            for (var i = 0; i < legPoints.Length; i++)
            {
                legPoints[i] += o.legPoints[i];
                legPlaced[i] += o.legPlaced[i];
                legReachable[i] += o.legReachable[i];
                legFound[i] += o.legFound[i];
            }
            Sum(ref reach, o.reach);
            Sum(ref search, o.search);
            foreach (var pair in o.emptied) Emptied(pair.Key, pair.Value);
            for (var i = 0; i < holds.Length && i < o.holds.Length; i++) holds[i].Add(o.holds[i]);
            noWalk += o.noWalk;
            keepSends += o.keepSends;
            keepNear += o.keepNear;
            keepByWalk += o.keepByWalk;
            keepByDescent += o.keepByDescent;
            flowPoints += o.flowPoints;
            flowLeft += o.flowLeft;
            flowLeftCells += o.flowLeftCells;
            foreach (var s in o.keepNearList)
                if (keepNearList.Count < KeepNearListedTotal) keepNearList.Add(s);
        }
    }

    // One walking speed's holds, for a seed or the total (the class summary's THE HOLD'S NUMBERS).
    sealed class Hold
    {
        // First sends held; a show found, and found by the hold's first search (at once); the try skipped by the reach; tries that
        // found none, those of them not cut short by Away and the searches those ran; gone Away; still held at HoldCapSeconds; never
        // due within StandCapSeconds; a later pass's first send placed elsewhere than the first pass's, or not at all; the maps with
        // a show (the total's: the seeds added with one).
        public int held, found, atOnce, skipped, none, noneFull, noneFullSearches, away, unfinished, neverDue, elsewhere, maps;
        // Placed again during the hold: as the rung no longer held where the player walked (first sends, times, those that found a
        // show); as the step-in was refused as seen (first sends, times).
        public int rungAgain, rungAgainTimes, rungAgainFound, seenAgain, seenAgainTimes;
        // By leg (LegTv, LegN): first sends held, a show found.
        public readonly int[] legHeld = new int[2], legFound = new int[2];
        // Seconds from the step-in coming due to the pick, each found; metres walked at the first re-placement, each placed again.
        public readonly List<float> pickSeconds = new List<float>(), againMetres = new List<float>();
        public readonly Dictionary<string, int> emptied = new Dictionary<string, int>();
        // A seed's example: its first pick on the route, else its nearest miss (the none line whose last search had most candidates).
        public string example = "", nearMiss = "";
        int nearMissCandidates = -1;

        void Emptied(string rule, int n)
        {
            emptied.TryGetValue(rule, out var had);
            emptied[rule] = had + n;
        }

        // One first send's hold (place: its leg, point and placement, in words).
        public void Note(HoldRun run, int leg, string place)
        {
            held++;
            legHeld[leg]++;
            if (run.rungAgain > 0)
            {
                rungAgain++;
                rungAgainTimes += run.rungAgain;
                againMetres.Add(run.firstAgainMetres);
                if (run.Found) rungAgainFound++;
            }
            if (run.seenAgain > 0)
            {
                seenAgain++;
                seenAgainTimes += run.seenAgain;
            }
            if (run.away) away++;
            if (run.unfinished) unfinished++;
            if (!run.due && !run.away) neverDue++;
            var on = place + ", the player " + run.metres.ToString("0.0", CultureInfo.InvariantCulture) + " m on";
            if (run.Found)
            {
                found++;
                legFound[leg]++;
                pickSeconds.Add(run.lineSeconds);
                if (run.lineSeconds <= 0f) atOnce++;
                if (example.Length == 0) example = on + ": " + run.line;
                return;
            }
            if (run.Skipped)
            {
                skipped++;
                Emptied("skipped (the reach: " + EmptiedBy(run.last, true) + ")", 1);
                return;
            }
            if (run.line != null)
            {
                none++;
                if (!run.away)
                {
                    noneFull++;
                    noneFullSearches += run.last.searches;
                }
                Emptied(EmptiedBy(run.last, false), 1);
                if (run.last.candidates > nearMissCandidates)
                {
                    nearMissCandidates = run.last.candidates;
                    nearMiss = on + ": " + run.line;
                }
                return;
            }
            // No line: gone Away before a search, still held at the cap (its try's counts not yet out), never due, or stepped in unheld.
            Emptied(run.away ? "gone Away before a search" : run.unfinished ? "still held at the cap" : !run.due ? "never due" : "stepped in unheld", 1);
        }

        // A seed's into the total.
        public void Add(Hold o)
        {
            held += o.held;
            found += o.found;
            atOnce += o.atOnce;
            skipped += o.skipped;
            none += o.none;
            noneFull += o.noneFull;
            noneFullSearches += o.noneFullSearches;
            away += o.away;
            unfinished += o.unfinished;
            neverDue += o.neverDue;
            elsewhere += o.elsewhere;
            if (o.found > 0) maps++;
            rungAgain += o.rungAgain;
            rungAgainTimes += o.rungAgainTimes;
            rungAgainFound += o.rungAgainFound;
            seenAgain += o.seenAgain;
            seenAgainTimes += o.seenAgainTimes;
            for (var i = 0; i < legHeld.Length; i++)
            {
                legHeld[i] += o.legHeld[i];
                legFound[i] += o.legFound[i];
            }
            pickSeconds.AddRange(o.pickSeconds);
            againMetres.AddRange(o.againMetres);
            foreach (var pair in o.emptied) Emptied(pair.Key, pair.Value);
        }
    }

    // One first send's hold as it came out (WalkHold).
    sealed class HoldRun
    {
        // The show line the hunter logged (a pick, none or skipped; null with none), the hold's clock then, and the metres walked
        // from the point by then (by the hold's end with no line).
        public string line;
        public float lineSeconds, metres;
        // The step-in came due (the hold began); it went Away; still held at HoldCapSeconds.
        public bool due, away, unfinished;
        // Re-placements: as the rung no longer held where the player stood (FirstSendHeldKeepsV2), as the step-in was refused as seen
        // (StepInClearV2); the metres walked at the first of the former.
        public int rungAgain, seenAgain;
        public float firstAgainMetres;
        // The rejections behind the line (LastShowRejections: the last search's, or for a skipped try the reach's).
        public FrontRoomsMapHunter.ShowRejections last;

        public bool Found => line != null && !line.StartsWith(NoneHead, StringComparison.Ordinal) && !line.StartsWith(SkippedHead, StringComparison.Ordinal);
        public bool Skipped => line != null && line.StartsWith(SkippedHead, StringComparison.Ordinal);
    }

    static Tally SurveySeed(int index, int seed, bool shipped, int floor, int stride, float[] speeds, StringBuilder block, List<FrontRoomsLevelProfile> profiles)
    {
        var inv = CultureInfo.InvariantCulture;
        var watch = System.Diagnostics.Stopwatch.StartNew();
        var tally = new Tally(speeds.Length);
        var roots = new List<GameObject>();
        FrontRoomsRelayTraces t = null;
        var name = "seed " + seed + (shipped ? " (the profile's own)" : "");
        try
        {
            var profile = UnityEngine.Object.Instantiate(FrontRoomsLevelProfiles.Resolve());
            profile.hideFlags = HideFlags.DontSave;
            if (!shipped) profile.generation = profile.Generation(seed);
            profiles.Add(profile);
            // The floor as the run reaches it: its seed, start area and door from the chain down from floor 1.
            if (!FrontRoomsMapInteractionTests.SurveyFloorBelow(profile, seed, floor, out var floorSeed, out var area, out var door))
            {
                tally.noFloor++;
                Say(block, name + ": no floor " + floor + " (no station for floor 1 in the profile, or the chain of EXITs stopped above it), not surveyed");
                return tally;
            }
            var world = FrontRoomsMapInteractionTests.SurveyWorld(roots, profile, Period - 2f * index, "SHOW STOP SURVEY / " + name);
            world.BuildForCapture();
            world.KeyPickupNeedsE = true;
            var eye = world.Player;
            // ChangeFloor: NextFloor at tier = floor (as the BS rows), no zone keys (a station run), then PlanExit.
            world.NextFloor(floorSeed, floor, new RectInt(area.x, area.y, 1, 1), door);
            world.ZoneKeysOff = true;
            FrontRoomsExitPlanner.BandFor(floor, out var bandMin, out var bandMax);
            var exit = FrontRoomsExitPlanner.ChooseExit(world.Cache, area, door, floorSeed, bandMin, bandMax);
            if (!exit.found)
            {
                tally.noExit++;
                Say(block, name + ": floor " + floor + " (seed " + floorSeed + "): no EXIT planned from " + door + ", not surveyed");
                return tally;
            }
            world.SetExitArea(exit.exitCell);
            var stationText = HoldStation(world, profile, area, door, exit, tally);
            if (world.FloorKeyRule) world.SetExitLocked(true);
            eye.position = world.CellCenter(door) + Vector3.up * .05f;
            world.Begin(eye, true);
            Physics.SyncTransforms();
            tally.maps++;
            // CS5: the show stop reads the run's wall traces; the run's gallery stood for as none, so it runs here.
            t = world.gameObject.AddComponent<FrontRoomsRelayTraces>();
            t.BindForTools(world);
            FrontRoomsRelayTraces.GalleryForTools = false;
            var body = FrontRoomsMapInteractionTests.SurveyBody(roots, "SHOW STOP SURVEY / player " + seed);

            // The legs, worked out over the chunks round the door and both targets (a path field reads built cells only); the
            // points then stream the map round the player as the game does.
            var toTv = world.FloorHasStation && world.HasStation && !world.StationKeyIsTaken;
            var n = world.ExitFrontCell;
            var tv = toTv ? world.StationBeaconCell : n;
            world.PrebuildWindow(new[] { MapGrid.ChunkOf(door), MapGrid.ChunkOf(tv), MapGrid.ChunkOf(n) });
            var legTv = toTv ? FlowRouteTo(world, door, tv) : new List<GridCoord>();
            var legN = FlowRouteTo(world, toTv ? legTv[legTv.Count - 1] : door, n);
            // The hold's walk (WalkWay): the walking way to each leg's target over the same chunks, its every step through an edge
            // a player walks through (the FLOW route's steps are not checked: it can cut through the station's wall).
            var wayTv = speeds.Length > 0 && toTv ? WalkWay(world, tv) : null;
            var wayN = speeds.Length > 0 ? WalkWay(world, n) : null;
            // THE KEEP-CLEAR WAY: the same walking ways (worked out here with -surveyMode single), the FLOW field the hunter builds at
            // a first send (from the leg's target, at the point), and scratch.
            var keepTv = toTv ? (wayTv ?? WalkWay(world, tv)) : null;
            var keepN = wayN ?? WalkWay(world, n);
            var keepFlow = new FrontRoomsMapPathField(KeepFlowMetres);
            var keepDescent = new List<GridCoord>();
            var keepScratch = new List<GridCoord>();
            // The TV's cell ends the one leg and starts the other: counted once.
            tally.routeCells = legTv.Count + legN.Count - (toTv ? 1 : 0);
            var example = "";
            var nearMiss = "";
            var nearMissCandidates = -1;
            var point = 0;
            for (var leg = LegTv; leg <= LegN; leg++)
            {
                var route = leg == LegTv ? legTv : legN;
                if (route.Count == 0) continue;
                var way = leg == LegTv ? wayTv : wayN;
                // The key taken at the TV: the FLOW target is N from here on (the hunter's FlowTarget, the walk's keep-out stays).
                if (leg == LegN && toTv && !world.StationKeyIsTaken)
                {
                    var takeAt = world.StationTakeSpot(out var spot) ? spot : world.CellCenter(tv);
                    world.TakeStationKey(takeAt);
                }
                var legName = leg == LegTv ? "toward the TV" : toTv ? "toward N after the take" : "toward N";
                for (var i = 0; i < route.Count; i += stride, point++)
                {
                    tally.points++;
                    tally.legPoints[leg]++;
                    var cell = route[i];
                    var feet = world.CellCenter(cell);
                    var eyeAt = feet + Vector3.up * ModuleUnits.PlayerEye;
                    var forward = Along(world, route, i);
                    world.StreamForTools(feet, 0f);
                    body.transform.position = feet;
                    Physics.SyncTransforms();
                    // THE KEEP-CLEAR WAY (ii): the walking way from the point to the leg's target (its first KeepWayCells cells) where it
                    // leads on; where the FLOW field, built here as the hunter builds it, reaches the point, the cells of that walking way
                    // the field's steepest descent from the point (the ladder's keep-out before 2026-12-11) leaves more than 2 cells off.
                    var keepWay = leg == LegTv ? keepTv : keepN;
                    var keepWalk = keepWay != null && keepWay.ContainsKey(cell) ? WalkPath(keepWay, cell) : null;
                    if (keepWalk != null && keepWalk.Count > FrontRoomsMapHunter.KeepWayCells)
                        keepWalk.RemoveRange(FrontRoomsMapHunter.KeepWayCells, keepWalk.Count - FrontRoomsMapHunter.KeepWayCells);
                    if (keepWalk != null)
                    {
                        keepFlow.Build(world, leg == LegTv ? tv : n);
                        if (!float.IsPositiveInfinity(keepFlow.DistanceTo(cell)))
                        {
                            tally.flowPoints++;
                            var left = CellsOff(keepWalk, Descent(keepFlow, cell, keepDescent));
                            if (left > 0)
                            {
                                tally.flowLeft++;
                                tally.flowLeftCells += left;
                            }
                        }
                    }
                    var hunter = new FrontRoomsMapHunter(world, new FrontRoomsHunterTuning(), body, null, HunterSeed(index, point));
                    hunter.Arm();
                    if (!hunter.Dispatch(SummonAt(feet), FrontRoomsRelayPlacement.FirstSend, feet, eyeAt, forward)) continue;
                    tally.placed++;
                    tally.legPlaced[leg]++;
                    var send = hunter.LastFirstSend;
                    tally.rungs[Mathf.Clamp(send.rung, 0, 4)]++;
                    // THE KEEP-CLEAR WAY (i): a rung 1-3 send anchored on the FLOW target, against the walking way from the point, and the
                    // way the hunter kept for it (KeepWayForTools: nothing changes but its scratch; LastFlowRoute is left as it was).
                    if (keepWalk != null && send.flow && send.rung >= 1 && send.rung <= 3)
                    {
                        tally.keepSends++;
                        hunter.KeepWayForTools(feet, keepScratch, out var keepSource);
                        if (keepSource == 2) tally.keepByWalk++;
                        else if (keepSource == 3) tally.keepByDescent++;
                        var keepGap = Gap(keepWalk, send.cell);
                        if (keepGap <= FrontRoomsMapHunter.FirstSendWalkGap)
                        {
                            tally.keepNear++;
                            if (tally.keepNearList.Count < KeepNearListed)
                                tally.keepNearList.Add(name + ", " + legName + ", route point " + i + " " + cell + ": rung " + send.rung + " at " + send.cell + ", " + keepGap
                                    + " cells off the walking way (the hunter kept " + KeepSourceText(keepSource) + ", " + keepScratch.Count + " cells, " + Gap(keepScratch, send.cell)
                                    + " cells off it)");
                        }
                    }
                    var reachable = hunter.ShowReachableForTools(feet, out var reach);
                    var found = hunter.FindShowForTools(feet, eyeAt, forward, out var pick, out var rejections);
                    // The hold's walk from here: the walking way on to the leg's target, the point alone where none leads on.
                    var walk = way != null ? WalkPath(way, cell) : null;
                    if (way != null && !way.ContainsKey(cell)) tally.noWalk++;
                    // The hold, a pass a speed: the first on this hunter as its ladder placed it (the one search changed nothing but its
                    // scratch), each later one on a hunter placed afresh at the point, the map streamed round it again.
                    for (var p = 0; p < speeds.Length; p++)
                    {
                        var held = hunter;
                        if (p > 0)
                        {
                            world.StreamForTools(feet, 0f);
                            body.transform.position = feet;
                            Physics.SyncTransforms();
                            held = new FrontRoomsMapHunter(world, new FrontRoomsHunterTuning(), body, null, HunterSeed(index, point));
                            held.Arm();
                            if (!held.Dispatch(SummonAt(feet), FrontRoomsRelayPlacement.FirstSend, feet, eyeAt, forward))
                            {
                                tally.holds[p].elsewhere++;
                                continue;
                            }
                            if (held.LastFirstSend.cell != send.cell) tally.holds[p].elsewhere++;
                        }
                        var sent = held.LastFirstSend;
                        var place = legName + ", route point " + i + " " + cell + ", the first send rung " + sent.rung + " at " + sent.cell;
                        tally.holds[p].Note(WalkHold(world, held, body, walk, forward, speeds[p]), leg, place);
                    }
                    if (reachable)
                    {
                        tally.reachable++;
                        tally.legReachable[leg]++;
                        tally.rungsReachable[Mathf.Clamp(send.rung, 0, 4)]++;
                    }
                    if (found)
                    {
                        tally.found++;
                        tally.legFound[leg]++;
                        if (!reachable) tally.foundUnreachable++;
                        if (example.Length == 0)
                            example = legName + ", route point " + i + " " + cell + ", the first send rung " + send.rung + " at " + send.cell + " (" + send.cells + " walking cells, W "
                                + send.w.ToString("0.0", inv) + " m): " + PickText(pick);
                        continue;
                    }
                    if (!reachable)
                    {
                        tally.reachSummed++;
                        Sum(ref tally.reach, reach);
                        tally.Emptied(EmptiedBy(reach, true), 1);
                        continue;
                    }
                    tally.searchSummed++;
                    Sum(ref tally.search, rejections);
                    tally.Emptied(EmptiedBy(rejections, false), 1);
                    if (rejections.candidates > nearMissCandidates)
                    {
                        nearMissCandidates = rejections.candidates;
                        nearMiss = legName + ", route point " + i + " " + cell + ", the first send rung " + send.rung + " at " + send.cell + ": " + Funnel(rejections, false);
                    }
                }
            }
            Say(block, name + ": floor " + floor + " (seed " + floorSeed + ", door " + door + "), EXIT X " + exit.exitCell + " (N " + n + ", " + exit.distance + " steps); " + stationText);
            Say(block, "  the FLOW route " + (toTv ? legTv.Count + " cells from the door to the TV " + tv + ", then " + legN.Count + " cells to N after the take"
                : legN.Count + " cells from the door to N") + ", " + tally.points + " points (every " + Nth(stride) + " cell), " + watch.Elapsed.TotalSeconds.ToString("0.0", inv) + " s");
            Shares(block, tally);
            Say(block, "  example: " + (example.Length > 0 ? example : "no show found" + (nearMiss.Length > 0 ? "; the nearest miss, " + nearMiss : "")));
            if (speeds.Length > 0)
                Say(block, "  the hold's walk, a walking way to the leg's target (no wall, no glass; the FLOW route's cells above): " + (toTv ? WayText(wayTv, legTv[0])
                    + " from the door to the TV, then " + WayText(wayN, legN[0]) + " to N" : WayText(wayN, legN[0]) + " from the door to N") + "; first sends held where no walking"
                    + " way leads on (the player stood) " + tally.noWalk);
            HoldLines(block, tally, speeds, true);
            KeepLines(block, tally);
            return tally;
        }
        finally
        {
            if (t != null)
            {
                t.Reset();
                t.Unbind();
                FrontRoomsRelayTraces.GalleryForTools = null;
            }
            foreach (var r in roots)
            {
                if (r == null) continue;
                // The chunk meshes and the map's own materials (OnDestroy does not run for it in edit mode).
                var w = r.GetComponent<FrontRoomsMapWorld>();
                if (w != null) w.Release();
                UnityEngine.Object.DestroyImmediate(r);
            }
        }
    }

    // The game's hold for the first send this hunter has just placed (in Arrive) for a player at walk[0], the hunter's own Tick at a
    // frame of Dt (the class summary's THE HOLD): the player stands there, looking along look (the FLOW route's, the one search's),
    // until the step-in comes due, then walks on along walk (WalkPath: the walking way to the leg's target) at speed m/s (0: stands,
    // the look kept), looking along each step, to its last cell and stands there; the map streamed round them at each chunk they
    // cross, the capsule with them. Ends with the step-in (a pick, none or skipped), Away, or HoldCapSeconds; then the hunter goes
    // Away.
    static HoldRun WalkHold(FrontRoomsMapWorld world, FrontRoomsMapHunter hunter, Collider body, List<GridCoord> walk, Vector3 look, float speed)
    {
        var run = new HoldRun();
        var line = new List<Vector3>();
        var along = new List<float>();
        var length = WalkLine(world, walk, line, along);
        var feet = line[0];
        var eye = feet + Vector3.up * ModuleUnits.PlayerEye;
        var clock = 0f;
        var walked = 0f;
        var repicking = false;
        Action<string> logged = text =>
        {
            if (run.line != null) return;
            run.line = text;
            run.lineSeconds = clock;
            run.metres = walked;
        };
        hunter.ShowStopLogged += logged;
        try
        {
            body.transform.position = feet;
            Physics.SyncTransforms();
            // The arrive delay: the player stands at the point until the step-in comes due (the hold begins, its first search at
            // once: clock 0).
            for (var f = 0; f < StandFrames && !Due(hunter, run) && hunter.State != HunterState.Away; f++)
            {
                hunter.Tick(Dt, feet, eye, look);
                NoteAgain(hunter, run, walked, ref repicking);
            }
            run.due = Due(hunter, run);
            // The hold: the player walks on, one Tick a frame, until the hunter steps in (a pick, none or skipped) or goes Away.
            var chunk = MapGrid.ChunkOf(world.CellOf(feet));
            for (var f = 1; run.due && f <= HoldFrames && !hunter.OnMap && hunter.State != HunterState.Away; f++)
            {
                clock = f * Dt;
                walked = Mathf.Min(speed * clock, length);
                if (walked > 0f) feet = WalkAt(line, along, walked, ref look);
                eye = feet + Vector3.up * ModuleUnits.PlayerEye;
                var c = MapGrid.ChunkOf(world.CellOf(feet));
                if (c != chunk)
                {
                    chunk = c;
                    world.StreamForTools(feet, 0f);
                }
                body.transform.position = feet;
                Physics.SyncTransforms();
                hunter.Tick(Dt, feet, eye, look);
                NoteAgain(hunter, run, walked, ref repicking);
            }
            run.away = hunter.State == HunterState.Away;
            run.unfinished = run.due && !run.away && !hunter.OnMap;
            if (run.line == null) run.metres = walked;
            run.last = hunter.LastShowRejections;
        }
        finally
        {
            hunter.ShowStopLogged -= logged;
        }
        // Off the map again (the step-in put it on), so nothing of it stands on the map the next point streams.
        hunter.SendAway(FrontRoomsRelayAwayReason.Test);
        return run;
    }

    // The step-in came due: the hold holds it (searching, or placing a held first send again), or it ended that frame (a line, or
    // the step-in itself).
    static bool Due(FrontRoomsMapHunter hunter, HoldRun run) => run.line != null || hunter.ShowStopSearching || hunter.OnMap;

    // A re-placement begun this frame (ArriveRepicking turned on): as the rung no longer held where the player stands now (the hold's
    // re-check, whose note it leaves on LastArriveReport), else as the step-in was refused as seen (StepInClearV2).
    static void NoteAgain(FrontRoomsMapHunter hunter, HoldRun run, float walked, ref bool was)
    {
        var now = hunter.ArriveRepicking;
        if (now && !was)
        {
            if (hunter.LastArriveReport.Contains(RungAgainNote))
            {
                if (run.rungAgain == 0) run.firstAgainMetres = walked;
                run.rungAgain++;
            }
            else run.seenAgain++;
        }
        was = now;
    }

    // The walk's line: the walk's cell centres in turn, and the metres along it to each; its length.
    static float WalkLine(FrontRoomsMapWorld world, List<GridCoord> walk, List<Vector3> line, List<float> along)
    {
        var metres = 0f;
        for (var k = 0; k < walk.Count; k++)
        {
            var at = world.CellCenter(walk[k]);
            if (line.Count > 0) metres += Vector3.Distance(line[line.Count - 1], at);
            line.Add(at);
            along.Add(metres);
        }
        return metres;
    }

    // The feet s metres along the walk's line (its last point beyond it); the look turns to each step's way, kept at the end.
    static Vector3 WalkAt(List<Vector3> line, List<float> along, float s, ref Vector3 look)
    {
        for (var k = 0; k + 1 < line.Count; k++)
        {
            if (s > along[k + 1]) continue;
            var d = line[k + 1] - line[k];
            d.y = 0f;
            if (d.sqrMagnitude > 1e-6f) look = d.normalized;
            var span = along[k + 1] - along[k];
            return span > 1e-6f ? Vector3.Lerp(line[k], line[k + 1], (s - along[k]) / span) : line[k + 1];
        }
        return line[line.Count - 1];
    }

    // The floor's station as HoldFloorStation holds it, after SetExitArea and before Begin: the profile's own floor station modules
    // (none: the floor plays as today), FrontRoomsFloorStation.Plan with its floorBands and floorBandStation switches, SetStation,
    // and the bands set at its strength; no fit, or the map refusing it, plays with no station (A35). What was held, in words.
    static string HoldStation(FrontRoomsMapWorld world, FrontRoomsLevelProfile profile, CellRect area, GridCoord door, ExitPlan exit, Tally tally)
    {
        var waiting = StationTemplate(profile, ZoneTheme.Level0);
        var desk = StationTemplate(profile, ZoneTheme.Office);
        if (waiting == null && desk == null)
        {
            tally.noStation++;
            return "no station (the profile has no floor station module)";
        }
        var plan = FrontRoomsFloorStation.Plan(world.Cache, waiting, desk, area, door, exit, 1, profile.floorBands, profile.floorBandStation);
        if (!plan.Ready)
        {
            tally.noStation++;
            return "no station (A35: " + plan.error + ")";
        }
        if (!world.SetStation(plan, plan.floor.module))
        {
            world.ClearStation(false);
            tally.noStation++;
            return "no station (the map refused it)";
        }
        var l = plan.layout;
        var s = l.station;
        var text = "the station " + (plan.floor.theme == ZoneTheme.Office ? "Desk" : "Waiting") + " at " + s.x + ".." + (s.x + s.w - 1) + " x " + s.y + ".." + (s.y + s.h - 1) + ", E1 " + l.e1In
            + ", " + plan.floor.walkCells + " walking cells from the door";
        var b = plan.floor.bands;
        if (!profile.floorBands) return text + ", no bands (the profile's floorBands off)";
        if (b == null) return text + ", no bands (the plan gave none)";
        var lamps = world.SetFloorBands(b, s, profile.floorBandStrength);
        tally.banded++;
        return text + ", bands " + profile.floorBandStrength + ": route " + b.route + " cells, calm " + b.calmCells + ", pressure " + b.pressureCells + ", approach " + b.approachCells
            + " cells; lamps " + lamps.steady + " Steady, " + lamps.dim + " Dim, " + lamps.off + " Off";
    }

    // A floor station module's template as the game takes it (FrontRooms3DGame.FloorStationTemplateFor): null with none, refused,
    // or of the other kind.
    static FloorStationTemplate StationTemplate(FrontRoomsLevelProfile profile, ZoneTheme theme)
    {
        var module = profile.FloorStationData(theme);
        if (module == null) return null;
        var template = FloorStationTemplate.From(module, FrontRoomsMapWorld.KitFootprint, out _);
        return template != null && template.theme == theme ? template : null;
    }

    // The FLOW route the player walks: steepest descent over the 8 neighbours of a path field from the target (as the hunter's
    // FlowRoute before 2026-12-11, its last resort now; its reach RouteFieldMetres so it spans the floor), from a cell to the target,
    // RouteMaxCells at most; the start alone when the field does not reach it. A step is not checked against the edge it crosses
    // (by the station it can cut through a wall): the points and the one search keep it; the hold walks WalkWay.
    static List<GridCoord> FlowRouteTo(FrontRoomsMapWorld world, GridCoord from, GridCoord target)
    {
        var field = new FrontRoomsMapPathField(RouteFieldMetres);
        field.Build(world, target);
        var route = new List<GridCoord> { from };
        var cell = from;
        var here = field.DistanceTo(cell);
        while (route.Count < RouteMaxCells && here > 0f && !float.IsPositiveInfinity(here))
        {
            var best = cell;
            var bestMetres = here;
            for (var dy = -1; dy <= 1; dy++)
            for (var dx = -1; dx <= 1; dx++)
            {
                if (dx == 0 && dy == 0) continue;
                var next = new GridCoord(cell.x + dx, cell.y + dy);
                var metres = field.DistanceTo(next);
                if (metres < bestMetres)
                {
                    bestMetres = metres;
                    best = next;
                }
            }
            if (best == cell) break;
            cell = best;
            here = bestMetres;
            route.Add(cell);
        }
        return route;
    }

    // THE KEEP-CLEAR WAY: the steepest descent over the 8 neighbours of a path field from a cell (the hunter's FlowRoute before
    // 2026-12-11, its last resort now: the field built from the target, KeepWayCells at most, the cell first), into a list cleared
    // first; empty where the field does not reach the cell. The list.
    static List<GridCoord> Descent(FrontRoomsMapPathField field, GridCoord from, List<GridCoord> into)
    {
        into.Clear();
        var cell = from;
        var here = field.DistanceTo(cell);
        while (into.Count < FrontRoomsMapHunter.KeepWayCells && !float.IsPositiveInfinity(here))
        {
            into.Add(cell);
            if (here <= 0f) break;
            var best = cell;
            var bestMetres = here;
            for (var dy = -1; dy <= 1; dy++)
            for (var dx = -1; dx <= 1; dx++)
            {
                if (dx == 0 && dy == 0) continue;
                var next = new GridCoord(cell.x + dx, cell.y + dy);
                var metres = field.DistanceTo(next);
                if (metres < bestMetres)
                {
                    bestMetres = metres;
                    best = next;
                }
            }
            if (best == cell) break;
            cell = best;
            here = bestMetres;
        }
        return into;
    }

    // THE KEEP-CLEAR WAY: a cell's distance (Chebyshev) from the nearest cell of a list; int.MaxValue for an empty one.
    static int Gap(List<GridCoord> cells, GridCoord cell)
    {
        var gap = int.MaxValue;
        foreach (var c in cells) gap = Mathf.Min(gap, Mathf.Max(Mathf.Abs(c.x - cell.x), Mathf.Abs(c.y - cell.y)));
        return gap;
    }

    // THE KEEP-CLEAR WAY: the cells of a way more than 2 cells (Chebyshev, the ladder's FirstSendWalkGap) off every cell of a route.
    static int CellsOff(List<GridCoord> way, List<GridCoord> route)
    {
        var off = 0;
        foreach (var c in way)
            if (Gap(route, c) > FrontRoomsMapHunter.FirstSendWalkGap) off++;
        return off;
    }

    // THE KEEP-CLEAR WAY: KeepWayForTools' source in words.
    static string KeepSourceText(int source) =>
        source == 1 ? "the arrows' way" : source == 2 ? "its walking route" : source == 3 ? "the FLOW field's descent" : "no way";

    // The hold's walking way to a leg's target: a Dijkstra from the target over the cells built now, by the moves
    // FrontRoomsMapPathField.Build takes but glass (an Open or Arch edge, a door at OpeningCostBetween's cost, each orthogonal step
    // Orthogonal metres; a diagonal of Diagonal metres only round a corner whose four edges are Open, here also with no column on
    // it; never a wall, a window, or an unbuilt or reserved cell; no inner door is locked on these floors, ZoneKeysOff), out to
    // RouteFieldMetres. Each cell reached keeps its next step toward the target (the target itself), so every step of a walk is
    // through an edge a player walks through. An edge is read only between two built cells (nothing generated).
    static Dictionary<GridCoord, GridCoord> WalkWay(FrontRoomsMapWorld world, GridCoord target)
    {
        var next = new Dictionary<GridCoord, GridCoord>();
        if (world.Cache == null || !world.IsBuilt(target)) return next;
        var metres = new Dictionary<GridCoord, float>();
        var settled = new HashSet<GridCoord>();
        var heap = new WalkHeap();
        metres[target] = 0f;
        next[target] = target;
        heap.Push(target, 0f);
        while (heap.Count > 0)
        {
            var cell = heap.Pop(out var d);
            if (settled.Contains(cell) || d > metres[cell]) continue;
            settled.Add(cell);
            // Orthogonal: sides 0 +x, 1 +y, 2 -x, 3 -y; plain: the sides that are Open edges to a built cell.
            var plain = 0;
            for (var k = 0; k < 4; k++)
            {
                var side = new GridCoord(cell.x + SideX[k], cell.y + SideY[k]);
                if (!world.IsBuilt(side)) continue;
                var edge = world.Cache.Edge(cell, side);
                if (edge == EdgeKind.Open) plain |= 1 << k;
                if (!FrontRoomsExitPlanner.Walkable(edge)) continue;
                var cost = world.OpeningCostBetween(cell, side);
                if (!float.IsPositiveInfinity(cost)) WalkReach(metres, next, heap, side, cell, d + FrontRoomsMapPathField.Orthogonal + cost);
            }
            for (var k = 0; k < 4; k++)
            {
                var dx = k < 2 ? 1 : -1;
                var dy = (k & 1) == 0 ? 1 : -1;
                if ((plain & (1 << (dx > 0 ? 0 : 2))) == 0 || (plain & (1 << (dy > 0 ? 1 : 3))) == 0) continue;
                var corner = new GridCoord(cell.x + dx, cell.y + dy);
                if (!world.IsBuilt(corner) || world.Cache.Edge(new GridCoord(cell.x + dx, cell.y), corner) != EdgeKind.Open
                    || world.Cache.Edge(new GridCoord(cell.x, cell.y + dy), corner) != EdgeKind.Open) continue;
                // The step passes the shared corner, the south-west corner of cell (x + (dx > 0), y + (dy > 0)): not through a column.
                if (ColumnAt(world, cell.x + (dx > 0 ? 1 : 0), cell.y + (dy > 0 ? 1 : 0))) continue;
                WalkReach(metres, next, heap, corner, cell, d + FrontRoomsMapPathField.Diagonal);
            }
        }
        return next;
    }

    // A column at the corner (cx, cy), the south-west corner of that cell, read from its chunk's data as FrontRoomsShedPlacement
    // reads it (never generates one; a chunk's border corners never carry one).
    static bool ColumnAt(FrontRoomsMapWorld world, int cx, int cy)
    {
        var chunk = MapGrid.ChunkOf(new GridCoord(cx, cy));
        if (!world.Cache.TryGetGenerated(chunk, out var data) || data == null || data.pillar == null) return false;
        var o = MapGrid.ChunkOrigin(chunk);
        var i = (cx - o.x) + (cy - o.y) * (MapGrid.ChunkCells + 1);
        return i >= 0 && i < data.pillar.Length && data.pillar[i];
    }

    // WalkWay's relax: a cell reached at fewer metres than before (within RouteFieldMetres) steps on toward the target to "toward".
    static void WalkReach(Dictionary<GridCoord, float> metres, Dictionary<GridCoord, GridCoord> next, WalkHeap heap, GridCoord cell, GridCoord toward, float m)
    {
        if (m > RouteFieldMetres || (metres.TryGetValue(cell, out var had) && m >= had - 1e-4f)) return;
        metres[cell] = m;
        next[cell] = toward;
        heap.Push(cell, m);
    }

    // The walk from a cell along a walking way (WalkWay) to its target, the cell first, RouteMaxCells at most; the cell alone when
    // the way does not reach it.
    static List<GridCoord> WalkPath(Dictionary<GridCoord, GridCoord> way, GridCoord from)
    {
        var walk = new List<GridCoord> { from };
        var cell = from;
        while (walk.Count < RouteMaxCells && way.TryGetValue(cell, out var step) && step != cell)
        {
            cell = step;
            walk.Add(cell);
        }
        return walk;
    }

    // A walking way's length from a cell, in words (cells, as the FLOW route's are counted).
    static string WayText(Dictionary<GridCoord, GridCoord> way, GridCoord from) =>
        way.ContainsKey(from) ? WalkPath(way, from).Count + " cells" : "no walking way";

    // WalkWay's queue: a binary heap of cells by metres.
    sealed class WalkHeap
    {
        readonly List<GridCoord> cells = new List<GridCoord>();
        readonly List<float> keys = new List<float>();

        public int Count => cells.Count;

        public void Push(GridCoord cell, float key)
        {
            cells.Add(cell);
            keys.Add(key);
            var at = cells.Count - 1;
            while (at > 0)
            {
                var parent = (at - 1) / 2;
                if (keys[parent] <= key) break;
                cells[at] = cells[parent];
                keys[at] = keys[parent];
                at = parent;
            }
            cells[at] = cell;
            keys[at] = key;
        }

        public GridCoord Pop(out float key)
        {
            var top = cells[0];
            key = keys[0];
            var last = cells.Count - 1;
            var lastCell = cells[last];
            var lastKey = keys[last];
            cells.RemoveAt(last);
            keys.RemoveAt(last);
            if (last == 0) return top;
            var at = 0;
            while (true)
            {
                var child = at * 2 + 1;
                if (child >= last) break;
                if (child + 1 < last && keys[child + 1] < keys[child]) child++;
                if (keys[child] >= lastKey) break;
                cells[at] = cells[child];
                keys[at] = keys[child];
                at = child;
            }
            cells[at] = lastCell;
            keys[at] = lastKey;
            return top;
        }
    }

    // The player's look at a route point: on to the next cell, at the route's end on from the one before (flat).
    static Vector3 Along(FrontRoomsMapWorld world, List<GridCoord> route, int i)
    {
        var d = i + 1 < route.Count ? world.CellCenter(route[i + 1]) - world.CellCenter(route[i])
            : i > 0 ? world.CellCenter(route[i]) - world.CellCenter(route[i - 1]) : Vector3.forward;
        d.y = 0f;
        return d.sqrMagnitude > 1e-6f ? d.normalized : Vector3.forward;
    }

    static void Sum(ref FrontRoomsMapHunter.ShowRejections into, FrontRoomsMapHunter.ShowRejections r)
    {
        into.searches += r.searches;
        into.walked += r.walked;
        into.excluded += r.excluded;
        into.distance += r.distance;
        into.w += r.w;
        into.nearSide += r.nearSide;
        into.wayNear += r.wayNear;
        into.cannotShed += r.cannotShed;
        into.circuitNear += r.circuitNear;
        into.candidates += r.candidates;
        into.bodyMisfit += r.bodyMisfit;
        into.notSeen += r.notSeen;
        into.fewLit += r.fewLit;
        into.untested += r.untested;
        into.viewOut += r.viewOut;
        into.reachable += r.reachable;
    }

    // What emptied a search that found none: the rule that left out its last cells, in the search's order (the reach: its own
    // rules only), else, its candidates all failing, the rule that left out most of them.
    static string EmptiedBy(FrontRoomsMapHunter.ShowRejections r, bool reach)
    {
        if (r.walked == 0) return "nothing walked";
        var left = r.walked;
        if (!reach)
        {
            left -= r.excluded;
            if (left <= 0) return "excluded";
        }
        left -= r.distance;
        if (left <= 0) return Band;
        left -= r.w;
        if (left <= 0) return OverW;
        if (!reach)
        {
            left -= r.nearSide;
            if (left <= 0) return "near side";
        }
        left -= r.wayNear;
        if (left <= 0) return "way too near";
        if (reach) return "reachable";
        left -= r.cannotShed;
        if (left <= 0) return "cannot shed";
        left -= r.circuitNear;
        if (left <= 0) return "circuit near the way";
        var rule = "body does not fit";
        var most = r.bodyMisfit;
        if (r.notSeen > most)
        {
            rule = "not seen";
            most = r.notSeen;
        }
        if (r.fewLit > most)
        {
            rule = "too few lit";
            most = r.fewLit;
        }
        if (r.untested > most) rule = "untested";
        return rule;
    }

    // Every count, in the search's order (the reach: its own rules and the cells that pass); the route views out of 15-30 m are
    // (candidate, viewpoint) pairs, named apart in times as the game's none line names them.
    static string Funnel(FrontRoomsMapHunter.ShowRejections r, bool reach)
    {
        if (reach) return r.walked + " cells walked, " + Band + " " + r.distance + ", " + OverW + " " + r.w + ", way too near " + r.wayNear + ", reachable " + r.reachable;
        return r.walked + " cells walked, excluded " + r.excluded + ", " + Band + " " + r.distance + ", " + OverW + " " + r.w + ", near side " + r.nearSide + ", way too near " + r.wayNear
            + ", cannot shed " + r.cannotShed + ", circuit near the way " + r.circuitNear + "; " + r.candidates + " candidates: body does not fit " + r.bodyMisfit + ", not seen " + r.notSeen
            + ", too few lit " + r.fewLit + ", untested " + r.untested + "; route views " + Band + " " + r.viewOut + " times";
    }

    static string PickText(FrontRoomsMapHunter.ShowStopPick p)
    {
        var inv = CultureInfo.InvariantCulture;
        return "show: " + p.circuit + " at " + p.metres.ToString("0.0", inv) + " m from " + p.playerCell + " (stands at " + p.cell + ", " + p.walk + " walking cells from the Relay, W "
            + p.w.ToString("0.0", inv) + " m, seen from " + (p.view == 0 ? "the player's cell" : "route cell " + p.view + " " + p.viewCell) + " at " + p.viewMetres.ToString("0.0", inv) + " m, "
            + p.lit + " lit cells between)";
    }

    // The one search's shares and sums, for a seed or the total.
    static void Shares(StringBuilder block, Tally t)
    {
        Say(block, "  first send placed " + Share(t.placed, t.points) + " of the points (rungs 1/2/3/4: " + t.rungs[1] + "/" + t.rungs[2] + "/" + t.rungs[3] + "/" + t.rungs[4]
            + ", of them reachable " + t.rungsReachable[1] + "/" + t.rungsReachable[2] + "/" + t.rungsReachable[3] + "/" + t.rungsReachable[4] + "); a show reachable from "
            + Share(t.reachable, t.placed) + " of those; a show found for " + Share(t.found, t.placed) + " of those (" + Share(t.found, t.reachable)
            + " of the reachable)" + (t.foundUnreachable > 0 ? "; FOUND BUT NOT REACHABLE " + t.foundUnreachable + " (the reach must hold for every pick)" : ""));
        Say(block, "  by leg: toward the TV (its key not taken) " + LegText(t, LegTv) + "; toward N (after the take, or with no station) " + LegText(t, LegN));
        Say(block, "  the reach, summed over the " + t.reachSummed + " first sends no show can be reached from: " + Funnel(t.reach, true));
        Say(block, "  the search, summed over the " + t.searchSummed + " reachable ones that found none: " + Funnel(t.search, false));
        Say(block, "  emptied by (each first send with no show, the rule that left out its last cells): " + EmptiedText(t.emptied));
    }

    static string LegText(Tally t, int leg) =>
        t.legPoints[leg] + " points, placed " + t.legPlaced[leg] + ", reachable " + t.legReachable[leg] + ", found " + t.legFound[leg];

    // The hold's numbers, a block a speed (the class summary's THE HOLD'S NUMBERS); the maps with a show only in total, the example
    // only for a seed.
    static void HoldLines(StringBuilder block, Tally t, float[] speeds, bool seed)
    {
        var inv = CultureInfo.InvariantCulture;
        for (var p = 0; p < t.holds.Length && p < speeds.Length; p++)
        {
            var h = t.holds[p];
            var at = "  the hold at " + Speed(speeds[p]);
            Say(block, at + ": a show found for " + Share(h.found, h.held) + " of the first sends held (one search at the point: " + Share(t.found, t.placed) + "); the first pick "
                + PickTimes(h) + "; skipped by the reach " + h.skipped + "; found none " + h.none
                + (h.noneFull > 0 ? " (" + (h.noneFullSearches / (float)h.noneFull).ToString("0.0", inv) + " searches each)" : "")
                + (seed ? "" : "; a show on " + h.maps + " of " + t.maps + " maps"));
            Say(block, at + ", placed again: the rung no longer held where the player walked " + h.rungAgain
                + (h.rungAgain > 0 ? " (" + h.rungAgainTimes + " times; " + h.rungAgainFound + " then found a show; the first after a median "
                    + Rank(h.againMetres, 50).ToString("0.0", inv) + " m of walk)" : "")
                + ", the step-in refused as seen " + h.seenAgain + (h.seenAgain > 0 ? " (" + h.seenAgainTimes + " times)" : "") + "; gone Away " + h.away + ", still held at the "
                + Seconds(HoldCapSeconds) + " s cap " + h.unfinished + (h.neverDue > 0 ? ", never due " + h.neverDue : "")
                + (h.elsewhere > 0 ? "; PLACED ELSEWHERE than the first pass, or not at all, " + h.elsewhere : ""));
            Say(block, at + ", by leg: toward the TV found " + h.legFound[LegTv] + " of " + h.legHeld[LegTv] + ", toward N found " + h.legFound[LegN] + " of " + h.legHeld[LegN]);
            Say(block, at + ", the rule that emptied the last search (each first send that never found one): " + EmptiedText(h.emptied));
            if (seed)
                Say(block, at + ", example: " + (h.example.Length > 0 ? h.example : "no show in any hold" + (h.nearMiss.Length > 0 ? "; the nearest miss, " + h.nearMiss : "")));
        }
    }

    // The times to the first pick: at once, the median, the 90th percentile and the latest, and any past the hold's 10 s (a search
    // after a re-placement's arrive delay ran past them); "-" with no pick.
    static string PickTimes(Hold h)
    {
        if (h.pickSeconds.Count == 0) return "-";
        var inv = CultureInfo.InvariantCulture;
        var late = h.pickSeconds.Count(s => s > FrontRoomsMapHunter.ShowSearchSeconds + Dt * .5f);
        return "after the step-in came due: " + h.atOnce + " at once, median " + Rank(h.pickSeconds, 50).ToString("0.0", inv) + " s, 90th percentile "
            + Rank(h.pickSeconds, 90).ToString("0.0", inv) + " s, latest " + h.pickSeconds.Max().ToString("0.0", inv) + " s"
            + (late > 0 ? " (" + late + " past " + Seconds(FrontRoomsMapHunter.ShowSearchSeconds) + " s: a re-placement's arrive delay ran past the hold)" : "");
    }

    // The p-th percentile by nearest rank (the value at rank ceil(p n / 100) in order); NaN with none.
    static float Rank(List<float> values, int p)
    {
        if (values.Count == 0) return float.NaN;
        var sorted = values.OrderBy(v => v).ToList();
        return sorted[Mathf.Clamp((p * sorted.Count + 99) / 100, 1, sorted.Count) - 1];
    }

    static void Totals(StringBuilder block, Tally t, int floor, float[] speeds, int errors, double seconds)
    {
        Say(block, "TOTAL over " + t.maps + " floor " + floor + " maps (" + t.noFloor + " with no floor " + floor + ", " + t.noExit + " with no EXIT planned, " + t.noStation
            + " playing with no station, " + t.banded + " with bands" + (errors > 0 ? ", " + errors + " seed(s) threw" : "") + "), " + t.points + " points on " + t.routeCells + " route cells, "
            + seconds.ToString("0", CultureInfo.InvariantCulture) + " s");
        Shares(block, t);
        if (speeds.Length > 0)
            Say(block, "  the hold's walk, a walking way to the leg's target (no wall, no glass): first sends held where none leads on (the player stood) " + t.noWalk + " of the "
                + t.placed + " placed");
        HoldLines(block, t, speeds, false);
        KeepLines(block, t);
    }

    // THE KEEP-CLEAR WAY's two lines, for a seed or the total (the class summary's THE KEEP-CLEAR WAY): (i) the ladder's sends against
    // the walking way from their point, those within 2 cells listed (the first few) with the way the hunter kept; (ii) the FLOW field's
    // descent against the same walking way.
    static void KeepLines(StringBuilder block, Tally t)
    {
        var listed = t.keepNear > 0 ? ": " + string.Join("; ", t.keepNearList) + (t.keepNear > t.keepNearList.Count ? "; and " + (t.keepNear - t.keepNearList.Count) + " more" : "") : "";
        Say(block, "  the keep-clear way (A40: the generic first send's rungs 1-3 keep more than 2 cells off it; no cue driver here, so the hunter's walking route toward the leg's"
            + " target): " + Share(t.keepNear, t.keepSends) + " of the rung 1-3 first sends anchored on the FLOW target at a point the walking way leads on from stood within 2 cells"
            + " (Chebyshev) of the walking way from the point (its first " + FrontRoomsMapHunter.KeepWayCells + " cells)" + listed + "; the hunter kept its walking route for " + t.keepByWalk
            + " of those sends, the FLOW field's descent (no walking route) for " + t.keepByDescent);
        Say(block, "  the FLOW field's descent (the way the ladder kept clear before 2026-12-11), from the points its field reaches with the walking way leading on: it left cells of"
            + " the walking way more than 2 cells off its route at " + Share(t.flowLeft, t.flowPoints) + " points (" + t.flowLeftCells + " cells)");
    }

    static string EmptiedText(Dictionary<string, int> emptied)
    {
        if (emptied.Count == 0) return "-";
        return string.Join(", ", emptied.OrderByDescending(p => p.Value).ThenBy(p => p.Key, StringComparer.Ordinal).Select(p => p.Key + " " + p.Value));
    }

    static string Share(int part, int whole) =>
        part + " of " + whole + (whole > 0 ? " (" + (100f * part / whole).ToString("0", CultureInfo.InvariantCulture) + "%)" : "");

    static string Nth(int k) => k == 1 ? "1st" : k == 2 ? "2nd" : k == 3 ? "3rd" : k + "th";

    static string Seconds(float s) => s.ToString("0.0##", CultureInfo.InvariantCulture);

    static string Speed(float v) => v.ToString("0.0##", CultureInfo.InvariantCulture) + " m/s";

    static string SpeedsText(float[] speeds) => string.Join(" and ", speeds.Select(Speed));

    static void Say(StringBuilder block, string line) => block.Append(Tag).Append(line).Append('\n');

    // -surveyMode: "single" surveys one search a point (the numbers before the hold); "hold", or none, holds each first send too.
    static bool SingleMode()
    {
        var mode = ArgString("-surveyMode");
        if (mode == null || string.Equals(mode, "hold", StringComparison.OrdinalIgnoreCase)) return false;
        if (string.Equals(mode, "single", StringComparison.OrdinalIgnoreCase)) return true;
        Debug.LogWarning(Tag + "-surveyMode " + mode + ": hold or single; the hold runs.");
        return false;
    }

    // -surveySpeed v[,v...]: the hold's walking speeds (m/s, 0-MaxSpeed, MaxSpeeds at most), a pass each; WalkSpeed and
    // CautiousSpeed when it is absent or none of it reads.
    static float[] ArgSpeeds()
    {
        var speeds = new List<float>();
        var text = ArgString("-surveySpeed");
        if (text != null)
            foreach (var part in text.Split(','))
                if (speeds.Count < MaxSpeeds && float.TryParse(part.Trim(), NumberStyles.Float, CultureInfo.InvariantCulture, out var v) && !float.IsNaN(v))
                    speeds.Add(Mathf.Clamp(v, 0f, MaxSpeed));
        if (speeds.Count == 0)
        {
            speeds.Add(WalkSpeed);
            speeds.Add(CautiousSpeed);
        }
        return speeds.ToArray();
    }

    static int ArgInt(string name, int fallback)
    {
        var text = ArgString(name);
        return text != null && int.TryParse(text, NumberStyles.Integer, CultureInfo.InvariantCulture, out var v) ? v : fallback;
    }

    static string ArgString(string name)
    {
        var args = Environment.GetCommandLineArgs();
        for (var i = 0; i + 1 < args.Length; i++)
            if (args[i] == name) return args[i + 1];
        return null;
    }
#endif
}
