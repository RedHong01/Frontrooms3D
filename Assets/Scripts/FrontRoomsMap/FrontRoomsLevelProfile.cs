using FrontRooms.Map;
using UnityEngine;

/// <summary>
/// One level's tunable numbers as an asset (Assets/Levels/FrontRoomsLevel0.asset):
/// how the maze is generated, how it streams, and what it costs. The main
/// game, the map test scene, the debug window and the 100-seed check all read
/// the same asset, so a change here is what the next run plays.
/// The geometry it is built from is fixed by <see cref="ModuleUnits"/>.
/// Edits made during Play are kept (it is an asset). The running map takes the
/// light, shadow, streaming, shift, key and dressing numbers at once
/// (FrontRoomsMapWorld.ApplyLive) and the tier table on the next frame; the
/// generation numbers and the module list take effect on the next run.
/// </summary>
[CreateAssetMenu(menuName = "FrontRooms/Level profile", fileName = "FrontRoomsLevel")]
public sealed class FrontRoomsLevelProfile : ScriptableObject
{
    public const string DefaultPath = "Assets/Levels/FrontRoomsLevel0.asset";

    [Tooltip("Generation numbers: zone heights, maze, rooms, exits, Office share. Its seed is used by the test scene, the debug window and the 100-seed check; the game uses Run Seed.")]
    public MapSettings generation = new MapSettings();

    [Header("Run")]
    [Tooltip("0 picks a new maze every run. Any other value replays that maze.")]
    public int runSeed = 0;
    [Range(1, 3), Tooltip("Chunks kept built around the player in each direction. 2 = 5 x 5 chunks, 120 m across. Also sets the camera's far plane (radius x 24 m - 2 m).")]
    public int buildRadius = 2;
    [Range(1, 4), Tooltip("New chunks built per frame while streaming. The first build around the spawn is always complete.")]
    public int chunksPerFrame = 1;
    [Min(5f), Tooltip("A chunk the player has been away from for at least this long comes back with a shifted interior.")]
    public float shiftAfterSeconds = 30f;
    [Tooltip("Off: doors open without the zone key. Keys are still collected and shown.")]
    public bool doorsNeedKeys = false;

    [Header("Light budget")]
    [Min(4f), Tooltip("Fixture lights beyond this distance are switched off (they fade over the last 3 m).")]
    public float lightRadius = 16f;
    [Min(0f), Tooltip("Only lamps this close cast shadows (one lamp in three).")]
    public float shadowRadius = 9f;

    [Header("Room modules")]
    [Tooltip("Designer rooms (Assets/Levels/Modules) the generator may place into carved rooms they fit. The chance and tier are in Generation (Module Chance, Module Tier).")]
    public FrontRoomsRoomModule[] modules = new FrontRoomsRoomModule[0];

    [Header("Floor-1 start group (A26)")]
    [Tooltip("The station module (the Front Desk) floor 1's start group is built from, behind the start door. Never a random pick: it is not in Modules. Empty: today's start (the title's root search, the EXIT 14-18 cells away).")]
    public FrontRoomsRoomModule stationModule;
    [Tooltip("The reception gate (Red 2026-11-22; MAP_GENERATION.md, Reception gate): floor 1's first room keeps its two ways out, E1 and E2, as map doors on one lock, and the door key lies on the SECURITY counter (the stair key stays on its hook). USE with the door key unlocks both doors at once and the key stays in the lock; then walking in opens (body doors). The onboarding's 180 s fallback counts from that unlock. The start door is never touched. Off (or -receptionDoorsOff): today's arches. Floor 1 with a station only. Takes effect on the next run.")]
    public bool receptionDoors = false;
    [Tooltip("RG3: the door key refuses (READ THE EVACUATION PLAN) until the evacuation plan is read, as Reception Read says. Off (or -readGateOff, the tools' switch for bots): the door key takes at once and nothing is counted; the doors stay locked. Read only with Reception Doors on.")]
    public bool receptionReadGate = false;
    [Tooltip("D1 (Red 2026-11-22: the close-up, 5 s in all): CloseUp, the placard's close-up open 5 s in all (unscaled time, visits add up; where the close-up cannot open, the look counts instead, so the key always becomes takeable); Look, facing the placard within 2.4 m for 2 s.")]
    public ReceptionReadMode receptionRead = ReceptionReadMode.CloseUp;
    [Tooltip("D3 (Red 2026-11-22: once per launch): OncePerLaunch, the first run after the game starts needs the read and later runs in that launch keep the key free (a static flag, never PlayerPrefs); EveryRun, every run (playtest tools).")]
    public ReceptionReadRepeat receptionReadRepeat = ReceptionReadRepeat.OncePerLaunch;

    /// <summary>D1: what counts as reading the evacuation plan in floor 1's reception.</summary>
    public enum ReceptionReadMode { CloseUp, Look }
    /// <summary>D3: how often the reception's read is asked.</summary>
    public enum ReceptionReadRepeat { OncePerLaunch, EveryRun }

