using System;
using System.Globalization;
using FrontRooms.Map;
using UnityEngine;

/// <summary>
/// The lost-player watch (interaction design line; Red 2026-11-12 21:26 PST: "C+D", on the options in
/// Documentation/research/interaction/wayfinding/20_design.md, sections 2 and 7). It judges and never helps: a player is lost
/// when they keep walking but never get nearer the goal than they have already been on this leg.
///
/// The goal is the route field's target (FrontRoomsWayfinding.TryGetTarget: the station TV until the floor key is taken, then
/// N in front of the EXIT), and "how near" is the field's metres at the player's cell (FrontRoomsWayfinding.MetresAt, with
/// the frontier rule for a goal that is far or not built): Left 4 Dead's flow distance, turned round.
/// v2 (Red 2026-12-09, all as recommended, after the 12-06 playtest: a lost player wandered 17 minutes, the first help came 6.5
/// minutes in, and a lucky approach restarted the count): every metre walked adds to LostMetres, and every new best (any route
/// shorter than the leg's best so far) pays back CreditFactor times its gain, so a player making progress stays near 0 while
/// one who wanders piles up lost metres, and a chance approach no longer wipes the count. LostMetres raises the stage (1 at
/// Stage1Walked, 2 at Stage2Walked, 3 at Stage3Walked). Within a leg the stage only rises; it goes back to 0 only when a new
/// leg begins (a new run or floor, the key taken, the goal planned again). Near the goal (GoalNearMetres by route) nothing
/// counts and the stage holds, so the help still shows a player who turns away from the EXIT a room off (12-06, 13:50).
/// The walk counts only while playing with no close-up and with the Relay neither warning nor chasing (its own arrows show
/// then, and getting away comes first). WalkedSinceProgress keeps v1's meaning for the lost sheet's cadence.
///
/// The help belongs to the consumers. C: an evacuation plan on a wall of the room the player enters next (StageChanged to 2;
/// the graphic, game visual and level design lines). D: the goal planned again round a player who is very lost and far from
/// it (ReplanWanted; the level design line). Until they listen, the watch only logs each change ("[FR lost]"). The same rules
/// on desktop, iPhone, iPad and WebGL (the route field runs everywhere). No allocation per frame; ASCII; no tuples.
/// It reads the field only once the field is built for the watch's goal, and runs after the cue driver's LateUpdate: in the
/// frame a goal switches (the floor key taken, a new floor, a re-plan) the target is new at once while the field still routes
/// to the old goal until the driver's next Refresh, and a read then poisoned the leg (12-09; see LateUpdate).
/// </summary>
[AddComponentMenu("")]
[DisallowMultipleComponent]
[DefaultExecutionOrder(100)] // after FrontRoomsWayCueDriver (default 0), so its Step refreshes the field first; readers use Update
public sealed class FrontRoomsLostWatch : MonoBehaviour
{
    // ---------- values (20_design.md section 6; the Week 12 playtest's logs tune them) ----------

    /// <summary>v1's new best for WalkedSinceProgress (the lost sheet's cadence): the route at least this much shorter than
    /// that walk's best so far (two cells).</summary>
    public const float ProgressMetres = 6f;
    /// <summary>A new best pays back this many lost metres per metre of route gained (a straight walk to the goal stays at 0).</summary>
    public const float CreditFactor = 1.5f;
    /// <summary>Lost metres for stage 1 (the wall leans 30 degrees): about 28 s of walking at 3.2 m/s, in play about 1.5-2 min
    /// (12-06: subject 1 counted about 0.9 m a second). v1: 180.</summary>
    public const float Stage1Walked = 90f;
    /// <summary>Stage 2 (the wall leans 60 degrees; C's evacuation plan): about 3-3.5 min in play. v1: 360.</summary>
    public const float Stage2Walked = 180f;
    /// <summary>Stage 3: D may plan the goal again (ReplanWanted). Unchanged.</summary>
    public const float Stage3Walked = 600f;
    /// <summary>Within this route distance of the goal (four cells) nothing counts and the stage holds: the goal is in sight or
    /// a room away.</summary>
    public const float GoalNearMetres = 12f;
    /// <summary>D only farther than this from the goal in a straight line, with the goal's chunk not built (the 5 x 5 chunks
    /// kept round the player reach about 60 m), so nobody sees the old goal go.</summary>
    public const float ReplanStraightMetres = 90f;

    // A frame's move longer than this is a teleport (a floor change, a tool), never a walk.
    const float TeleportMetres = 1.5f;

    // ---------- what consumers read ----------

    /// <summary>The watch of the running game (made after the first scene loads; it survives scene loads), or null.</summary>
    public static FrontRoomsLostWatch Current { get; private set; }

