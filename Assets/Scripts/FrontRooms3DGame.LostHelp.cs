using System;
using System.Globalization;
using FrontRooms.Map;
using UnityEngine;

/// <summary>
/// Lost-player help, the game's half (Red 2026-11-12 21:26 PST "C+D"; 20_design.md sections 7-9; MAP_GENERATION.md "Lost-player
/// help"). D, the way out comes to you: on the lost watch's ReplanWanted (stage 3: 600 m walked without getting nearer, the goal
/// over 90 m straight and its chunk not built) the goal is planned again round the player, by the map's steps
/// (FrontRoomsMapWorld.Replan.cs) over two frames:
/// - asked: refused on floor 1 (its start group stays; C alone helps there), with the profile's lostReplan off, under the harness
///   without -autopilotReplan, with Run! rooms, foil, alarm doors or a pool plan on, or with no EXIT; else held for the leg;
/// - tried every ReplanTryEvery seconds while nothing holds the player (play, no seal or change, no close-up, shot, key turn or
///   climb, no Relay warning, chase or door break, the player on a built map cell); cancelled when the leg ends (the goal near, the
///   key taken, a new floor); a failure (no site, no station, not nearer) retried after ReplanRetrySeconds, at most
///   ReplanMaxFailures times a leg;
/// - frame A: ReplanExitStep (what moves, the pre-shift, the new X); frame B: the walkable stair's new shell, ReplanStationStep (the
///   new station, the gain rule), ReplanCommit, then the stairwell or shell swapped (both hidden: their chunks are gone), the cue
///   driver's Replanned, the REPLAN line, Event("replan") and GoalReplanned.
/// Nothing in view changes (rule 11): the map only moves pieces whose chunks are all gone and puts new ones 3+ chunk rings out.
/// The same on desktop, iPhone, iPad and WebGL (the profile's switch; the command line's say in the Editor and a desktop player).
/// </summary>
public sealed partial class FrontRooms3DGame
{
    /// <summary>
    /// D: the goal was planned again on this floor (once per commit, after the map, the stairwell or shell and the cue driver
    /// changed): the map, the Relay, the floor. 游戏视觉's station dress listens to re-dress the new station
    /// (FrontRoomsStationDress: GoalReplanned += OnFloorChanged, the same signature as FloorChanged). FloorChanged is not raised.
    /// </summary>
    public static event Action<FrontRoomsMapWorld, FrontRoomsMapHunter, int> GoalReplanned;

    /// <summary>Seconds between tries while a re-plan is asked; seconds after a failed try; failed tries a leg before it gives up.</summary>
    public const float ReplanTryEvery = .5f, ReplanRetrySeconds = 10f;
    public const int ReplanMaxFailures = 3;