    [Header("Run! rooms (L7; R2, off in the PT4 snapshot)")]
    [Tooltip("Master switch, off by default. On: alarm corridors are planned in Standard zones first met at tier 2 or later and after the run's first send (never the arrival zone), at most one a floor from the run's deck, 7 cells for the run's first, then 9, 12 from tier 4, 14 at tier 5 where it fits (71 s.9 cards 1-3), with the Run finish, the rig's lamps, the alarm (RoomTriggered / RoomReset), the goal door (RN-F, F5, never locked) and no other trigger in the host zone or beyond the goal door. Off: today's map, byte for byte.")]
    public bool runRooms = false;
    [Tooltip("Red's call 2 (CR-6a): on, the goal door is a forced Door edge (the C22 way) into the room's own zone or a Low zone; off (CR-6b), a Run! room may only end on a Standard-to-Low border. Read only with Run! rooms on.")]
    public bool runGoalDoorForced = true;
    [Tooltip("Red's call 5: on, Run! rooms may open off Office zones too (the same B look); off, Level 0 zones only. Read only with Run! rooms on.")]
    public bool runInOffice = true;
    [Tooltip("71 s.9 card 5 (Red 11-03, decision 8c): the deck's Run door entrance (RN-F with the F5 lite on the entrance edge, the room arming 2.5 m in), from T3 after one plain Run! has been met. Off (rule 5b: until Red has walked SP7 in scene 4 and said so): that card plays as the tier's plain room (9 at tier 3, 12 at tier 4, 14 at tier 5). Read only with Run! rooms on.")]
    public bool runDoorEntrance = false;
    // 71 s.9 card 4 (Red 11-03, decision 4): the deck's receding end (9 -> 12 from T4 on B2 or deeper, 9 -> 14 at T5 on B3 or
    // deeper), arming at the 9 m frame. Never serialized, so no asset and no Inspector can turn it on: the map shuts the hidden
    // length for the Relay's graph only (FrontRoomsRunRooms.HeldShut), and the walk side (the hidden cells' colliders and walk
    // volume per seat, the blind panel in the L_max frame, the goal door on the head's DoorMount) waits for the visual line's
    // recede rig in main (W/apply/run_recede_head); then rule 5b (Red walks SP7 first). Off, that card plays as the tier's plain
    // room. Tools set FrontRoomsRunRules.recede (or RunCardForTools) themselves. A serialized switch again once the walk side is in.
    [System.NonSerialized] public bool runRecede = false;
    // 71 s.9 card 6 (Red 11-03, decision 2): the deck's Run! ramp (1:8, at most 24 m and 3.0 m down). Never serialized: the map
    // holds no per-cell floor levels and Apply builds no slope (research/level_space/40 s.11.7), so a ramp room would be flat.
    // Off, that card plays as the tier's plain room. A serialized switch again with the per-cell levels.
    [System.NonSerialized] public bool runRamps = false;
    [Header("Walkable stair (contract 60 v1.1; off until the visual line's shell lands)")]
    [Tooltip("The EXIT becomes a real stair down (MAP_GENERATION.md, Walkable stair): the exit area is 1 x 2 cells (X1 = N + (0, 1), X2 = N + (0, 2)), the next floor starts in the same two cells with its door on N, and the player walks the flights while the floor below is made (no freeze, no blackout on desktop). Needs a shell factory (FrontRoomsStairShellHost.Create, set by the visual line's stair package): without one, or off, every floor keeps C22's one-cell vestibule and the map is byte for byte as before. Takes effect on the next run.")]
    public bool walkableStair = false;
    [Header("Floor stations (BS1)")]
    [Tooltip("Station · Waiting, the found room of a floor below the first when it stands in a Level 0 zone (FrontRoomsFloorStation). Never a random pick. With this and Station Desk both empty every floor plays as it does today.")]
    public FrontRoomsRoomModule stationWaiting;
    [Tooltip("Station · Desk, the found room of a floor below the first when it stands in an Office zone (FrontRoomsFloorStation). Never a random pick. With this and Station Waiting both empty every floor plays as it does today.")]
    public FrontRoomsRoomModule stationDesk;
    [Header("Floor bands (Project 2; on in FrontRoomsLevel0 since 2026-11-12, Red: turn them on now)")]
    [Tooltip("R1-R3 (MAP_GENERATION.md, Floor bands): on floors 2+ whose station stands, each cell takes a band from the station planner's walks over the carved floor: Calm within ceil(L/4) walking cells of the arrival door, Pressure within ceil(L/3) of the EXIT's front cell N, Approach the 5 x 5 round N, Mid the rest (L = the walk from the door to N). Calm lamps Steady, one Pressure lamp in four Dim or Off (never a mode that blinks), the fork to the station Steady; no furniture pile in a room by the start or by N, at least 0.6 in a Pressure room. Off: today's map, byte for byte.")]
    public bool floorBands = false;
    [Tooltip("R4: the floor station tries rooms outside the arrival zone first, then rooms outside Pressure, each group in the planner's own order (the carve budget unchanged). Off: today's order.")]
    public bool floorBandStation = false;
    [Tooltip("R2's strength over Pressure, read only with Floor Bands on: Off none; Light one lamp in four Dim or Off (what landed first, 11-12); Medium one in two; Strong every lamp Dim, none Off (A97, 12-09: an older, dimmer wing, so dark lenses near the EXIT never read as the Relay's; Red's pick of Strong, 11-12, the default). Calm, the fork and the EXIT's 5 x 5 are the same at every strength, and none adds a lamp that blinks.")]
    public FloorBandStrength floorBandStrength = FloorBandStrength.Strong;