    /// <summary>The stage changed: 0 not lost (a new leg), 1 to 3 lost for longer.</summary>
    public static event Action<int> StageChanged;

    /// <summary>D's moment, at most once per leg: stage 3, farther than ReplanStraightMetres from the goal in a straight line,
    /// and the goal's chunk not built.</summary>
    public static event Action ReplanWanted;

    /// <summary>0 not lost; 1, 2, 3 once LostMetres reached Stage1Walked, Stage2Walked, Stage3Walked on this leg.</summary>
    public int Stage { get; private set; }
    /// <summary>The route field's metres from the player's cell to the goal now; +inf where the field does not reach.</summary>
    public float Metres { get; private set; } = float.PositiveInfinity;
    /// <summary>The least Metres of this leg.</summary>
    public float Best { get; private set; } = float.PositiveInfinity;
    /// <summary>v2's measure: metres walked while Counting, less CreditFactor times every gain on Best; never below 0.</summary>
    public float LostMetres { get; private set; }
    /// <summary>v1's walk: metres walked while Counting since the last route ProgressMetres shorter than this walk's best;
    /// 0 again on such a best and near the goal. The lost sheet's cadence sums it across those resets.</summary>
    public float WalkedSinceProgress { get; private set; }
    /// <summary>The player is within GoalNearMetres of the goal by route now.</summary>
    public bool GoalNear { get; private set; }
    /// <summary>The leg's goal: the station TV's cell, or N in front of the EXIT.</summary>
    public bool HasGoal { get; private set; }
    public GridCoord Goal { get; private set; }
    public bool GoalIsStation { get; private set; }
    /// <summary>Straight metres from the player's cell to the goal's.</summary>
    public float GoalStraightMetres { get; private set; } = float.PositiveInfinity;
    /// <summary>The goal's chunk is built (within the chunks kept round the player).</summary>
    public bool GoalBuilt { get; private set; }
    /// <summary>This frame's walk counted: playing, no close-up, no Relay warning or chase, the field reaching the player, the
    /// goal not near.</summary>
    public bool Counting { get; private set; }

    FrontRoomsMapWorld map;
    FrontRoomsMapHunter hunter;
    Vector3 lastFeet;
    bool lastSet, replanSent;
    // v1's best for WalkedSinceProgress (moved only by ProgressMetres steps).
    float progressBest = float.PositiveInfinity;

