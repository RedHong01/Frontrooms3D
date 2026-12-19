using System;
using System.Collections.Generic;
using FrontRooms.Map;
using UnityEngine;

/// <summary>
/// A97 item 6, the Relay's ground (research/relay_pursuit/50_lamp_territory.md 2.2-2.7 and 2.9; RELAY_PURSUIT_REDESIGN.md 9.7):
/// where the Relay lingers, its lamp circuit (FrontRoomsLampCircuits) goes fully dark, and it stays dark for a minute or two
/// after it has gone. A sibling of FrontRoomsWarnLamps: one instance per map, ticked by the game right after the warning's lamps,
/// built on the map's lamp overrides (LampFx.Shed: multiplier 0, held until removed), never on SetLampMode (the phone's dark-room
/// look reads modes, so a shed never reaches it).
/// - Presence (2.3): while the Relay is on the map the circuit under its feet gains p, 1.0 / s standing (its smoothed flat speed
///   under 0.3 m/s), 0.6 / s at slow work (up to 2.2 m/s), nothing faster; every other circuit decays 0.1 / s (every circuit
///   while it is off the map). The speed is the Relay's flat position change smoothed over about 0.25 s, started again at 0 when
///   it comes on the map, so an arrival is no step. p never goes past 3.0.
/// - The shed (2.3, 2.5): once, when p reaches 3.0. Cells that never shed: the start area, X and pools (IsReserved), the EXIT's
///   5 x 5 (InExitApproach), a Run! room (RunRoomAt: armed or tripped). A room or the station holding any of them never sheds; a
///   block sheds its other cells. Coarse (2.7, "never a cell"; 2.9, fragments under 4 merge): what goes dark is 4 cells or more,
///   so a block left with 1-3 cells it may shed, or a circuit of 1-3 cells that found no neighbour of its zone to join, never
///   sheds. Each cell that goes dark takes a Shed override 0-0.15 s after the decision (its cell hash), so
///   every lamp of it (LampModeOf not Off) drops to 0 over 0.25 s (Reduce flashing: the layer's 0.5 s), no flicker first; a cell
///   with no lamp takes one too, so FrontRoomsMapWorld.IsShed answers for the whole dark part. At most 6 a floor: a seventh first
///   relights early the one dropped earliest that the Relay is not in and has not touched for 20 s; with none it waits (p held
///   at 3.0 while the Relay keeps it there).
/// - The hold (2.5): dark until max(last presence + U(45, 90) s, the drop + 20 s), U drawn per circuit and shed from the floor
///   seed, and only while the Relay is not in it. The Away moment (on the map, then not): a relight due within 3 s of it moves to
///   3-5 s after it (RESTORE stays audio only).
/// - The relight (2.5): each override removed 0-1.2 s after the start (its cell hash), every lamp ramping back over 0.8 s (1.0 s
///   under Reduce flashing, read as each override is removed, so a switch made while the circuit is dark counts); p back to 0,
///   so the circuit needs the full 3.0 again.
/// - Lifecycle: Reset (the game's ChangeFloor, before NextFloor) removes every override and forgets everything, the partition
///   too (a new cache does the same on the next tick); a revisit shift (FrontRoomsMapWorld.ChunkShifted) releases that chunk's
///   circuits at once and works its partition out again; a lost-help re-plan (FrontRoomsMapWorld.ReplanCommit: a new station,
///   X and the EXIT's 5 x 5 and a new carve on the same cache, the new pieces never shifted) is seen on the next tick or
///   ShedNow: the station circuit's state goes (it named the old footprint), so does every circuit's in a chunk the old or the
///   new carve touches, and a circuit dark now that holds a cell that never sheds now gives it back (a room or the station
///   relights; a block lets those cells go at once and relights whole when 1-3 would be left); CAUGHT stops the ticks and keeps
///   what is shed.
/// - Events (the telemetry line's shed and relit rows; item 7's emergency heads): CircuitShed at the drop's decision, CircuitRelit
///   at the relight's start. A shed circuit that a revisit shift, a re-plan or Reset releases raises CircuitRelit then, so every
///   CircuitShed is followed by exactly one CircuitRelit. Each is raised after this class's own bookkeeping, one handler at a
///   time: a handler that throws is logged (Debug.LogException) and never breaks this class, the map's streaming or the game's
///   floor change.
/// - The room tone (item 7, the game visual line's ask A1a): each time a cell's Shed override is set or removed, the map's room-tone record of
///   it is written again at the wall rows' next step (FrontRoomsMapWorld.TouchRoomToneCell), so its alpha reads 2 while it is
///   shed (Lighting's tone may darken a shed ceiling); built still reads as alpha over 0.5.
/// Inert unless Enabled (the level profile's territoryShed, or -territoryOn): Tick returns at once, so nothing is set, read or
/// allocated and play is as before.
/// - A97 item 8, the show stop (50_lamp_territory.md 4.1; FrontRoomsMapHunter.FirstLesson.cs): the hunter asks CanShed for its
///   show circuit and ShedCellsOf for what would go dark (kept off the player's way), marks it (MarkShow) as it walks there and
///   lets go of it (ClearShow) when the show ends without its shed. That
///   circuit's next drop, by presence 3.0 or by ShedNow, is the show's: its CircuitInfo.show is true (CircuitShed, and its
///   CircuitRelit too), the mark goes and ShowSheds counts it.
/// </summary>
public sealed class FrontRoomsTerritoryLamps
{
    /// <summary>Presence (2.3): gained a second standing and at slow work; the speeds that bound them (m/s, flat, smoothed); the decay a second; the shed's threshold.</summary>
    public const float StandRate = 1f, SlowRate = .6f, StandBelow = .3f, SlowUpTo = 2.2f, DecayRate = .1f, Threshold = 3f;
    /// <summary>The Relay's flat speed is smoothed with this time constant (s).</summary>
    public const float SpeedSmoothing = .25f;
    /// <summary>The drop (2.3): each lamp to 0 over DropSeconds, DropStagger at most late by its cell hash.</summary>
    public const float DropSeconds = .25f, DropStagger = .15f;
    /// <summary>The hold (2.5): last presence + HoldMin..HoldMax, never less than MinDark after the drop.</summary>
    public const float HoldMin = 45f, HoldMax = 90f, MinDark = 20f;
    /// <summary>The cap (2.5): shed circuits at most; one touched within CapUntouched seconds is never relit early.</summary>
    public const int Cap = 6;
    public const float CapUntouched = 20f;
    /// <summary>The relight (2.5): each lamp's ramp back (Reduce flashing: RelightReducedSeconds), each override RelightStagger at most late by its cell hash.</summary>
    public const float RelightSeconds = .8f, RelightReducedSeconds = 1f, RelightStagger = 1.2f;
    /// <summary>The Away moment: a relight due within AwayClear seconds of it moves to AwayClear + AwayPush x U(0, 1) after it.</summary>
    public const float AwayClear = 3f, AwayPush = 2f;
    /// <summary>CircuitInfo.inView: a lamp cell's centre at ViewLow or ViewHigh over the floor, within ViewMetres of the camera.</summary>
    public const float ViewMetres = 40f, ViewLow = 1.2f, ViewHigh = 2.1f;