    [Header("The Relay warning's form (A97 W1-B, 50_lamp_territory.md §3.1; Red 2026-12-09 \"全部按推荐\")")]
    [Tooltip("Brownout (the default since 2026-12-11): each W1 burst is one sag of every live lamp of the player's room set, x0.30-0.40 for 1.0-1.5 s, all or none (audio only while the Relay stands in the set). Classic: the 2-3 dips that came before, for A/B captures. -warnClassic / -warnBrownout on the command line win in the Editor and a desktop player.")]
    public FrontRoomsWarnLamps.Form warnForm = FrontRoomsWarnLamps.Form.Brownout;

    [Header("The black and white round the Relay (A106; Red 2026-12-20 02:06, landed)")]
    [Tooltip("On: every lamp flickers by its own distance to the Relay (from 27 m of its way to it, out within 7.5 m) and none by itself, whole 3 m squares round it turn black and white through a strip of 1990 screen pixels, the arrows there point at it, and the screen ages into a black and white tube round a player who stands in it (Scripts/Rendering/WarnLook; its numbers: FrontRoomsWarnTuning). The W1 bursts then keep their sound and timing but dip no lamp. Off: the lamp warning and the lamps' own temperaments as before. -warnLookOff / -warnLookOn on the command line win in the Editor and a desktop player. Takes effect on the next run.")]
    public bool warnLook = true;

    [Header("The Relay's ground (A97 item 6, 50_lamp_territory.md 2.2-2.5; off until its look lands)")]
    [Tooltip("A97 item 6, 50_lamp_territory.md 2.2-2.5: the lamp circuits (4 x 4-cell blocks, a room of at most 16 cells, a Tall hall, the station) go fully dark where the Relay lingers (presence 3.0: about 3 s standing or 5 s of slow work), stay dark until its last presence + 45-90 s (at least 20 s after the drop), at most 6 a floor, and relight lamp by lamp; RelayLit holds in its own shed circuit within 16 m. Never the start area, X, the EXIT's 5 x 5, a pool or a Run! room. Off (the default) until the game visual line's shed look (item 7) and Lighting's captures land: then nothing sheds and play is as before. -territoryOn / -territoryOff on the command line win in the Editor and a desktop player.")]
    public bool territoryShed = false;

    [Header("The first lesson (A97 item 8, A99; 50_lamp_territory.md 4.2)")]
    [Tooltip("The learning window: from the run's first send until the start of its 2nd warning episode or 4 minutes, whichever comes first, once a run. Inside it the dry spell is 90 s (never longer than the tier's own), the quiet-player sweep's nearest waypoint stands at W 12-16 m (14-22 m after it) so it walks in stage 2, and no lock-on comes beyond 9 m (the spotting meter held under 0.9 unless the player is within 9 m; the almost scuff-and-turn still plays). On by default. Off: today's numbers throughout. -learningWindowOff / -learningWindowOn on the command line win in the Editor and a desktop player (off wins). The show stop (the run's first encounter shows its dark) needs the Relay's ground above and has no switch of its own.")]
    public bool learningWindow = true;

    [Header("Lost-player help (20_design.md sections 8, 9; Red 2026-11-12: C+D)")]
    [Tooltip("D, the way out comes to you (MAP_GENERATION.md, Lost-player help): when the lost watch says the player is very lost (600 m walked without getting nearer, the goal over 90 m away and not built), floors 2+ plan the goal again round them: the station with its key before the floor key (the EXIT with X too when X's chunks are long gone), only the EXIT after it. Nothing in view changes: every old and new piece lies in chunks not built and left at least 30 s ago, the new ones at least 3 chunk rings away, in a direction seeded by the floor, never the player's heading; the new goal at least 30 m nearer by walk. The floor bands go off for the rest of a re-planned floor. Floor 1 never re-plans. Off: today's game, byte for byte. Takes effect on the next run.")]
    public bool lostReplan = false;
    [Tooltip("C, an evacuation plan of where you are (MAP_GENERATION.md, Lost-player help): when the lost watch reaches stage 2 (360 m walked without getting nearer), a live EGRESS plan of the place (the visual line's FrontRoomsEgressSheet) hangs on a plain wall of the room the player is heading into, facing the way in, with the calm route to the station or the EXIT; hung and moved only out of sight, it stays once seen within 6 m; one more after each further 360 m. Never during the Relay's warning, chase or door break. Off: today's game, byte for byte. Takes effect on the next run.")]
    public bool lostSheet = false;