    // Play Mode without a domain reload keeps statics: each session starts empty.
    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.SubsystemRegistration)]
    static void ResetStatics()
    {
        Current = null;
        StageChanged = null;
        ReplanWanted = null;
    }

    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.AfterSceneLoad)]
    static void Boot()
    {
        if (Current != null) return;
        var go = new GameObject("FrontRooms Lost Watch");
        DontDestroyOnLoad(go);
        go.AddComponent<FrontRoomsLostWatch>();
    }

    void Awake()
    {
        Current = this;
    }

    void OnDestroy()
    {
        if (Current == this) Current = null;
    }

    void OnEnable()
    {
        FrontRooms3DGame.MapRunStarted += OnRunStarted;
        FrontRooms3DGame.FloorChanged += OnFloorChanged;
        FrontRooms3DGame.MapRunEnded += OnRunEnded;
    }

    void OnDisable()
    {
        FrontRooms3DGame.MapRunStarted -= OnRunStarted;
        FrontRooms3DGame.FloorChanged -= OnFloorChanged;
        FrontRooms3DGame.MapRunEnded -= OnRunEnded;
    }

    void OnRunStarted(FrontRoomsMapWorld world, FrontRoomsMapHunter relay)
    {
        Bind(world, relay);
    }

    void OnFloorChanged(FrontRoomsMapWorld world, FrontRoomsMapHunter relay, int floor)
    {
        Bind(world, relay);
    }

    void OnRunEnded()
    {
        Bind(null, null);
    }

    void Bind(FrontRoomsMapWorld world, FrontRoomsMapHunter relay)
    {
        map = world;
        hunter = relay;
        HasGoal = false;
        NewLeg("bound");
    }

    // A new leg: a new run or floor, the key taken, the goal planned again (D), or no goal at all.
    void NewLeg(string why)
    {
        Best = float.PositiveInfinity;
        progressBest = float.PositiveInfinity;
        Metres = float.PositiveInfinity;
        LostMetres = 0f;
        WalkedSinceProgress = 0f;
        GoalNear = false;
        lastSet = false;
        replanSent = false;
        SetStage(0, why);
    }

    // After the game moved the body (Update) and the cue driver refreshed the field.
    void LateUpdate()
    {
        Counting = false;
        if (map == null || map.Player == null) return;
        var driver = FrontRoomsWayCueDriver.Current;
        var way = driver != null ? driver.Way : null;
        if (way == null) return;
        GridCoord goal;
        bool isStation;
        if (!way.TryGetTarget(out goal, out isStation))
        {
            if (HasGoal)
            {
                HasGoal = false;
                NewLeg("no goal");
            }
            return;
        }
        if (!HasGoal || goal != Goal || isStation != GoalIsStation)
        {
            HasGoal = true;
            Goal = goal;
            GoalIsStation = isStation;
            NewLeg("new goal");
        }
        // The field must be built for this goal. TryGetTarget names a new goal the moment it switches (the floor key's take
        // sets it in the game's Update), while the field keeps the old route until the cue driver's next Refresh. Read then,
        // the old field poisoned the leg: at the station the old route says about 0 m, so Best was 0 and no new best could
        // ever come, and every metre walked counted (12-09: events-20261113-232636, "best 0 m" with the EXIT 38 m away).
        if (!way.HasTarget || way.Target != goal || way.TargetIsStation != isStation) return;

        var feet = map.Player.position;
        var cell = map.CellOf(feet);
        var metres = way.MetresAt(cell);
        Metres = metres;
        var gx = (float)(cell.x - goal.x);
        var gy = (float)(cell.y - goal.y);
        GoalStraightMetres = Mathf.Sqrt(gx * gx + gy * gy) * MapGrid.CellSize;
        GoalBuilt = map.IsBuilt(goal);

        var step = 0f;
        if (lastSet)
        {
            var dx = feet.x - lastFeet.x;
            var dz = feet.z - lastFeet.z;
            step = Mathf.Sqrt(dx * dx + dz * dz);
            if (step > TeleportMetres) step = 0f;
        }
        lastFeet = feet;
        lastSet = true;

        var reached = !float.IsPositiveInfinity(metres);
        GoalNear = reached && metres <= GoalNearMetres;
        if (reached)
        {
            if (float.IsPositiveInfinity(Best))
            {
                Best = metres;
                progressBest = metres;
            }
            else
            {
                // v2: a new best pays back CreditFactor times its gain, so a chance approach no longer restarts the count.
                if (metres < Best)
                {
                    LostMetres = Mathf.Max(0f, LostMetres - CreditFactor * (Best - metres));
                    Best = metres;
                }
                // v1's walk, for the lost sheet's cadence: 0 again on a route two cells shorter than its own best.
                if (metres <= progressBest - ProgressMetres)
                {
                    progressBest = metres;
                    WalkedSinceProgress = 0f;
                }
            }
            // Near the goal nothing counts and the stage holds (v1 dropped it to 0 here: 12-06, 13:50, a player who turned
            // away from the EXIT a room off lost the help and started over).
            if (GoalNear) WalkedSinceProgress = 0f;
        }

        Counting = reached && !GoalNear && Time.deltaTime > 0f && !FrontRoomsInspect.Active && !Threat();
        if (Counting)
        {
            LostMetres += step;
            WalkedSinceProgress += step;
        }
        var want = LostMetres >= Stage3Walked ? 3
            : LostMetres >= Stage2Walked ? 2
            : LostMetres >= Stage1Walked ? 1 : 0;
        if (want > Stage) SetStage(want, "walked without getting nearer");

        if (Stage >= 3 && !replanSent && !GoalBuilt && GoalStraightMetres > ReplanStraightMetres)
        {
            replanSent = true;
            Log("replan wanted");
            if (ReplanWanted != null) ReplanWanted();
        }
    }

    // The Relay warning or chasing: its own arrows show, and getting away comes first.
    bool Threat()
    {
        if (hunter == null) return false;
        var state = hunter.State;
        return hunter.WarnStage > 0 || state == HunterState.Chase || state == HunterState.BreakDoor;
    }

    void SetStage(int stage, string why)
    {
        if (stage == Stage) return;
        Stage = stage;
        Log("stage " + stage.ToString(CultureInfo.InvariantCulture) + " (" + why + ")");
        if (StageChanged != null) StageChanged(stage);
    }

    void Log(string what)
    {
        Debug.Log("[FR lost] " + what + " | route " + Metres1(Metres) + " m, best " + Metres1(Best) + " m, lost "
            + Metres1(LostMetres) + " m, walked " + Metres1(WalkedSinceProgress) + " m, straight " + Metres1(GoalStraightMetres) + " m, goal "
            + (HasGoal ? (GoalIsStation ? "station " : "EXIT ") + Goal.x.ToString(CultureInfo.InvariantCulture) + ","
                + Goal.y.ToString(CultureInfo.InvariantCulture) : "none"));
    }

    static string Metres1(float value)
    {
        return float.IsPositiveInfinity(value) ? "inf" : value.ToString("0.0", CultureInfo.InvariantCulture);
    }
}