    // The draws' salts, apart from the generator's 11-73 and the map's and planners' 79-977 (FrontRoomsMapWorld, FrontRoomsMap).
    const int SaltHold = 401, SaltDrop = 409, SaltRelight = 419, SaltAway = 421;

    /// <summary>
    /// What CircuitShed and CircuitRelit carry: the circuit, the mean of its shed cells' centres (world space, on the floor), how
    /// many of them hold a lamp (LampModeOf not Off) and how many went dark, whether a lamp of it was in the view camera's sight
    /// (a lamp cell's centre at 1.2 or 2.1 m within 40 m, inside the frustum, with a clear line from the camera; false with no
    /// camera), and this class's clock at the moment. A97 item 8: show, this shed is the Relay's show stop (the run's first
    /// lesson; the telemetry's "show-stop success"), on its CircuitShed and its CircuitRelit alike.
    /// </summary>
    public readonly struct CircuitInfo
    {
        public readonly FrontRoomsLampCircuits.Key key;
        public readonly Vector3 centre;
        public readonly int lamps, cells;
        public readonly bool inView;
        public readonly float at;
        public readonly bool show;

        public CircuitInfo(FrontRoomsLampCircuits.Key key, Vector3 centre, int lamps, int cells, bool inView, float at)
            : this(key, centre, lamps, cells, inView, at, false)
        {
        }

        public CircuitInfo(FrontRoomsLampCircuits.Key key, Vector3 centre, int lamps, int cells, bool inView, float at, bool show)
        {
            this.key = key;
            this.centre = centre;
            this.lamps = lamps;
            this.cells = cells;
            this.inView = inView;
            this.at = at;
            this.show = show;
        }
    }

    /// <summary>A circuit went dark (the drop's decision; its lamps follow within 0.15 + 0.25 s).</summary>
    public static event Action<CircuitInfo> CircuitShed;
    /// <summary>A shed circuit's relight began (or a revisit shift or Reset let it go): once for every CircuitShed.</summary>
    public static event Action<CircuitInfo> CircuitRelit;