    // Play Mode without a domain reload keeps statics: each session starts empty.
    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.SubsystemRegistration)]
    static void ResetLostHelpStatics()
    {
        GoalReplanned = null;
    }

    // D's switch for this run (the profile's lostReplan, the command line's say, the harness's rule), read once at the run's start.
    bool lostReplanOn;
    // The start area the floor's planners were given (PlanExit); a re-plan reads it while the map still holds the start area.
    CellRect lostPlanArea;
    // The asked re-plan: pending for the leg whose goal it was asked on; frame B due next frame with the proposal of frame A.
    bool replanPending, replanFrameB;
    GridCoord replanGoal;
    bool replanGoalIsStation;
    float replanClock, replanRetryAt, replanAskedAt;
    int replanFailures, replanCount;
    string replanWait;
    ReplanProposal replanProposal;

    /// <summary>D is on for this run (the profile's lostReplan, -lostReplan / -lostReplanOff, the harness's rule).</summary>
    public bool LostReplanOn => lostReplanOn;

    /// <summary>Re-plans committed on this floor.</summary>
    public int ReplanCount => replanCount;

    /// <summary>A re-plan is asked and waiting or being tried.</summary>
    public bool ReplanPending => replanPending;

    /// <summary>The last proposal that committed (tools and tests), or null.</summary>
    public ReplanProposal LastReplan { get; private set; }

    // The run's start (StartRunInPlace, before MapRunStarted): the switch and the watch's events.
    void LostHelpRunBegin(FrontRoomsLevelProfile profile)
    {
        var asked = profile != null && profile.lostReplan;
        var harness = HarnessRunning;
#if UNITY_EDITOR || UNITY_STANDALONE
        var args = Environment.GetCommandLineArgs();
        if (Array.IndexOf(args, "-lostReplan") >= 0) asked = true;
        var autoAsked = Array.IndexOf(args, "-autopilotReplan") >= 0;
        if (harness) asked = autoAsked;
        if (Array.IndexOf(args, "-lostReplanOff") >= 0) asked = false;
#else
        if (harness) asked = false;
#endif
        lostReplanOn = asked;
        FrontRoomsLostWatch.ReplanWanted -= OnReplanWanted;
        FrontRoomsLostWatch.ReplanWanted += OnReplanWanted;
        FrontRoomsLostWatch.StageChanged -= OnLostStage;
        FrontRoomsLostWatch.StageChanged += OnLostStage;
        // C (FrontRooms3DGame.LostSheet.cs): its switch and its director, before the floor's start forgets the last floor's sheets.
        LostSheetRunBegin(profile);
        LostHelpFloorBegin();
        Log("LOST · D (the way out comes to you) " + (lostReplanOn ? "on: floors 2+ plan the goal again round a very lost player, out of sight" : "off")
            + (harness ? " (harness: -autopilotReplan " + (lostReplanOn ? "given" : "not given") + ")" : ""));
    }

    // A new floor (ChangeFloor, before FloorChanged): nothing asked, the count from 0.
    void LostHelpFloorBegin()
    {
        replanPending = replanFrameB = false;
        replanProposal = null;
        replanCount = replanFailures = 0;
        replanWait = null;
        LostSheetFloorBegin();
    }

    // The game goes (OnDestroy).
    void LostHelpOff()
    {
        FrontRoomsLostWatch.ReplanWanted -= OnReplanWanted;
        FrontRoomsLostWatch.StageChanged -= OnLostStage;
        replanPending = replanFrameB = false;
        replanProposal = null;
        LostSheetOff();
    }

    // 20_design 7's suggested line: every stage change of the lost watch, for the playtest's logs (not under the harness unless asked).
    void OnLostStage(int stage)
    {
        if (!mapPlay || map == null || (HarnessRunning && !lostReplanOn)) return;
        var w = FrontRoomsLostWatch.Current;
        if (w == null) return;
        Event("lost", "stage " + stage.ToString(CultureInfo.InvariantCulture) + ", route " + Metres0(w.Metres) + " m, best " + Metres0(w.Best) + " m, walked "
            + Metres0(w.WalkedSinceProgress) + " m, goal " + (w.HasGoal ? (w.GoalIsStation ? "station " : "EXIT ") + w.Goal : "none"));
    }

    static string Metres0(float v) => float.IsPositiveInfinity(v) ? "inf" : v.ToString("0", CultureInfo.InvariantCulture);

    // Runs, Run! rooms, foil, alarm doors and pools decide devices and corridors per zone once; a re-plan does not plan round them.
    bool ReplanDevicesOn => map != null && (map.RunRoomsOn || map.FoilOn || map.AlarmDoorsOn || (map.Cache != null && map.Cache.Pool != null));

    // The lost watch's D moment (once per leg).
    void OnReplanWanted()
    {
        if (!mapPlay || map == null) return;
        var w = FrontRoomsLostWatch.Current;
        var why = !lostReplanOn ? "D is off (the profile's lostReplan)"
            : floor <= 1 ? "floor 1 keeps its start group (the evacuation plan alone helps there)"
            : !map.HasExitArea || !exitPlan.found ? "the floor has no EXIT"
            : ReplanDevicesOn ? "Run! rooms, foil, alarm doors or a pool plan are on"
            : w == null || !w.HasGoal ? "the watch has no goal"
            : null;
        if (why != null)
        {
            Log("REPLAN · " + FloorLabel(floor) + " (floor " + floor + ") · refused: " + why);
            if (lostReplanOn || !HarnessRunning) Event("replan", "refused: " + why);
            return;
        }
        replanPending = true;
        replanFrameB = false;
        replanProposal = null;
        replanGoal = w.Goal;
        replanGoalIsStation = w.GoalIsStation;
        replanClock = ReplanTryEvery;
        replanRetryAt = 0f;
        replanFailures = 0;
        replanWait = null;
        replanAskedAt = elapsed;
        Log("REPLAN · " + FloorLabel(floor) + " (floor " + floor + ") · asked: " + w.WalkedSinceProgress.ToString("0", CultureInfo.InvariantCulture) + " m walked without getting nearer, the "
            + (w.GoalIsStation ? "station" : "EXIT") + " " + w.GoalStraightMetres.ToString("0", CultureInfo.InvariantCulture) + " m straight / " + Metres0(w.Metres) + " m by route");
        Event("replan", "asked");
    }

    // What holds a re-plan back now (null: nothing). The same holds as the seal's, and the Relay's threat as the watch reads it.
    string ReplanHold()
    {
        if (phase != Phase.Playing) return "not playing";
        if (floorSwap != FloorSwap.None || map.ExitSealing) return "the seal or the change";
        if (FrontRoomsInspect.Active || InspectingNow) return "a close-up";
        if (rig != null && rig.InShot) return "a shot";
        if (glassShot != null && (glassShot.Active || glassShot.Blending)) return "the glass shot";
        if (doorShot != null && (doorShot.UnlockActive || doorShot.KeyClock >= 0f)) return "a key";
        if (pullClear.HasValue || climbTime >= 0f) return "a climb";
        if (relay != null && (relay.WarnStage > 0 || relay.State == HunterState.Chase || relay.State == HunterState.BreakDoor)) return "the Relay";
        if (!map.IsBuilt(map.CellOf(playerRoot.position))) return "the player is not on a built map cell";
        return null;
    }

    // Each frame of play, after the seal (UpdateMapPlay).
    void UpdateLostHelp(float dt)
    {
        // C first (its seen test runs every frame, whatever holds a re-plan).
        UpdateLostSheet(dt);
        if (!replanPending || map == null || playerRoot == null) return;
        var w = FrontRoomsLostWatch.Current;
        // The watch v2 (交互设计, 12-09) holds its stage near the goal, so the goal near is its own reason (GoalNear).
        if (w == null || !w.HasGoal || w.Stage < 3 || w.GoalNear || w.Goal != replanGoal || w.GoalIsStation != replanGoalIsStation)
        {
            replanPending = replanFrameB = false;
            replanProposal = null;
            Log("REPLAN · " + FloorLabel(floor) + " (floor " + floor + ") · cancelled: " + (w == null || !w.HasGoal ? "no goal" : w.Stage < 3 || w.GoalNear ? "the goal is near (the leg is won)" : "a new goal (the key, a floor)"));
            return;
        }
        if (replanFrameB)
        {
            ReplanFrameB();
            return;
        }
        replanClock += dt;
        if (replanClock < ReplanTryEvery || elapsed < replanRetryAt) return;
        replanClock = 0f;
        var hold = ReplanHold();
        if (hold != null)
        {
            ReplanWaits(hold);
            return;
        }
        var cell = map.CellOf(playerRoot.position);
        var area = map.HasStartArea ? lostPlanArea : default(CellRect);
        var p = map.ReplanExitStep(floor, floorSeed, replanCount + 1, cell, area, exitPlan, stairRun, w.Metres);
        if (p.scope == ReplanScope.Wait)
        {
            ReplanWaits(p.why);
            return;
        }
        if (p.why != null)
        {
            ReplanFailed(p.why, p);
            return;
        }
        replanProposal = p;
        replanFrameB = true;
    }

    // One REPLAN line per new reason to wait.
    void ReplanWaits(string why)
    {
        if (why == replanWait) return;
        replanWait = why;
        Log("REPLAN · " + FloorLabel(floor) + " (floor " + floor + ") · waits: " + why);
    }

    void ReplanFailed(string why, ReplanProposal p)
    {
        replanFailures++;
        replanFrameB = false;
        replanProposal = null;
        var times = p != null ? " · plan A " + p.msA.ToString("0.0", CultureInfo.InvariantCulture) + " ms, B " + p.msB.ToString("0.0", CultureInfo.InvariantCulture) + " ms" : "";
        if (replanFailures >= ReplanMaxFailures)
        {
            replanPending = false;
            Log("REPLAN · " + FloorLabel(floor) + " (floor " + floor + ") · gave up after " + replanFailures + " tries this leg: " + why + times);
            Event("replan", "gave up: " + why);
            return;
        }
        replanRetryAt = elapsed + ReplanRetrySeconds;
        Log("REPLAN · " + FloorLabel(floor) + " (floor " + floor + ") · try " + replanFailures + " failed: " + why + times + "; again in " + ReplanRetrySeconds.ToString("0", CultureInfo.InvariantCulture) + " s");
    }

    // Frame B: the shell first (a factory that gives none costs nothing), then the station and the gain rule, then the commit.
    void ReplanFrameB()
    {
        replanFrameB = false;
        var p = replanProposal;
        replanProposal = null;
        if (p == null) return;
        var hold = ReplanHold();
        if (hold != null)
        {
            ReplanWaits(hold);
            return;
        }
        IFrontRoomsStairShell shell = null;
        var shellLamp = -1f;
        if (p.moveExit && p.exit.stair)
        {
            // CreateStairShell reads exitPlan and resets the exit shell's bookkeeping: the standing shell's is kept.
            var keepPlan = exitPlan;
            var keepShown = exitShellShown;
            var keepLamp = exitShellLamp;
            exitPlan = p.exit;
            shell = CreateStairShell();
            shellLamp = exitShellLamp;
            exitPlan = keepPlan;
            exitShellShown = keepShown;
            exitShellLamp = keepLamp;
            if (shell == null)
            {
                stairRun = false;
                Debug.LogWarning("[FrontRooms3D] STAIR · the shell factory gave no shell for a re-planned X1 " + p.exit.exitCell + ": the rest of the run keeps C22's vestibule");
                ReplanFailed("no stair shell (the next try plans C22's vestibule)", p);
                return;
            }
            HideShell(shell);
        }
        var cell = map.CellOf(playerRoot.position);
        var area = map.HasStartArea ? lostPlanArea : default(CellRect);
        if (!map.ReplanStationStep(p, cell, area, floorWaiting, floorDesk))
        {
            if (shell != null && shell.Root != null) Destroy(shell.Root.gameObject);
            ReplanFailed(p.why, p);
            return;
        }
        ReplanCommit(p, shell, shellLamp);
    }

    static void HideShell(IFrontRoomsStairShell shell)
    {
        if (!(shell is IFrontRoomsStairShellVisible visible)) return;
        try { visible.SetVisible(false); }
        catch (Exception e) { Debug.LogException(e); }
    }

    void ReplanCommit(ReplanProposal p, IFrontRoomsStairShell shell, float shellLamp)
    {
        var watch = System.Diagnostics.Stopwatch.StartNew();
        var oldExit = exitPlan;
        var bands = map.ReplanCommit(p);
        if (p.moveExit)
        {
            exitPlan = p.exit;
            exitRefused = false;
            // The old stairwell or shell: hidden (X's chunk is gone), so it goes unseen.
            if (exitStairwell != null)
            {
                Destroy(exitStairwell.gameObject);
                exitStairwell = null;
            }
            if (exitShell != null)
            {
                var root = exitShell.Root;
                exitShell = null;
                if (root != null) Destroy(root.gameObject);
            }
            if (p.exit.stair)
            {
                exitShell = shell;
                exitShellShown = 0;
                exitShellLamp = shellLamp;
            }
            else exitStairwell = FrontRoomsStairwell.Create(map, p.exit.exitCell, transform);
            // The next floor's seed is searched from the new X at the seal.
            stairNextSeedFloor = stairNextSeedTier = -1;
            UpdateStairwells();
        }
        replanCount++;
        replanPending = false;
        replanWait = null;
        LastReplan = p;
        if (floorStationRow != null)
        {
            floorStationRow.replans++;
            floorStationRow.replanAt = elapsed;
            floorStationRow.replanE1In = p.moveStation ? p.station.layout.e1In : floorStationRow.e1In;
            floorStationRow.replanWalkCells = p.goalWalkCells;
            floorStationRow.replanExitCells = p.moveExit ? p.exit.distance : -1;
        }
        FrontRoomsWayCueDriver.Current?.Replanned();
        var commitMs = p.msCommit + (float)watch.Elapsed.TotalMilliseconds;
        var w = FrontRoomsLostWatch.Current;
        var detail = "re-plan " + replanCount + " (asked " + (elapsed - replanAskedAt).ToString("0", CultureInfo.InvariantCulture) + " s before) · " + (p.scope == ReplanScope.Station ? "before the key" : "after the key or no station") + " · player " + p.ask.from
            + " chunk " + p.ask.fromChunk + ", " + (w != null ? w.WalkedSinceProgress.ToString("0", CultureInfo.InvariantCulture) : "?") + " m walked, goal " + p.oldMetres.ToString("0", CultureInfo.InvariantCulture)
            + " m by route -> " + p.newMetres.ToString("0", CultureInfo.InvariantCulture) + " m by walk · sector " + p.ask.sector + " (" + ReplanAsk.SectorName(p.ask.sector) + ")"
            + (p.moveStation ? " · station E1 " + p.oldStationE1 + " -> " + p.station.layout.e1In + ", " + p.station.floor.walkCells + " walking cells (band 10-" + p.stationBandMax + ", cone +-" + p.stationCone + ")" : "")
            + (p.moveExit ? " · EXIT X " + oldExit.exitCell + " -> " + p.exit.exitCell + ", " + p.exit.distance + " walking cells (band " + p.exit.bandMin + "-" + p.exit.bandMax + ", cone +-" + p.exitCone + ")"
                + (p.exit.stair ? ", stair" : "") : " · EXIT X " + oldExit.exitCell + " kept")
            + (map.ExitLocked ? ", locked" : "") + " · pre-shifted " + p.preShifted + " chunks · bands " + (bands.had ? "off (" + bands.autoNow + " lamps Auto now, " + bands.heldCells + " held in " + bands.heldChunks + " chunks until their shift)" : "none")
            + " · plan A " + p.msA.ToString("0.0", CultureInfo.InvariantCulture) + " ms, B " + p.msB.ToString("0.0", CultureInfo.InvariantCulture) + " ms, commit " + commitMs.ToString("0.0", CultureInfo.InvariantCulture) + " ms";
        Log("REPLAN · " + FloorLabel(floor) + " (floor " + floor + ") · " + detail);
        if (bands.had) Log("BANDS - " + FloorLabel(floor) + " (floor " + floor + ") - off for the rest of the floor (re-plan " + replanCount + ")");
        Event("replan", detail);
        SaveEvents();
        var handlers = GoalReplanned;
        if (handlers == null) return;
        foreach (var d in handlers.GetInvocationList())
        {
            try { ((Action<FrontRoomsMapWorld, FrontRoomsMapHunter, int>)d)(map, relay, floor); }
            catch (Exception e) { Debug.LogException(e); }
        }
    }
}