    [Header("Difficulty tiers (DP08 proposal)")]
    [Tooltip("The run's tier rises every Cells Per Tier unique cells the player stands in (C04: 150, so tier 5 at 600). Each row scales the Relay's tuning (on the FrontRooms 3D object) and sets the lamp odds and module tier of chunks generated at that tier. Edits apply at once, also during Play.")]
    public FrontRoomsTierRules tiers = new FrontRoomsTierRules();

    [Header("Dressing")]
    [Tooltip("Furnish Office-zone rooms with FrontRoomsOfficeKit when it exists.")]
    public bool dressOffices = true;
    [Range(0f, 1f), Tooltip("Chance that a hall of at least 4 x 4 cells gets a FrontRoomsFurniturePile (at least 0.6 in tall zones).")]
    public float pileChance = .35f;
    [Tooltip("Level transitions: a Frame on every Office | Level 0 border (casing, portal, steel frame or base; the Office owns it) and Renovation on a share of the crossings. Off: the map builds as before (B0 stays). Chunks built from now on.")]
    public bool transitions = true;
    [Range(0f, 1f), Tooltip("Share of Office | Level 0 crossings under renovation (Red 2026-10-21: about 3 in 10), drawn per crossing from the run seed. Chunks built from now on.")]
    public float renovationShare = .30f;

    [Header("Relay v2 content (off until its look lands)")]
    [Tooltip("C12, the quiet sash pry: a latch on each plain window's meeting rail (hold E 4 s, an 8 m noise, the window open for good) and the Relay's 0.6 s frame step over a broken or pried window. Off: windows are as they were. Takes effect on the next run. Stays off until the latch's look lands.")]
    public bool sashPry = false;
    [Tooltip("C13 and the Relay v2 level rules (V7a): foiled windows (foil tape and a sash contact: a pane break or a sash pry trips the device, which calls the Relay to it) in the trigger budget it shares with Run! rooms, at least min(2, count) plain windows per Tall zone and 1 per Tall border, and auto Relay entries (at least 2 per zone, 10 cells apart, at dead ends and corridor ends). Off: today's map and game. Takes effect on the next run. Stays off until the foil's look lands.")]
    public bool foil = false;
    [Tooltip("C16 (V7b): alarm push-bar doors, picked from zone-border doors in the trigger budget shared with Run! rooms and foil (never the only crossing of a border, never the EXIT or a stairwell door, the station's strip or walk, the first zone or within 15 cells of the start door). Any opening from either side trips the device, which calls the Relay to it; the Relay's own opening never does. Off: today's map and game. Takes effect on the next run. Stays off until the door's look lands.")]
    public bool alarmDoor = false;
    [Tooltip("Body-only doors. Off until the combined checks and both body-door robot rounds pass; requires Relay v2. No USE open/shut; unlock leaves a 10 degree crack.")]
    public bool bodyDoors = false;
    // Structures scene (RULES 5b, scene 4; s67_pool): the pool family's switch, off. Never serialized, so no asset changes a
    // byte and the Inspector does not show it; only the structures scene's own profile copy turns it on (FrontRoomsStructures),
    // and only a map built on that copy holds a pool plan (FrontRoomsMapWorld.SetPool). It becomes a serialized switch the day
    // Red puts the pool in the game.
    [System.NonSerialized] public bool poolFamily = false;

    static FrontRoomsLevelProfile fallback;

    /// <summary>The code defaults, for when no asset is assigned. Never saved.</summary>
    public static FrontRoomsLevelProfile Default
    {
        get
        {
            if (fallback == null)
            {
                fallback = CreateInstance<FrontRoomsLevelProfile>();
                fallback.name = "FrontRoomsLevel (defaults)";
                fallback.hideFlags = HideFlags.DontSave;
            }
            return fallback;
        }
    }

    /// <summary>A copy of the generation numbers with the given seed; the asset itself is never changed.</summary>
    public MapSettings Generation(int seed)
    {
        var copy = (generation ?? new MapSettings()).Clone();
        copy.seed = seed;
        return copy;
    }

    /// <summary>The modules' data, in a stable order (by asset name), for the generator. Never the assets' own data objects.</summary>
    public System.Collections.Generic.List<RoomModuleData> ModuleData()
    {
        // Each asset once (a duplicate would double its weight); ties in name keep the list's order.
        var seen = new System.Collections.Generic.HashSet<FrontRoomsRoomModule>();
        var list = new System.Collections.Generic.List<(string, RoomModuleData)>();
        if (modules != null)
            foreach (var m in modules)
                if (m != null && m.data != null && seen.Add(m)) list.Add((m.name, m.data.Clone()));
        var order = new System.Collections.Generic.List<(string, RoomModuleData)>(list);
        list.Sort((a, b) => { var c = string.CompareOrdinal(a.Item1, b.Item1); return c != 0 ? c : order.IndexOf(a).CompareTo(order.IndexOf(b)); });
        var result = new System.Collections.Generic.List<RoomModuleData>();
        foreach (var (_, d) in list) result.Add(d);
        return result;
    }

    /// <summary>
    /// Run! (L7): the planner's rules from the switches and the tier table's trigger budget (zonesPerDevice per tier), or null
    /// while runRooms is off (the map then holds no FrontRoomsRunRooms: today's game).
    /// </summary>
    public FrontRoomsRunRules RunRules() => RunRules(runRooms);