    /// <summary>The instance made last (the game's, one per run); a revisit shift is acted on only by it.</summary>
    public static FrontRoomsTerritoryLamps Current { get; private set; }

    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.SubsystemRegistration)]
    static void ResetStatics()
    {
        CircuitShed = null;
        CircuitRelit = null;
        Current = null;
    }

    enum Phase : byte { Gathering, Shed, Relighting }

    // One override this class set: its cell and its handle.
    struct Slot
    {
        public GridCoord cell;
        public int handle;
    }

    // A drop or a removal due at a clock time.
    struct Pending
    {
        public float at;
        public Circuit circuit;
        public GridCoord cell;
        public int handle;
        public bool drop;
    }

    // A circuit with presence, shed, or relighting.
    sealed class Circuit
    {
        public FrontRoomsLampCircuits.Key key;
        public Phase phase;
        public float p, lastPresence;
        // This shed: its index on the floor (the draws), the decision's clock, U(45, 90), the Away moment's floor.
        public int shed;
        public float dropAt, hold, notBefore;
        public CircuitInfo info;
        public int pending;
        public readonly List<GridCoord> cells = new List<GridCoord>(), lamps = new List<GridCoord>();
        public readonly List<Slot> slots = new List<Slot>();

        public void Clear(FrontRoomsLampCircuits.Key k)
        {
            key = k;
            phase = Phase.Gathering;
            p = 0f;
            lastPresence = float.NegativeInfinity;
            shed = 0;
            dropAt = hold = 0f;
            notBefore = float.NegativeInfinity;
            info = default;
            pending = 0;
            cells.Clear();
            lamps.Clear();
            slots.Clear();
        }
    }

    readonly FrontRoomsMapWorld world;
    readonly FrontRoomsLampCircuits circuits;
    readonly Dictionary<FrontRoomsLampCircuits.Key, Circuit> states = new Dictionary<FrontRoomsLampCircuits.Key, Circuit>();
    // The shed circuits in drop order (the cap relights the first it may), and what CircuitShed told of each.
    readonly List<Circuit> shedList = new List<Circuit>();
    readonly List<CircuitInfo> shedInfos = new List<CircuitInfo>();
    // How many times each circuit has shed this floor (the draws' counter).
    readonly Dictionary<FrontRoomsLampCircuits.Key, int> shedCounts = new Dictionary<FrontRoomsLampCircuits.Key, int>();
    readonly List<Pending> pending = new List<Pending>();
    readonly Stack<Circuit> spare = new Stack<Circuit>();
    readonly List<GridCoord> cellScratch = new List<GridCoord>(), shedScratch = new List<GridCoord>();
    readonly List<FrontRoomsLampCircuits.Key> keyScratch = new List<FrontRoomsLampCircuits.Key>();
    readonly List<Circuit> circuitScratch = new List<Circuit>();
    float now, speed;
    Vector2 lastFlat;
    bool wasOnMap;
    FrontRoomsLampCircuits.Key here;
    Camera view;
    FrontRoomsMapCache floorCache;
    // The floor's goal at the last look (CheckGoal): a lost-help re-plan changes the station, X and the carve on the same cache.
    int stationRevisionSeen;
    bool stationSeen;
    RectInt exitSeen;
    FrontRoomsMapCarve carveSeen;

    /// <summary>Off (the default): Tick does nothing at all. The game sets it at the run's start from the level profile's territoryShed and the -territoryOn / -territoryOff flags.</summary>
    public bool Enabled { get; set; }

    public FrontRoomsTerritoryLamps(FrontRoomsMapWorld world)
    {
        this.world = world;
        circuits = new FrontRoomsLampCircuits(world);
        Current = this;
        if (world != null) world.ChunkShifted += OnChunkShifted;
    }

    /// <summary>The circuits this instance reads (the partition, kept per chunk).</summary>
    public FrontRoomsLampCircuits Circuits => circuits;
    /// <summary>The map this instance works on (A97 item 8: the hunter's show stop asks only its own map's).</summary>
    public FrontRoomsMapWorld World => world;
    /// <summary>A97 item 8: the circuit the Relay's show stop is walking to or standing in (None: no show under way): its next drop is the show's.</summary>
    public FrontRoomsLampCircuits.Key ShowKey { get; private set; }
    /// <summary>A97 item 8: sheds that were the show's (CircuitInfo.show) since this instance was made.</summary>
    public int ShowSheds { get; private set; }
    /// <summary>This class's clock: the sum of every Tick's dt (CircuitInfo.at reads it).</summary>
    public float Clock => now;
    /// <summary>Tools and tests: the Relay's smoothed flat speed (m/s) at the last tick.</summary>
    public float RelaySpeed => speed;
    /// <summary>The circuits dark now (relighting ones are not).</summary>
    public int ShedCount => shedList.Count;
    /// <summary>What CircuitShed told of each circuit dark now, in drop order.</summary>
    public IReadOnlyList<CircuitInfo> ShedCircuits => shedInfos;

    /// <summary>The circuit's presence now (0..3; 0 for one it holds nothing of).</summary>
    public float Presence(FrontRoomsLampCircuits.Key key) => states.TryGetValue(key, out var c) ? c.p : 0f;

    /// <summary>
    /// The cell is in the dark part of a circuit shed now (the telemetry's "player's cell in a shed circuit"): one of the cells it
    /// shed, from its decision until its relight starts. Reads only the shed circuits (at most 6): no chunk is generated.
    /// </summary>
    public bool IsShedCell(GridCoord cell)
    {
        for (var i = 0; i < shedList.Count; i++)
            if (shedList[i].cells.Contains(cell)) return true;
        return false;
    }

    /// <summary>
    /// One frame, after the Relay's tick: whether it is on the map (FrontRoomsMapHunter.OnMap), its feet, and the camera the
    /// player sees through (null: no in-view test). Does nothing unless Enabled.
    /// </summary>
    public void Tick(float dt, bool relayOnMap, Vector3 relayPosition, Camera view)
    {
        if (!Enabled || world == null || world.Cache == null) return;
        this.view = view;
        FollowFloor();
        dt = Mathf.Max(0f, dt);
        now += dt;
        if (relayOnMap)
        {
            var flat = new Vector2(relayPosition.x, relayPosition.z);
            if (!wasOnMap) speed = 0f;
            else if (dt > 0f) speed += ((flat - lastFlat).magnitude / dt - speed) * (1f - Mathf.Exp(-dt / SpeedSmoothing));
            lastFlat = flat;
        }
        if (wasOnMap && !relayOnMap) AwayMoment();
        wasOnMap = relayOnMap;
        here = relayOnMap ? circuits.CircuitOf(world.CellOf(relayPosition)) : default;

        // Presence: every circuit decays but the one under the Relay, which gains by its pace.
        foreach (var c in states.Values)
            if (c.p > 0f && c.key != here) c.p = Mathf.Max(0f, c.p - DecayRate * dt);
        Circuit current = null;
        if (here.Valid)
        {
            var rate = speed < StandBelow ? StandRate : speed <= SlowUpTo ? SlowRate : 0f;
            if (!states.TryGetValue(here, out current) && rate > 0f) current = Open(here);
            if (current != null)
            {
                current.p = Mathf.Min(Threshold, current.p + rate * dt);
                if (current.p > 0f) current.lastPresence = now;
            }
        }

        // Relights due (never the one the Relay stands in), then the shed.
        for (var i = shedList.Count - 1; i >= 0; i--)
        {
            var c = shedList[i];
            if (c.key != here && now >= RelightAt(c)) StartRelight(c);
        }
        if (current != null && current.phase == Phase.Gathering && current.p >= Threshold) TryShed(current);
        PlayDue();
        Tidy();
    }

    /// <summary>
    /// Shed the circuit at once, if it may (the later show stop, item 8): as presence 3.0 would, its hold counted from now, the cap
    /// as ever. False when off, for an unknown or None key, one shed or relighting already, one that never sheds (a room or the
    /// station holding a cell that never sheds; 1-3 cells it may shed), or a full cap with none to relight early.
    /// </summary>
    public bool ShedNow(FrontRoomsLampCircuits.Key key)
    {
        if (!Enabled || world == null || world.Cache == null || !key.Valid) return false;
        FollowFloor();
        if (!states.TryGetValue(key, out var c)) c = Open(key);
        if (c.phase != Phase.Gathering) return false;
        var p = c.p;
        var last = c.lastPresence;
        c.p = Threshold;
        c.lastPresence = now;
        if (TryShed(c))
        {
            PlayDue();
            return true;
        }
        c.p = p;
        c.lastPresence = last;
        Tidy();
        return false;
    }

    /// <summary>
    /// A97 item 8 (the show stop's rule 5): ShedNow(<paramref name="key"/>) would shed the circuit now and <paramref name="cell"/>
    /// would go dark with it: on, a known circuit that is neither shed nor relighting, more than 3 cells it may shed (a room or the
    /// station holding none that never sheds), the cap not full or one to relight early, and the cell one of those it would shed.
    /// Sets nothing (it only follows a new floor, as every call here does).
    /// </summary>
    public bool CanShed(FrontRoomsLampCircuits.Key key, GridCoord cell)
    {
        if (!Enabled || world == null || world.Cache == null || !key.Valid) return false;
        FollowFloor();
        if (states.TryGetValue(key, out var c) && c.phase != Phase.Gathering) return false;
        if (!Sheddable(key) || !shedScratch.Contains(cell)) return false;
        return shedList.Count < Cap || OldestRelightable() != null;
    }

    /// <summary>
    /// A97 item 8 (the show stop's rule 3 for its circuit): the cells ShedNow(<paramref name="key"/>) would darken, into
    /// <paramref name="into"/> (cleared first): a block's but those that never shed, a room's or the station's all or none; none for
    /// 1-3 of them, when off, or for an unknown or None key. Returns how many. Sets nothing (it only follows a new floor).
    /// </summary>
    public int ShedCellsOf(FrontRoomsLampCircuits.Key key, List<GridCoord> into)
    {
        into.Clear();
        if (!Enabled || world == null || world.Cache == null || !key.Valid) return 0;
        FollowFloor();
        if (Sheddable(key)) into.AddRange(shedScratch);
        return into.Count;
    }

    /// <summary>A97 item 8: the show stop has picked this circuit: its next drop (presence 3.0 or ShedNow) is the show's (CircuitInfo.show).</summary>
    public void MarkShow(FrontRoomsLampCircuits.Key key)
    {
        ShowKey = key;
    }

    /// <summary>A97 item 8: the show stop ended without its shed: the mark goes (when it is still this circuit's).</summary>
    public void ClearShow(FrontRoomsLampCircuits.Key key)
    {
        if (ShowKey == key) ShowKey = default;
    }

    /// <summary>
    /// Forget everything (the game's ChangeFloor, before NextFloor, while the old floor's lamps still stand): every override
    /// removed (a shed circuit raises CircuitRelit), every presence, schedule and draw count gone, the partition cleared.
    /// </summary>
    public void Reset()
    {
        circuitScratch.Clear();
        circuitScratch.AddRange(states.Values);
        foreach (var c in circuitScratch) Release(c);
        circuitScratch.Clear();
        pending.Clear();
        states.Clear();
        shedList.Clear();
        shedInfos.Clear();
        shedCounts.Clear();
        circuits.Clear();
        speed = 0f;
        wasOnMap = false;
        here = default;
        ShowKey = default;
        floorCache = world != null ? world.Cache : null;
    }

    // ---------- The shed, the relight, the cap ----------

    Circuit Open(FrontRoomsLampCircuits.Key key)
    {
        var c = spare.Count > 0 ? spare.Pop() : new Circuit();
        c.Clear(key);
        states[key] = c;
        return c;
    }

    // A cell no circuit ever sheds: the start area, X and pools (IsReserved), the EXIT's 5 x 5, a Run! room (armed or tripped).
    bool NeverSheds(GridCoord cell) => world.IsReserved(cell) || world.InExitApproach(cell) || world.RunRoomAt(cell) != null;

    bool TryShed(Circuit c)
    {
        if (!Sheddable(c.key)) return false;
        if (shedList.Count >= Cap)
        {
            var oldest = OldestRelightable();
            if (oldest == null) return false;
            StartRelight(oldest);
        }
        Drop(c, shedScratch);
        return true;
    }

    // The circuit's cells that may go dark, into shedScratch: a block's cells but those that never shed, a room's or the station's
    // all or none. False for 1-3 (coarse, 2.7 "never a cell"; 2.9, fragments under 4 merge: a block's remainder beside cells that
    // never shed, or a circuit of 1-3 cells that found no neighbour of its zone to join).
    bool Sheddable(FrontRoomsLampCircuits.Key key)
    {
        circuits.CellsOf(key, cellScratch);
        shedScratch.Clear();
        var whole = key.kind != FrontRoomsLampCircuits.Kind.Block;
        foreach (var cell in cellScratch)
        {
            if (!NeverSheds(cell)) { shedScratch.Add(cell); continue; }
            if (!whole) continue;
            shedScratch.Clear();
            break;
        }
        return shedScratch.Count > FrontRoomsLampCircuits.FragmentCells;
    }

    // The cap's early relight: the circuit dropped earliest that the Relay is not in and has not touched for CapUntouched; null with none.
    Circuit OldestRelightable()
    {
        foreach (var s in shedList)
        {
            if (s.key == here || now - s.lastPresence < CapUntouched) continue;
            return s;
        }
        return null;
    }

    void Drop(Circuit c, List<GridCoord> cells)
    {
        shedCounts.TryGetValue(c.key, out var n);
        shedCounts[c.key] = n + 1;
        c.phase = Phase.Shed;
        c.shed = n;
        c.dropAt = now;
        c.hold = Mathf.Lerp(HoldMin, HoldMax, MapHash.Unit(KeyHash(c.key, SaltHold, n)));
        c.notBefore = float.NegativeInfinity;
        c.cells.Clear();
        c.cells.AddRange(cells);
        c.lamps.Clear();
        c.slots.Clear();
        var sum = Vector3.zero;
        foreach (var cell in cells)
        {
            if (world.LampModeOf(cell) != ModuleLamp.Off) c.lamps.Add(cell);
            sum += world.CellCenter(cell);
            Schedule(c, now + DropStagger * MapHash.Unit(CellHash(cell, SaltDrop)), cell, 0, true);
        }
        // A97 item 8: the show stop's circuit: this drop is the show's (the mark goes with it).
        var show = ShowKey.Valid && c.key == ShowKey;
        if (show)
        {
            ShowKey = default;
            ShowSheds++;
        }
        c.info = new CircuitInfo(c.key, sum / cells.Count, c.lamps.Count, cells.Count, InView(c.lamps), now, show);
        shedList.Add(c);
        shedInfos.Add(c.info);
        Raise(CircuitShed, c.info);
    }

    // The relight's start: every override it set removed over the stagger, presence 0, CircuitRelit.
    void StartRelight(Circuit c)
    {
        Unshed(c);
        c.phase = Phase.Relighting;
        c.p = 0f;
        Cancel(c, true);
        foreach (var s in c.slots) Schedule(c, now + RelightStagger * MapHash.Unit(CellHash(s.cell, SaltRelight)), s.cell, s.handle, false);
        c.slots.Clear();
        Raise(CircuitRelit, new CircuitInfo(c.key, c.info.centre, c.lamps.Count, c.cells.Count, InView(c.lamps), now, c.info.show));
    }

    // At once (a revisit shift, a re-plan, Reset): every override it set removed now (over the relight's ramp), its schedule
    // dropped, its state gone; then a shed circuit raises CircuitRelit (a relighting one raised it already).
    void Release(Circuit c)
    {
        var wasShed = c.phase == Phase.Shed;
        var info = wasShed ? new CircuitInfo(c.key, c.info.centre, c.lamps.Count, c.cells.Count, InView(c.lamps), now, c.info.show) : default;
        if (wasShed) Unshed(c);
        var ramp = RelightRamp;
        foreach (var d in pending)
        {
            if (d.circuit != c || d.drop) continue;
            world.RemoveLampOverride(d.handle, ramp);
            world.TouchRoomToneCell(d.cell);
        }
        Cancel(c, false);
        foreach (var s in c.slots)
        {
            world.RemoveLampOverride(s.handle, ramp);
            world.TouchRoomToneCell(s.cell);
        }
        c.slots.Clear();
        states.Remove(c.key);
        spare.Push(c);
        if (wasShed) Raise(CircuitRelit, info);
    }

    // The relight's ramp per lamp (2.5: 0.8 s, Reduce flashing 1.0 s), read as each override is removed: a switch of Reduce
    // flashing made while a circuit is dark counts at its relight (the layer would otherwise keep the release set at the drop).
    static float RelightRamp => FrontRoomsSettings.ReduceFlashing ? RelightReducedSeconds : RelightSeconds;

    // The events one handler at a time, after this class's bookkeeping (as the map's own events): a handler that throws is logged
    // and never breaks this class, the map's streaming (a revisit shift) or the game's floor change (Reset). Only when one listens.
    static void Raise(Action<CircuitInfo> handlers, CircuitInfo info)
    {
        if (handlers == null) return;
        foreach (Action<CircuitInfo> handler in handlers.GetInvocationList())
        {
            try { handler(info); }
            catch (Exception e) { Debug.LogException(e); }
        }
    }

    void Unshed(Circuit c)
    {
        var i = shedList.IndexOf(c);
        if (i < 0) return;
        shedList.RemoveAt(i);
        shedInfos.RemoveAt(i);
    }

    float RelightAt(Circuit c) => Mathf.Max(Mathf.Max(c.lastPresence + c.hold, c.dropAt + MinDark), c.notBefore);

    // The Away moment: a relight due within AwayClear seconds moves to AwayClear + AwayPush x U after it.
    void AwayMoment()
    {
        foreach (var c in shedList)
        {
            if (RelightAt(c) > now + AwayClear) continue;
            c.notBefore = now + AwayClear + AwayPush * MapHash.Unit(KeyHash(c.key, SaltAway, c.shed));
        }
    }

    // ---------- The schedule ----------

    void Schedule(Circuit c, float at, GridCoord cell, int handle, bool drop)
    {
        pending.Add(new Pending { at = at, circuit = c, cell = cell, handle = handle, drop = drop });
        c.pending++;
    }

    // Drop the circuit's scheduled drops (dropsOnly) or all of it.
    void Cancel(Circuit c, bool dropsOnly)
    {
        for (var i = pending.Count - 1; i >= 0; i--)
        {
            var d = pending[i];
            if (d.circuit != c || (dropsOnly && !d.drop)) continue;
            pending.RemoveAt(i);
            c.pending--;
        }
    }

    void PlayDue()
    {
        for (var i = 0; i < pending.Count; i++)
        {
            var d = pending[i];
            if (d.at > now) continue;
            pending.RemoveAt(i--);
            var c = d.circuit;
            c.pending--;
            if (!d.drop)
            {
                world.RemoveLampOverride(d.handle, RelightRamp);
                world.TouchRoomToneCell(d.cell);   // A97 item 7 (A1a): the room-tone cell reads built again
                continue;
            }
            // The release given here is only the layer's default: the relight sets its own ramp as it removes the override.
            var handle = world.SetLampOverride(d.cell, FrontRoomsMapWorld.LampFx.Shed, 0f, float.PositiveInfinity,
                new FrontRoomsMapWorld.LampEnvelope(DropSeconds, RelightRamp));
            c.slots.Add(new Slot { cell = d.cell, handle = handle });
            world.TouchRoomToneCell(d.cell);   // A97 item 7 (A1a): the room-tone cell reads shed (2)
        }
    }

    // A relight whose removals are all done is a plain circuit again; one with no presence and nothing on goes back to spare.
    void Tidy()
    {
        circuitScratch.Clear();
        foreach (var c in states.Values)
        {
            if (c.phase == Phase.Relighting && c.pending == 0) c.phase = Phase.Gathering;
            if (c.phase == Phase.Gathering && c.p <= 0f && c.pending == 0) circuitScratch.Add(c);
        }
        foreach (var c in circuitScratch)
        {
            states.Remove(c.key);
            spare.Push(c);
        }
        circuitScratch.Clear();
    }

    // ---------- A revisit shift, a re-plan ----------

    void OnChunkShifted(GridCoord chunk)
    {
        if (Current != this)
        {
            if (world != null) world.ChunkShifted -= OnChunkShifted;
            return;
        }
        circuits.Invalidate(chunk);
        ReleaseIn(chunk);
    }

    // Let go of every state of the chunk's circuits (and of the station's when its footprint touches the chunk) at once, and
    // forget their shed counts: their cells are other cells now.
    void ReleaseIn(GridCoord chunk)
    {
        var station = StationTouches(chunk);
        circuitScratch.Clear();
        foreach (var c in states.Values)
            if (c.key.kind == FrontRoomsLampCircuits.Kind.Station ? station : c.key.chunk == chunk) circuitScratch.Add(c);
        foreach (var c in circuitScratch) Release(c);
        circuitScratch.Clear();
        keyScratch.Clear();
        foreach (var k in shedCounts.Keys)
            if (k.kind == FrontRoomsLampCircuits.Kind.Station ? station : k.chunk == chunk) keyScratch.Add(k);
        foreach (var k in keyScratch) shedCounts.Remove(k);
        keyScratch.Clear();
    }

    // A new floor's cache without a Reset first forgets the old floor; then the floor's goal is looked at (CheckGoal).
    void FollowFloor()
    {
        if (world.Cache != floorCache)
        {
            // What was kept belongs to the old floor.
            if (floorCache != null) Reset();
            floorCache = world.Cache;
        }
        CheckGoal();
    }

    // A lost-help re-plan (FrontRoomsMapWorld.ReplanCommit) moves the station, X and the EXIT's 5 x 5 and sets a new carve on the
    // same cache, with no revisit shift of the new pieces (the station's chunks are pinned, so no shift ever comes for it). The
    // station circuit's state named the old footprint: it goes (CircuitRelit if shed), so the new station gathers its own
    // presence. A circuit in a chunk the old or the new carve touches names other cells now: it goes too. A circuit dark now
    // that holds a cell that never sheds now gives it back (Recheck). When nothing changed: a few reads, no allocation.
    void CheckGoal()
    {
        var stationRevision = world.StationRevision;
        var hasStation = world.HasStation;
        var exit = world.ExitRect;
        var carve = world.Cache.Carve;
        var stationMoved = stationRevision != stationRevisionSeen || hasStation != stationSeen;
        var oldCarve = carveSeen;
        if (!stationMoved && carve == oldCarve && exit.Equals(exitSeen)) return;
        stationRevisionSeen = stationRevision;
        stationSeen = hasStation;
        exitSeen = exit;
        carveSeen = carve;
        if (stationMoved)
        {
            if (states.TryGetValue(FrontRoomsLampCircuits.Key.Station, out var s)) Release(s);
            shedCounts.Remove(FrontRoomsLampCircuits.Key.Station);
        }
        if (carve != oldCarve)
        {
            if (oldCarve != null)
                for (var i = 0; i < oldCarve.Touched.Count; i++) ReleaseIn(oldCarve.Touched[i]);
            if (carve != null)
                for (var i = 0; i < carve.Touched.Count; i++) ReleaseIn(carve.Touched[i]);
        }
        circuitScratch.Clear();
        circuitScratch.AddRange(shedList);
        foreach (var c in circuitScratch) Recheck(c);
        circuitScratch.Clear();
    }

    // A shed circuit holding a cell that never sheds now (a re-plan's new X or 5 x 5): a room or the station relights; a block
    // lets those cells go at once (their overrides removed, their drops still to come cancelled) and relights whole when 1-3
    // would be left dark (never a cell).
    void Recheck(Circuit c)
    {
        var never = 0;
        foreach (var cell in c.cells)
            if (NeverSheds(cell)) never++;
        if (never == 0) return;
        if (c.key.kind != FrontRoomsLampCircuits.Kind.Block || c.cells.Count - never <= FrontRoomsLampCircuits.FragmentCells)
        {
            StartRelight(c);
            return;
        }
        var ramp = RelightRamp;
        for (var i = c.slots.Count - 1; i >= 0; i--)
        {
            if (!NeverSheds(c.slots[i].cell)) continue;
            world.RemoveLampOverride(c.slots[i].handle, ramp);
            world.TouchRoomToneCell(c.slots[i].cell);
            c.slots.RemoveAt(i);
        }
        for (var i = pending.Count - 1; i >= 0; i--)
        {
            var d = pending[i];
            if (d.circuit != c || !d.drop || !NeverSheds(d.cell)) continue;
            pending.RemoveAt(i);
            c.pending--;
        }
        RemoveNever(c.cells);
        RemoveNever(c.lamps);
    }

    void RemoveNever(List<GridCoord> cells)
    {
        for (var i = cells.Count - 1; i >= 0; i--)
            if (NeverSheds(cells[i])) cells.RemoveAt(i);
    }

    bool StationTouches(GridCoord chunk)
    {
        if (!world.HasStation) return false;
        var r = world.StationRect;
        var o = MapGrid.ChunkOrigin(chunk);
        return r.xMin < o.x + MapGrid.ChunkCells && o.x < r.xMax && r.yMin < o.y + MapGrid.ChunkCells && o.y < r.yMax;
    }

    // ---------- Sight and draws ----------

    // A lamp cell's centre at ViewLow or ViewHigh within ViewMetres, inside the view camera's frustum, with a clear line from it.
    bool InView(List<GridCoord> lamps)
    {
        if (view == null || lamps.Count == 0) return false;
        var frustum = FrontRoomsRelayFrustum.Of(view);
        var eye = frustum.Eye;
        var reach = ViewMetres * ViewMetres;
        foreach (var cell in lamps)
        {
            var floor = world.CellCenter(cell);
            for (var k = 0; k < 2; k++)
            {
                var point = floor + Vector3.up * (k == 0 ? ViewLow : ViewHigh);
                if ((point - eye).sqrMagnitude > reach || !frustum.Contains(point)) continue;
                // 12-17 (TR14): a collider marked see-through (the floor-1 set piece's seal in its pane, FrontRoomsSightLine) does not block the view.
                if (FrontRoomsSightLine.Clear(eye, point)) return true;
            }
        }
        return false;
    }

    int Seed => world.Cache != null ? world.Cache.Generator.Seed : 0;

    uint CellHash(GridCoord cell, int salt) => MapHash.Hash(Seed, cell.x, cell.y, salt);

    // A circuit's draw: its chunk and code (as the generator folds a room into a coordinate, chunk.x * 64 + code + 1) and the shed's index.
    uint KeyHash(FrontRoomsLampCircuits.Key key, int salt, int n) => MapHash.Hash(Seed, unchecked(key.chunk.x * 64 + key.Code + 1), key.chunk.y, salt, n);
}
