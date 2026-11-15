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
/// the frontier rule for a goal that is far or not built): Left 4 Dead's flow distance, turned round. A new best is the
/// route ProgressMetres shorter than the best so far; the metres the body walks without one raise the stage (1, 2, 3).
/// Within a leg the stage only rises; it goes back to 0 when the goal is near (GoalNearMetres by route) or a new leg begins
/// (a new run or floor, the key taken, the goal planned again). The walk counts only while playing with no close-up and
/// with the Relay neither warning nor chasing (its own arrows show then, and getting away comes first).
///
/// The help belongs to the consumers. C: an evacuation plan on a wall of the room the player enters next (StageChanged to 2;
/// the graphic, game visual and level design lines). D: the goal planned again round a player who is very lost and far from
/// it (ReplanWanted; the level design line). Until they listen, the watch only logs each change ("[FR lost]"). The same rules
/// on desktop, iPhone, iPad and WebGL (the route field runs everywhere). No allocation per frame; ASCII; no tuples.
/// </summary>
[AddComponentMenu("")]
[DisallowMultipleComponent]
public sealed class FrontRoomsLostWatch : MonoBehaviour
{
    // ---------- values (20_design.md section 6; the Week 12 playtest's logs tune them) ----------

    /// <summary>A new best: the route at least this much shorter than the best so far (two cells).</summary>
    public const float ProgressMetres = 6f;
    /// <summary>Metres walked without a new best for stage 1: about 56 s at the walk's 3.2 m/s.</summary>
    public const float Stage1Walked = 180f;
    /// <summary>Stage 2, about 1 min 53 s of walking: C's evacuation plan.</summary>
    public const float Stage2Walked = 360f;
    /// <summary>Stage 3, about 3 min 8 s of walking: D may plan the goal again (ReplanWanted).</summary>
    public const float Stage3Walked = 600f;
    /// <summary>Within this route distance of the goal the help ends (four cells): it is in sight or a room away.</summary>
    public const float GoalNearMetres = 12f;
    /// <summary>D only farther than this from the goal in a straight line, with the goal's chunk not built (the 5 x 5 chunks
    /// kept round the player reach about 60 m), so nobody sees the old goal go.</summary>
    public const float ReplanStraightMetres = 90f;

    // A frame's move longer than this is a teleport (a floor change, a tool), never a walk.
    const float TeleportMetres = 1.5f;

    // ---------- what consumers read ----------

    /// <summary>The watch of the running game (made after the first scene loads; it survives scene loads), or null.</summary>
    public static FrontRoomsLostWatch Current { get; private set; }

    /// <summary>The stage changed: 0 not lost (a new leg, or the goal near), 1 to 3 lost for longer.</summary>
    public static event Action<int> StageChanged;

    /// <summary>D's moment, at most once per leg: stage 3, farther than ReplanStraightMetres from the goal in a straight line,
    /// and the goal's chunk not built.</summary>
    public static event Action ReplanWanted;

    /// <summary>0 not lost; 1, 2, 3 lost for Stage1Walked, Stage2Walked, Stage3Walked metres without a new best.</summary>
    public int Stage { get; private set; }
    /// <summary>The route field's metres from the player's cell to the goal now; +inf where the field does not reach.</summary>
    public float Metres { get; private set; } = float.PositiveInfinity;
    /// <summary>The least Metres of this leg.</summary>
    public float Best { get; private set; } = float.PositiveInfinity;
    /// <summary>Metres the body walked since the leg's last new best, counted only while Counting.</summary>
    public float WalkedSinceProgress { get; private set; }
    /// <summary>The leg's goal: the station TV's cell, or N in front of the EXIT.</summary>
    public bool HasGoal { get; private set; }
    public GridCoord Goal { get; private set; }
    public bool GoalIsStation { get; private set; }
    /// <summary>Straight metres from the player's cell to the goal's.</summary>
    public float GoalStraightMetres { get; private set; } = float.PositiveInfinity;
    /// <summary>The goal's chunk is built (within the chunks kept round the player).</summary>
    public bool GoalBuilt { get; private set; }
    /// <summary>This frame's walk counted: playing, no close-up, no Relay warning or chase, the field reaching the player.</summary>
    public bool Counting { get; private set; }

    FrontRoomsMapWorld map;
    FrontRoomsMapHunter hunter;
    Vector3 lastFeet;
    bool lastSet, replanSent;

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
        Metres = float.PositiveInfinity;
        WalkedSinceProgress = 0f;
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
        if (reached)
        {
            if (float.IsPositiveInfinity(Best))
                Best = metres;
            else if (metres <= Best - ProgressMetres)
            {
                Best = metres;
                WalkedSinceProgress = 0f;
            }
            if (metres <= GoalNearMetres)
            {
                WalkedSinceProgress = 0f;
                SetStage(0, "goal near");
                return;
            }
        }

        Counting = reached && Time.deltaTime > 0f && !FrontRoomsInspect.Active && !Threat();
        if (Counting) WalkedSinceProgress += step;
        var want = WalkedSinceProgress >= Stage3Walked ? 3
            : WalkedSinceProgress >= Stage2Walked ? 2
            : WalkedSinceProgress >= Stage1Walked ? 1 : 0;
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
        Debug.Log("[FR lost] " + what + " | route " + Metres1(Metres) + " m, best " + Metres1(Best) + " m, walked "
            + Metres1(WalkedSinceProgress) + " m, straight " + Metres1(GoalStraightMetres) + " m, goal "
            + (HasGoal ? (GoalIsStation ? "station " : "EXIT ") + Goal.x.ToString(CultureInfo.InvariantCulture) + ","
                + Goal.y.ToString(CultureInfo.InvariantCulture) : "none"));
    }

    static string Metres1(float value)
    {
        return float.IsPositiveInfinity(value) ? "inf" : value.ToString("0.0", CultureInfo.InvariantCulture);
    }
}