    /// <summary>The rules with the master switch given (tools: -autopilotRunRooms turns them on for one run); null when off.</summary>
    public FrontRoomsRunRules RunRules(bool on)
    {
        if (!on) return null;
        var t = tiers ?? new FrontRoomsTierRules();
        t.Normalize();
        var budget = new float[t.v2.Length];
        for (var i = 0; i < budget.Length; i++) budget[i] = t.v2[i].zonesPerDevice;
        return new FrontRoomsRunRules
        {
            goalDoorForced = runGoalDoorForced, office = runInOffice, zonesPerDevice = budget,
            // The Run! rethink (71 s.9): lengths by depth and one Run! a floor from the deck (deck, calm: the rules' defaults);
            // its twists each behind their own switch, off.
            doorEntrance = runDoorEntrance, recede = runRecede, ramps = runRamps,
        };
    }

    /// <summary>
    /// C13 (V7a): the foil planner's rules with the tier table's trigger budget (zonesPerDevice per tier, the same table Run!
    /// rooms read: one budget), or null while foil is off (the map then holds no FrontRoomsFoil: today's game).
    /// </summary>
    public FrontRoomsFoilRules FoilRules() => FoilRules(foil);

    /// <summary>The rules with the switch given (tools turn them on for one run or one check); null when off.</summary>
    public FrontRoomsFoilRules FoilRules(bool on)
    {
        if (!on) return null;
        var t = tiers ?? new FrontRoomsTierRules();
        t.Normalize();
        var budget = new float[t.v2.Length];
        for (var i = 0; i < budget.Length; i++) budget[i] = t.v2[i].zonesPerDevice;
        return new FrontRoomsFoilRules { zonesPerDevice = budget };
    }

    /// <summary>
    /// C16 (V7b): the alarm-door planner's rules with the tier table's trigger budget (the same zonesPerDevice Run! rooms and
    /// foil read: one budget), or null while alarmDoor is off (the map then holds no FrontRoomsAlarmDoors: today's game).
    /// </summary>
    public FrontRoomsAlarmDoorRules AlarmDoorRules() => AlarmDoorRules(alarmDoor);

    /// <summary>The rules with the switch given (tools turn them on for one run or one check); null when off.</summary>
    public FrontRoomsAlarmDoorRules AlarmDoorRules(bool on)
    {
        if (!on) return null;
        var t = tiers ?? new FrontRoomsTierRules();
        t.Normalize();
        var budget = new float[t.v2.Length];
        for (var i = 0; i < budget.Length; i++) budget[i] = t.v2[i].zonesPerDevice;
        return new FrontRoomsAlarmDoorRules { zonesPerDevice = budget };
    }

    /// <summary>A copy of the station module's data (A26), or null when the profile has none. Never the asset's own data object.</summary>
    public RoomModuleData StationData() => stationModule != null && stationModule.data != null ? stationModule.data.Clone() : null;

    /// <summary>A copy of a floor station module's data (BS1), Station · Waiting for a Level 0 zone or Station · Desk for an Office one, or null when the profile has none.</summary>
    public RoomModuleData FloorStationData(FrontRooms.Map.ZoneTheme theme)
    {
        var module = theme == FrontRooms.Map.ZoneTheme.Office ? stationDesk : stationWaiting;
        return module != null && module.data != null ? module.data.Clone() : null;
    }

    /// <summary>Raised when the asset is edited (also during Play): a running map applies the numbers it can take live (FrontRoomsMapWorld.ApplyLive).</summary>
    public static event System.Action<FrontRoomsLevelProfile> Changed;

    void OnValidate()
    {
        if (generation == null) generation = new MapSettings();
        shadowRadius = Mathf.Min(shadowRadius, lightRadius);
        if (tiers == null) tiers = new FrontRoomsTierRules();
        tiers.Normalize();
        Changed?.Invoke(this);
    }
}

/// <summary>One difficulty tier: multipliers on the Relay's base tuning, and the Auto lamp odds of chunks generated at this tier.</summary>
[System.Serializable]
public sealed class FrontRoomsTier
{
    [Min(.1f), Tooltip("Chase speed, times the base (4.2 m/s).")]
    public float chaseSpeed = 1f;
    [Min(.1f), Tooltip("Hearing, times the base (1.4).")]
    public float hearing = 1f;
    [Min(.05f), Tooltip("Door break time, times the base (2.5 s). Blows land every 0.5 s, so 2.5 s is 5 blows, 1.3 s is 3.")]
    public float breakDoor = 1f;
    [Min(.1f), Tooltip("Search: the listening pause at each spot and the give-up time, times the base.")]
    public float search = 1f;
    [Header("Auto lamps (the rest are dim; stutter is capped at 0.20 and failing at 0.12, the excess goes to steady)")]
    [Range(0f, 1f)] public float lampSteady = .62f;
    [Range(0f, 1f)] public float lampStutter = .20f;
    [Range(0f, 1f)] public float lampFailing = .10f;
    [Range(0f, 1f)] public float lampDead = .05f;

    /// <summary>
    /// The lamp odds' ceilings at every tier (RELAY 12; V1, 系统设计 P6 2026-10-29): stutter at most 20 %, failing at
    /// most 12 %, the excess going to steady. Applied where the odds are read (Steady..Dim, LampMode), so a profile
    /// asset saved with the old rows is capped too; the serialized numbers are left as they are.
    /// </summary>
    public const float MaxStutter = .20f, MaxFailing = .12f;

    /// <summary>The Auto lamp odds as rolled: steady takes what the caps leave over.</summary>
    public float Steady => lampSteady + Mathf.Max(0f, lampStutter - MaxStutter) + Mathf.Max(0f, lampFailing - MaxFailing);
    public float Stutter => Mathf.Min(lampStutter, MaxStutter);
    public float Failing => Mathf.Min(lampFailing, MaxFailing);
    public float Dead => lampDead;
    /// <summary>The rest of the roll (the caps never change it).</summary>
    public float Dim => Mathf.Max(0f, 1f - Steady - Stutter - Failing - Dead);

    public FrontRoomsTier() { }

    public FrontRoomsTier(float chase, float hear, float breakDoor, float search, float steady, float stutter, float failing, float dead)
    {
        chaseSpeed = chase; hearing = hear; this.breakDoor = breakDoor; this.search = search;
        lampSteady = steady; lampStutter = stutter; lampFailing = failing; lampDead = dead;
    }

    /// <summary>Scale a copy of the base tuning (never the base itself).</summary>
    public void ApplyTo(FrontRoomsHunterTuning t)
    {
        t.chaseSpeed *= chaseSpeed;
        t.hearing *= hearing;
        t.breakDoorSeconds *= breakDoor;
        t.searchLookSeconds *= search;
        t.searchMaxSeconds *= search;
    }

    /// <summary>An Auto lamp's mode from a roll in [0, 1): 0 steady, 1 stutter, 2 failing, 3 dead, 4 dim (FrontRoomsMapWorld fixtures), at the capped odds.</summary>
    public int LampMode(float roll)
    {
        float a = Steady, b = a + Stutter, c = b + Failing, d = c + Dead;
        return roll < a ? 0 : roll < b ? 1 : roll < c ? 2 : roll < d ? 3 : 4;
    }
}

/// <summary>
/// One tier's Relay v2 numbers (RELAY_PURSUIT_REDESIGN sections 4-8, 11, 12), as absolute values, not multipliers.
/// Data only: read only under FRONTROOMS_RELAY_V2. v1 reads FrontRoomsTier (ApplyTo) alone, and ApplyTo reads
/// none of these. Every number is a starting point for playtest (SP); the fixed ones (lock-on hold, lose
/// threshold, sight ranges, W bands) are not per tier and are not here.
/// </summary>
[System.Serializable]
public sealed class FrontRoomsTierV2
{
    [Header("Director (RELAY 4, 6)")]
    [Tooltip("Attention that calls the Relay (0-100).")]
    public float callThreshold = 60f;
    [Tooltip("Attention lost per second, 3 s after the last gain.")]
    public float attentionDecay = 3f;
    [Tooltip("Pressure that ends an encounter (SUSTAIN, then FADE).")]
    public float peakThreshold = 100f;
    [Tooltip("Seconds on the map before FADE; the hard end is 15 s later.")]
    public float onMapCap = 75f;
    [Tooltip("Re-dispatches (handoffs, on-map device calls) per encounter.")]
    public int redispatchBudget = 1;
    [Tooltip("Lock-ons per encounter (chases of 5 s or more) before FADE.")]
    public int lockOnCap = 2;
    [Tooltip("Seconds one chase may last before FADE (a logged backstop).")]
    public float chaseCap = 25f;
    [Tooltip("RELAX after an Away (half after an unbuilt-cell Away).")]
    public float relaxSeconds = 70f;
    [Tooltip("BUILD-UP seconds with no call before the quiet-player sweep.")]
    public float drySpellSeconds = 150f;
    [Tooltip("How long a sweep patrols.")]
    public float sweepSeconds = 40f;
    [Header("Hunter (RELAY 5, 7, 8, 11)")]
    [Tooltip("Arrive: seconds from placement to the step-in.")]
    public float arriveDelay = 3f;
    [Tooltip("Spotting time multiplier (the meter fills in (0.30 + 0.04 d) x this).")]
    public float spotMul = 1f;
    [Tooltip("Hearing multiplier on the v2 loudness (base 1.0).")]
    public float hearing = 1f;
    [Tooltip("Chase speed, m/s (v2.0 caps it at 4.4).")]
    public float chaseSpeed = 4.2f;
    [Tooltip("Seconds to break a door (blows every 0.5 s).")]
    public float breakDoorSeconds = 2.5f;
    [Tooltip("The full search's give-up time, seconds.")]
    public float searchSeconds = 15f;
    [Tooltip("Spots in the full search.")]
    public int searchSpots = 3;
    [Tooltip("Patrol after the give-up beat (0: none), seconds.")]
    public float patrolSeconds = 0f;
    [Header("Level (RELAY 6, 12)")]
    [Tooltip("Trigger budget: one device per this many zones generated at the tier.")]
    public float zonesPerDevice = 3f;
}

/// <summary>
/// When the run's tier rises, and what each tier does (DP08: 5 tiers). C04 a + b (Red, 2026-10-21; V1, 系统设计 P1
/// 2026-10-29): the tier rises every 150 unique cells stood in, and nothing else raises it (no stall rise).
/// </summary>
[System.Serializable]
public sealed class FrontRoomsTierRules
{
    /// <summary>C04's step: 150 unique cells per tier (RELAY 12), so T5 comes at 600.</summary>
    public const int DefaultCellsPerTier = 150;

    [Min(1), Tooltip("Unique cells stood in per tier (C04): cells 0-149 are tier 1, 150 tier 2, 600 tier 5. Counted out of the title's rooms, the stairwells and floor 1's station; each floor's cells are its own. The tier never falls, and catches never count.")]
    public int cellsPerTier = DefaultCellsPerTier;
    // C04 (V1): nothing reads these any more (the zone step and the 120 s stall rise are gone). Kept, hidden,
    // because the profile assets carry them.
    [HideInInspector] public int zonesPerTier = 4;
    [HideInInspector] public float stallSeconds = 120f;
    [Tooltip("Tier 1 first. Tier 1 is today's game: the base tuning and lamp odds.")]
    public FrontRoomsTier[] tiers = Defaults();
    [Tooltip("Relay v2's rows (RELAY_PURSUIT_REDESIGN sections 4-12), tier 1 first. Inert until FRONTROOMS_RELAY_V2: today's game reads only the rows above.")]
    public FrontRoomsTierV2[] v2 = DefaultsV2();

    // The v2 columns as the spec's tables give them, tier 1 to 5 (SP).
    static readonly float[] V2Call = { 60f, 56f, 52f, 48f, 45f };
    static readonly float[] V2Decay = { 3f, 2.75f, 2.5f, 2.25f, 2f };
    static readonly float[] V2Peak = { 100f, 105f, 110f, 115f, 120f };
    static readonly float[] V2OnMapCap = { 75f, 80f, 90f, 100f, 110f };
    static readonly int[] V2Redispatch = { 1, 1, 2, 2, 3 };
    static readonly int[] V2LockOnCap = { 2, 2, 2, 3, 3 };
    static readonly float[] V2ChaseCap = { 25f, 27f, 30f, 32f, 35f };
    // Encounter pace (Red 2026-12-21, after Brian's Alpha grade and the Dec 20 playtests: meet the Relay sooner and more often):
    // RELAX 100/90/80/70/60 -> 70/60/55/50/45 s, the dry spell before a quiet player's sweep 240/210/180/160/140 -> 150/135/120/105/90 s.
    static readonly float[] V2Relax = { 70f, 60f, 55f, 50f, 45f };
    static readonly float[] V2DrySpell = { 150f, 135f, 120f, 105f, 90f };
    static readonly float[] V2Sweep = { 40f, 45f, 50f, 55f, 60f };
    static readonly float[] V2ArriveDelay = { 3f, 2.75f, 2.5f, 2.25f, 2f };
    static readonly float[] V2SpotMul = { 1f, .95f, .9f, .85f, .8f };
    static readonly float[] V2Hearing = { 1f, 1.07f, 1.14f, 1.21f, 1.3f };
    static readonly float[] V2Chase = { 4.2f, 4.3f, 4.4f, 4.4f, 4.4f };
    static readonly float[] V2Break = { 2.5f, 2.3f, 2.1f, 1.9f, 1.9f };
    static readonly float[] V2Search = { 15f, 15f, 16f, 17f, 18f };
    static readonly int[] V2SearchSpots = { 3, 3, 3, 4, 4 };
    static readonly float[] V2Patrol = { 0f, 0f, 15f, 25f, 35f };
    static readonly float[] V2ZonesPerDevice = { 3f, 2.5f, 2f, 1.75f, 1.5f };

    /// <summary>Relay v2's five rows (T1-T5) with the spec's numbers.</summary>
    public static FrontRoomsTierV2[] DefaultsV2()
    {
        var rows = new FrontRoomsTierV2[V2Call.Length];
        for (var i = 0; i < rows.Length; i++)
            rows[i] = new FrontRoomsTierV2
            {
                callThreshold = V2Call[i], attentionDecay = V2Decay[i], peakThreshold = V2Peak[i], onMapCap = V2OnMapCap[i],
                redispatchBudget = V2Redispatch[i], lockOnCap = V2LockOnCap[i], chaseCap = V2ChaseCap[i], relaxSeconds = V2Relax[i],
                drySpellSeconds = V2DrySpell[i], sweepSeconds = V2Sweep[i], arriveDelay = V2ArriveDelay[i], spotMul = V2SpotMul[i],
                hearing = V2Hearing[i], chaseSpeed = V2Chase[i], breakDoorSeconds = V2Break[i], searchSeconds = V2Search[i],
                searchSpots = V2SearchSpots[i], patrolSeconds = V2Patrol[i], zonesPerDevice = V2ZonesPerDevice[i],
            };
        return rows;
    }

    /// <summary>Relay v2's row for tier n (1-based), clamped to its table. Read only under FRONTROOMS_RELAY_V2.</summary>
    public FrontRoomsTierV2 V2At(int tier)
    {
        Normalize();
        return v2[Mathf.Clamp(tier, 1, v2.Length) - 1];
    }

    /// <summary>
    /// The director's per-tier rows (RELAY 4, 6) from the v2 table, in the policy's layout (index 0 unused, tiers
    /// from 1), so the tier table stays the one place a tier's number lives. The other director numbers are
    /// FrontRoomsRelayDirectorRules' own defaults.
    /// </summary>
    public FrontRoomsRelayDirectorRules DirectorRules()
    {
        Normalize();
        var n = v2.Length + 1;
        var r = new FrontRoomsRelayDirectorRules
        {
            callThreshold = new float[n], attentionDecay = new float[n], peakThreshold = new float[n], onMapCap = new float[n],
            redispatchBudget = new int[n], lockOnCap = new int[n], chaseCap = new float[n], relaxSeconds = new float[n],
            drySpellSeconds = new float[n],
        };
        for (var t = 1; t < n; t++)
        {
            var row = v2[t - 1];
            r.callThreshold[t] = row.callThreshold;
            r.attentionDecay[t] = row.attentionDecay;
            r.peakThreshold[t] = row.peakThreshold;
            r.onMapCap[t] = row.onMapCap;
            r.redispatchBudget[t] = row.redispatchBudget;
            r.lockOnCap[t] = row.lockOnCap;
            r.chaseCap[t] = row.chaseCap;
            r.relaxSeconds[t] = row.relaxSeconds;
            r.drySpellSeconds[t] = row.drySpellSeconds;
        }
        return r;
    }

    // The lamp odds (steady/stutter/failing/dead; dim the rest) are A97's thinned rows (50_lamp_territory.md §3.2, Red 12-09):
    // the non-steady share 16/20/25/30/36 % at T1-T5 (it was 38-49 %), so the deeper tiers still decay more and a dark or
    // stuttering lamp stays rare enough to mean something. Before: the capped V1 rows .62/.20/.10/.05 ... .51/.20/.12/.12.
    public static FrontRoomsTier[] Defaults() => new[]
    {
        new FrontRoomsTier(1f, 1f, 1f, 1f, .84f, .05f, .04f, .03f),
        new FrontRoomsTier(1.07f, 1.15f, .88f, 1.15f, .80f, .06f, .05f, .04f),
        new FrontRoomsTier(1.14f, 1.3f, .76f, 1.3f, .75f, .08f, .06f, .06f),
        new FrontRoomsTier(1.21f, 1.45f, .64f, 1.45f, .70f, .10f, .08f, .07f),
        new FrontRoomsTier(1.29f, 1.6f, .52f, 1.6f, .64f, .12f, .10f, .09f),
    };

    public int MaxTier => tiers == null || tiers.Length == 0 ? 1 : tiers.Length;

    /// <summary>Tier n (1-based), clamped to the table.</summary>
    public FrontRoomsTier At(int tier)
    {
        Normalize();
        return tiers[Mathf.Clamp(tier, 1, tiers.Length) - 1];
    }

    /// <summary>
    /// C04 a: the tier the unique-cell count gives, 1 + cells / Cells Per Tier, capped at the table: cells 0-149 are
    /// tier 1, 150 tier 2, 599 tier 4, 600 tier 5. A Cells Per Tier under 1 (a profile saved before the field) reads 150.
    /// </summary>
    public int TierForCells(int cells) => Mathf.Clamp(1 + Mathf.Max(0, cells) / (cellsPerTier < 1 ? DefaultCellsPerTier : cellsPerTier), 1, MaxTier);

    /// <summary>The old zone step (1 for the first Zones Per Tier zones). Nothing reads it since C04 (V1).</summary>
    [System.Obsolete("C04 (V1, 2026-10-29): the tier counts unique cells; use TierForCells.")]
    public int TierForZones(int zones) => Mathf.Clamp(1 + Mathf.Max(0, zones - 1) / Mathf.Max(1, zonesPerTier), 1, MaxTier);

    public void Normalize()
    {
        if (tiers == null || tiers.Length == 0) tiers = Defaults();
        for (var i = 0; i < tiers.Length; i++) if (tiers[i] == null) tiers[i] = new FrontRoomsTier();
        // A profile saved before cellsPerTier existed may come back with 0: it takes C04's 150.
        if (cellsPerTier < 1) cellsPerTier = DefaultCellsPerTier;
        zonesPerTier = Mathf.Max(1, zonesPerTier);
        stallSeconds = Mathf.Max(10f, stallSeconds);
        // v2's rows (inert until FRONTROOMS_RELAY_V2): a profile saved before they existed gets the spec's.
        if (v2 == null || v2.Length == 0) v2 = DefaultsV2();
        for (var i = 0; i < v2.Length; i++) if (v2[i] == null) v2[i] = new FrontRoomsTierV2();
    }
}
