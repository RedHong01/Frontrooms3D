using System;
using System.Collections.Generic;
using FrontRooms.Map;
using UnityEngine;

/// <summary>
/// W1, the walls' "where it is" and "where it has been" (Red 2026-12-19 in the chase-signals chat: 08:51 "rule 11 改，墙面变化选 W1",
/// 09:13 "暗电路交给 W1 的痕迹"; Documentation/Course/CHASE_SIGNALS_RESEARCH.md 3.2-3.3 and 6 items 1, 2 and 8). The trigger and the
/// presence count only: this class draws nothing and touches no lamp. The walls' look (the live change, the fresh and the old trace)
/// is the game visual line's, which reads it here (events and queries).
/// - Live (W1): true while the Relay is on the map and shares an open space with the player within 12 m: a straight flat line from the
///   player's feet to its feet crosses only open edges, arches and windows between built cells (glass counts as sight: LiveThroughGlass;
///   never a door, open or shut, a wall, a reserved cell or a receding Run! room's shut part), and it is 12 m or less away (held to 12.5 m once on, so it never strobes
///   at the edge). LiveNear is 1 - distance / 12 (heavier the nearer); TrailPosition follows the Relay TrailSeconds behind
///   (exponential), for the look's 0.5-1 s lag. LiveChanged on each edge. Never through a wall; nothing here reaches the HUD, the
///   phone, the plan or the map (RULES.md rule 11 as Red changed it).
/// - Traces (the dwell count of RELAY_PURSUIT_REDESIGN.md 9.7, the lamp ground's, research/relay_pursuit/50_lamp_territory.md 2.3-2.5,
///   now the walls'): the areas are FrontRoomsLampCircuits' (a 4 x 4-cell block, a room of at most 16 cells, a Tall hall, the station:
///   "a room or a 12 m block"). While the Relay is on the map the area under its feet gains presence: 1.0 / s standing (its smoothed
///   flat speed under 0.3 m/s), 0.6 / s at slow work (up to 2.2 m/s), nothing travelling (faster, a chase included); every other area
///   decays 0.1 / s (every area while it is off the map). At 3.0 the area takes a fresh trace (TraceLeft): never from travel, never
///   from the 1.5 s step-in, and never by the player's distance. The trace stays fresh until its last dwell (a second of standing or
///   slow work in it) + U(45, 90) s, drawn per area and trace from the floor seed, and never ages while the Relay is in it; then it
///   is old (TraceAged: wear the eye cannot tell from ordinary damage) and the area needs the full 3.0 again. At most Cap fresh
///   traces a floor: a seventh first ages the earliest one the Relay is not in and has not dwelt in for 20 s; with none it waits
///   (presence held at 3.0). Cells that never take a trace: the start area, X and pools (IsReserved), the EXIT's 5 x 5
///   (InExitApproach), a Run! room (armed or tripped: RunRoomAt). A room or the station holding one never takes one; a block takes
///   its other cells, never 1-3 of them (coarse: never a cell). The Away moment (on the map, then not): an ageing due within 3 s of
///   it moves to 3-5 s after it (that moment stays the sound's, RESTORE).
/// - Lifecycle: a new floor's cache (or Reset) removes every trace (TraceRemoved, fresh or old) and forgets every count; a revisit
///   shift (FrontRoomsMapWorld.ChunkShifted) removes that chunk's (and the station's when its footprint touches it); a lost-help
///   re-plan (a new station, X, EXIT 5 x 5 or carve on the same cache) removes the station's, those in the chunks the old or new
///   carve touches, and any trace that now holds a cell that never takes one. CAUGHT stops the ticks and keeps what is there. Every
///   TraceLeft is followed by exactly one TraceAged or TraceRemoved, and every TraceAged by one TraceRemoved or a new TraceLeft.
/// - WallMarked (for the walls' sound, 声音设计's FrontRoomsRelaySound.WallDamage; research 3.3: 3D, heard only near): a point and
///   what happened there, once per change and never per frame. MarkLive (0): a wall near the Relay begins to change: live comes
///   on, the trail enters another cell while live, or the change grows past half (6 m; again only after it falls under 0.4); the
///   point is the nearest wall face of the trail's cell or its neighbours (1.2 m up), else the trail 1.2 m up. MarkTrace (1): a
///   fresh trace is left, at the area's centre 1.2 m up (where the lamp ground's clack was); S3's, at the feet the set piece's Relay
///   left (1.2 m up), in the same frame as SetPieceLeftSpot, so the sound comes from the spot it stood and only with a trace.
/// - FreshTraceSeen (the codex's rule 2, 交互设计's CS6; it reads the trace, a thing on the wall, never the Relay): once per fresh
///   period, the first time a wall of the trace comes into the player's view: the view camera's frustum, within SeenMetres, and a
///   clear line (FrontRoomsSightLine.Clear: a collider marked see-through, the S3 seal in its pane, does not block) to a point
///   SeenInset in front of one of its wall faces at 1.2 or 2.1 m. Asked SeenHz times a second. The camera: ViewCamera (tools and
///   tests), else the game's BackdropCamera, else Camera.main; with none, nothing is seen.
/// - LeaveTraceAt (a scene's own trace, e.g. the S3 set piece, and tools): a fresh trace at once in the area holding the cell, as
///   presence 3.0 would leave it (the same cells, the cap, the hold from now).
/// - Marks (游戏视觉's ask for the walls' look, each LateUpdate): at most MaxMarks, the live one first (the trail, LiveRadius,
///   strength LiveNear, age 0) then each fresh trace in the order left (its centre, the radius of its cells, strength 1 at its
///   last dwell falling to 0 at its ageing, age since its last dwell).
/// - S3 (CS1/CS2, 一楼遭遇's FrontRooms3DGame.SetPieceLeftSpot, raised where the floor-1 set piece's Relay stood and leaves, or the glass
///   after its charge): S3's own trace takes only the gallery cells near the spot, G0-G2 at the glass stop and G3-G6 at the stand (as far
///   as the gallery reaches; a cell that never takes one is left out), with no 4-cell minimum, under a key of its own (S3Key: the spot's
///   chunk, never a partition area), so the blocks round it keep their own traces and a dwell there neither refreshes nor blocks S3's; it
///   does not age while the Relay is on one of its cells. An S3-only exception to "a room or a 12 m block" (2026-12-19, option (b): 游戏视觉
///   for the look and 系统设计's numbers, systems.json A110; 教程设计, 20_requests.md CS2 and 10_proposal.md 3c; 一楼遭遇): S3 first teaches "a trace
///   = it has been here", so no mark on maze cells it never walked, and the glass trace, the one seen closest, is never lost. A spot in
///   the gallery never falls back to the block round it (all its cells never taking one: no trace); with no station gallery, or a spot
///   outside it, the usual rule (LeaveTraceAt). Readers take its cells from the trace (TraceCellsOf; its mark has s3 set and a circle
///   that only bounds the row): its key is no circuit of FrontRoomsLampCircuits (CellsOf gives none). The cap, the hold and the events as for any trace; a refusal is logged
///   once a floor.
/// - A99's show stop (CS5, 教程设计's 20_requests.md; 10_proposal.md 3c: where S3's gallery does not fit, the show stop stands its 4 s at
///   15-30 m and leaves a trace instead of shedding a circuit; FrontRoomsMapHunter.FirstLesson.cs): the hunter asks CanTrace for its
///   show area, TraceableCellsOf for what would take the trace, marks it (MarkShow) as it walks there and lets go of it (ClearShow)
///   when the show ends without its trace. That area's next trace, by presence 3.0 or by LeaveTraceAt, is the show's: its
///   TraceInfo.show is true (TraceLeft, and its TraceAged or TraceRemoved too), the mark goes and ShowTraces counts it. RunHadGallery
///   latches once a floor of the run holds S3's gallery (FrontRoomsMapCarve.HasGallery): S3 teaches A99 there, so the hunter's show
///   stop does not run (GalleryForTools overrides the latch for tools and tests).
/// - Events after this class's bookkeeping, one handler at a time: a handler that throws is logged and never breaks this class.
/// Bound like the wall arrows' driver: a static hook on FrontRooms3DGame.MapRunStarted adds it to the map's object (no game-file
/// edit), ticked in LateUpdate by game time (after the map and the Relay), nothing while paused. Tools and tests: BindForTools,
/// TickForTools(dt, on map, the Relay's feet, the player's feet).
/// </summary>
public sealed class FrontRoomsRelayTraces : MonoBehaviour
{
    /// <summary>Live: on within LiveMetres (flat, straight), held to LiveHoldMetres; the trail's time constant (s).</summary>
    public const float LiveMetres = 12f, LiveHoldMetres = 12.5f, TrailSeconds = .75f;
    /// <summary>
    /// Live through glass (RULES.md rule 11 as Red rewrote it, 2026-12-19 19:5x in 系统设计's chat, 「按这段改」, A113: the walls change while
    /// the player can see it "in the same open space, or through glass, but never through a door or a wall"): on (the default since then),
    /// a window edge (glass, whole or open) counts as open for Live; off (tools, a quick A/B), glass is a wall as before.
    /// </summary>
    public static bool LiveThroughGlass { get; set; } = true;
    /// <summary>Presence (9.7): gained a second standing and at slow work; the speeds that bound them (m/s, flat, smoothed); the decay a second; the trace's threshold.</summary>
    public const float StandRate = 1f, SlowRate = .6f, StandBelow = .3f, SlowUpTo = 2.2f, DecayRate = .1f, Threshold = 3f;
    /// <summary>The Relay's flat speed is smoothed with this time constant (s).</summary>
    public const float SpeedSmoothing = .25f;
    /// <summary>A trace stays fresh until its last dwell + FreshMin..FreshMax s.</summary>
    public const float FreshMin = 45f, FreshMax = 90f;
    /// <summary>Fresh traces a floor at most; one dwelt in within CapUntouched s is never aged early.</summary>
    public const int Cap = 6;
    public const float CapUntouched = 20f;
    /// <summary>The Away moment: an ageing due within AwayClear s of it moves to AwayClear + AwayPush x U(0, 1) after it.</summary>
    public const float AwayClear = 3f, AwayPush = 2f;

    // The draws' salts, apart from the territory lamps' 401-421 and the generator's and planners'.
    const int SaltFresh = 431, SaltAway = 433;

    /// <summary>
    /// What the events carry: the area, the mean of its traced cells' centres (world, on the floor), how many cells it holds, this
    /// class's clock at the moment, and whether the trace is fresh after the event (TraceLeft true; TraceAged and TraceRemoved false).
    /// </summary>
    public readonly struct TraceInfo
    {
        public readonly FrontRoomsLampCircuits.Key key;
        public readonly Vector3 centre;
        public readonly int cells;
        public readonly float at;
        public readonly bool fresh;
        /// <summary>CS5: this trace is the show stop's (A99; the telemetry's "show-stop success"), on its TraceLeft and after.</summary>
        public readonly bool show;

        public TraceInfo(FrontRoomsLampCircuits.Key key, Vector3 centre, int cells, float at, bool fresh)
            : this(key, centre, cells, at, fresh, false)
        {
        }

        public TraceInfo(FrontRoomsLampCircuits.Key key, Vector3 centre, int cells, float at, bool fresh, bool show)
        {
            this.key = key;
            this.centre = centre;
            this.cells = cells;
            this.at = at;
            this.fresh = fresh;
            this.show = show;
        }
    }

    /// <summary>An area took a fresh trace (presence 3.0).</summary>
    public static event Action<TraceInfo> TraceLeft;
    /// <summary>A fresh trace aged into old wear (its last dwell + 45-90 s, or early for the cap).</summary>
    public static event Action<TraceInfo> TraceAged;
    /// <summary>A trace, fresh or old, is gone: a new floor, Reset, a revisit shift or a re-plan (its cells are other cells now).</summary>
    public static event Action<TraceInfo> TraceRemoved;
    /// <summary>Live went on (true) or off (false).</summary>
    public static event Action<bool> LiveChanged;
    /// <summary>For the walls' sound: a point (world, 1.2 m up) and MarkLive (a wall near the Relay begins to change) or MarkTrace (a fresh trace is left). Once per change, main thread.</summary>
    public static event Action<Vector3, int> WallMarked;
    /// <summary>WallMarked's kinds.</summary>
    public const int MarkLive = 0, MarkTrace = 1;
    /// <summary>A fresh trace's wall came into the player's view for the first time in this fresh period (the codex's rule 2).</summary>
    public static event Action<TraceInfo> FreshTraceSeen;
    /// <summary>FreshTraceSeen: the reach (m), the asks a second, how far in front of a wall face its points stand (m), their heights (m), and the most points a trace keeps.</summary>
    public const float SeenMetres = 40f, SeenHz = 4f, SeenInset = .15f, SeenLow = 1.2f, SeenHigh = 2.1f;
    public const int SeenPoints = 48;
    /// <summary>WallMarked: the height of its point over the floor (m); the live change counts as grown past LiveGrowAt (re-armed under LiveGrowRearm).</summary>
    public const float MarkHeight = 1.2f, LiveGrowAt = .5f, LiveGrowRearm = .4f;

    /// <summary>
    /// One sign for the walls' look (游戏视觉): where, how far round it (m), how strong (0..1), how old (s), live or a trace, its area.
    /// <c>s3</c>: S3's own trace (option (b)): its cells are a gallery row one cell wide and the circle only bounds them (it reaches past
    /// the gallery's walls), so a look that must stay on the cells takes them with TraceCellsOf(key).
    /// </summary>
    public struct ThreatMark
    {
        public Vector3 position;
        public float radius;
        public float strength01;
        public float ageSeconds;
        public bool live;
        public FrontRoomsLampCircuits.Key key;
        public bool s3;
    }

    /// <summary>S3's own trace: gallery cells G0..S3GlassLast at the glass stop, S3StandFirst..S3StandLast at the stand.</summary>
    public const int S3GlassLast = 2, S3StandFirst = 3, S3StandLast = 6;
    /// <summary>S3's own traces' keys: Room indices past any chunk's rooms (S3KeyIndex the stand's, + 1 the glass's), in the spot's chunk.</summary>
    public const int S3KeyIndex = 4096;

    /// <summary>The key S3's own trace for a spot is kept under: never an area of the partition, so no dwell reaches it.</summary>
    public static FrontRoomsLampCircuits.Key S3Key(GridCoord spot, bool atGlass) =>
        new FrontRoomsLampCircuits.Key(MapGrid.ChunkOf(spot), FrontRoomsLampCircuits.Kind.Room, S3KeyIndex + (atGlass ? 1 : 0));

    /// <summary>Marks: at most this many; the live mark's radius (m, about a cell round the Relay); a trace's radius cap (m).</summary>
    public const int MaxMarks = 8;
    public const float LiveRadius = 3f, TraceRadiusMax = 12f;

    /// <summary>The run's instance (null outside a map run).</summary>
    public static FrontRoomsRelayTraces Current { get; private set; }

    enum Mark : byte { None, Fresh, Old }

    sealed class Area
    {
        public FrontRoomsLampCircuits.Key key;
        public float p, lastDwell, leftAt, hold, notBefore;
        public Mark mark;
        public int traces;
        public bool seen, s3;
        public TraceInfo info;
        public readonly List<GridCoord> cells = new List<GridCoord>();
        public readonly List<Vector3> wall = new List<Vector3>();

        public void Clear(FrontRoomsLampCircuits.Key k)
        {
            key = k;
            p = 0f;
            lastDwell = float.NegativeInfinity;
            leftAt = hold = 0f;
            notBefore = float.NegativeInfinity;
            mark = Mark.None;
            traces = 0;
            seen = false;
            s3 = false;
            info = default;
            cells.Clear();
            wall.Clear();
        }
    }

    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.SubsystemRegistration)]
    static void Boot()
    {
        // Once per Play (with or without a domain reload): one subscription, no handler left from the play before.
        FrontRooms3DGame.MapRunStarted -= OnMapRunStarted;
        FrontRooms3DGame.MapRunStarted += OnMapRunStarted;
        TraceLeft = null;
        TraceAged = null;
        TraceRemoved = null;
        LiveChanged = null;
        WallMarked = null;
        FreshTraceSeen = null;
        Current = null;
    }

    static void OnMapRunStarted(FrontRoomsMapWorld map, FrontRoomsMapHunter relay)
    {
        if (map == null) return;
        var t = map.GetComponent<FrontRoomsRelayTraces>();
        if (t == null) t = map.gameObject.AddComponent<FrontRoomsRelayTraces>();
        t.Bind(map, relay);
    }

    FrontRoomsMapWorld world;
    FrontRoomsMapHunter hunter;
    FrontRoomsLampCircuits circuits;
    bool bound, paused, frozen;
    readonly Dictionary<FrontRoomsLampCircuits.Key, Area> areas = new Dictionary<FrontRoomsLampCircuits.Key, Area>();
    // The fresh traces in the order they were left (the cap ages the first it may).
    readonly List<Area> freshList = new List<Area>();
    readonly List<TraceInfo> freshInfos = new List<TraceInfo>();
    readonly Stack<Area> spare = new Stack<Area>();
    readonly List<GridCoord> cellScratch = new List<GridCoord>(), traceScratch = new List<GridCoord>();
    readonly List<Area> areaScratch = new List<Area>();
    readonly List<TraceInfo> seenScratch = new List<TraceInfo>();
    readonly List<GridCoord> s3Scratch = new List<GridCoord>();
    float now, speed;
    Vector2 lastFlat;
    bool wasOnMap;
    FrontRoomsLampCircuits.Key here;
    // The Relay's cell while it is on the map (S3's own traces never age with it on one of their cells).
    GridCoord hereCell;
    bool hereOnMap;
    FrontRoomsMapCache floorCache;
    int stationRevisionSeen;
    bool stationSeen;
    RectInt exitSeen;
    FrontRoomsMapCarve carveSeen;
    // FreshTraceSeen: the next ask (this class's clock) and the game the view camera is read from.
    float seenNext;
    FrontRooms3DGame game;
    bool gameLooked;

    // Marks, rebuilt at the end of each tick; whether this floor's S3 refusal was logged.
    readonly List<ThreatMark> marks = new List<ThreatMark>(MaxMarks);
    bool setPieceRefusalLogged;
    // S3: the sound's point for the set piece's own trace (the feet it left, MarkHeight up), set only around its LeaveTraceAt.
    Vector3? markAtOverride;

    /// <summary>The walls' signs now (游戏视觉's look): the live mark first, then the fresh traces in the order left; at most MaxMarks.</summary>
    public IReadOnlyList<ThreatMark> Marks => marks;

    // CS5: the run's gallery latch.
    bool runHadGallery;

    /// <summary>CS5: the area the show stop is walking to or standing in (None: no show under way): its next trace is the show's.</summary>
    public FrontRoomsLampCircuits.Key ShowKey { get; private set; }
    /// <summary>CS5: traces that were the show's (TraceInfo.show) since this instance was bound.</summary>
    public int ShowTraces { get; private set; }
    /// <summary>Tools and tests: true or false stands for the run's gallery (null: the latch).</summary>
    public static bool? GalleryForTools { get; set; }
    /// <summary>CS5: a floor of this run holds S3's gallery (latched each tick from the floor's carve): the show stop is not needed.</summary>
    public bool RunHadGallery => GalleryForTools ?? runHadGallery;

    /// <summary>
    /// CS5 (the show stop's rule 5): LeaveTraceAt would leave a trace in <paramref name="key"/> now with <paramref name="cell"/> among
    /// its cells: bound, a known area with no fresh trace, more than 3 cells it may take (a room or the station holding none that never
    /// takes one), the cap not full or one to age early. Sets nothing (it only follows a new floor, as every call here does).
    /// </summary>
    public bool CanTrace(FrontRoomsLampCircuits.Key key, GridCoord cell)
    {
        if (!bound || world == null || world.Cache == null || !key.Valid) return false;
        FollowFloor();
        if (areas.TryGetValue(key, out var a) && a.mark == Mark.Fresh) return false;
        if (!Traceable(key) || !traceScratch.Contains(cell)) return false;
        return freshList.Count < Cap || OldestAgeable() != null;
    }

    /// <summary>CS5: the show stop picked this area: its next trace (presence 3.0 or LeaveTraceAt) is the show's.</summary>
    public void MarkShow(FrontRoomsLampCircuits.Key key) => ShowKey = key;

    /// <summary>CS5: the show stop ended without its trace: the mark goes (when it is still this area's).</summary>
    public void ClearShow(FrontRoomsLampCircuits.Key key)
    {
        if (ShowKey == key) ShowKey = default;
    }

    /// <summary>Tools and tests: the camera FreshTraceSeen reads (null: the game's BackdropCamera, else Camera.main).</summary>
    public Camera ViewCamera { get; set; }

    // Live: on, the trail; the trail's cell while live and whether the change has grown past LiveGrowAt (WallMarked).
    GridCoord trailCell;
    bool grown;
    bool live, trailSet;
    float liveDistance = float.PositiveInfinity;
    Vector3 trail;

    /// <summary>This class's clock: the sum of every tick's dt (TraceInfo.at reads it).</summary>
    public float Clock => now;
    /// <summary>The map this instance works on.</summary>
    public FrontRoomsMapWorld World => world;
    /// <summary>The areas this instance reads (FrontRoomsLampCircuits' partition, its own instance).</summary>
    public FrontRoomsLampCircuits Areas => circuits;
    /// <summary>The Relay's smoothed flat speed (m/s) at the last tick.</summary>
    public float RelaySpeed => speed;
    /// <summary>W1 live: the Relay shares an open space with the player within 12 m (held to 12.5 m).</summary>
    public bool Live => live;
    /// <summary>The flat straight distance (m) while live, else +inf.</summary>
    public float LiveDistance => liveDistance;
    /// <summary>0..1 while live: 1 - distance / 12 (heavier the nearer); 0 when not live.</summary>
    public float LiveNear => live ? Mathf.Clamp01(1f - liveDistance / LiveMetres) : 0f;
    /// <summary>The Relay's feet followed TrailSeconds behind (exponential); valid while it is on the map (TrailValid).</summary>
    public Vector3 TrailPosition => trail;
    public bool TrailValid => trailSet;
    /// <summary>Fresh traces now, in the order they were left.</summary>
    public int FreshCount => freshList.Count;
    /// <summary>Traces now, fresh and old.</summary>
    public int TraceCount
    {
        get
        {
            var n = 0;
            foreach (var a in areas.Values) if (a.mark != Mark.None) n++;
            return n;
        }
    }
    public IReadOnlyList<TraceInfo> FreshTraces => freshInfos;

    /// <summary>The area's presence now (0..3; 0 for one it holds nothing of).</summary>
    public float Presence(FrontRoomsLampCircuits.Key key) => areas.TryGetValue(key, out var a) ? a.p : 0f;

    /// <summary>The cell is in a fresh trace now.</summary>
    public bool IsFreshCell(GridCoord cell)
    {
        for (var i = 0; i < freshList.Count; i++)
            if (freshList[i].cells.Contains(cell)) return true;
        return false;
    }

    /// <summary>The cell is in a trace, fresh or old (the old ones last until a new floor, a shift or a re-plan removes them).</summary>
    public bool IsTraceCell(GridCoord cell)
    {
        foreach (var a in areas.Values)
            if (a.mark != Mark.None && a.cells.Contains(cell)) return true;
        return false;
    }

    /// <summary>The area holds a trace: 0 none, 1 fresh, 2 old.</summary>
    public int TraceOf(FrontRoomsLampCircuits.Key key) => areas.TryGetValue(key, out var a) ? (int)a.mark : 0;

    /// <summary>The cells of the area's trace (fresh or old) into <paramref name="into"/> (cleared first); returns how many (0: none).</summary>
    public int TraceCellsOf(FrontRoomsLampCircuits.Key key, List<GridCoord> into)
    {
        into.Clear();
        if (areas.TryGetValue(key, out var a) && a.mark != Mark.None) into.AddRange(a.cells);
        return into.Count;
    }

    /// <summary>
    /// The cells a trace of the area would hold, into <paramref name="into"/> (cleared first): a block's but those that never take one,
    /// a room's or the station's all or none; none for 1-3 of them or an unknown key. Returns how many. Sets nothing.
    /// </summary>
    public int TraceableCellsOf(FrontRoomsLampCircuits.Key key, List<GridCoord> into)
    {
        into.Clear();
        if (world == null || world.Cache == null || !key.Valid) return 0;
        FollowFloor();
        if (Traceable(key)) into.AddRange(traceScratch);
        return into.Count;
    }

    /// <summary>When the area's fresh trace ages if nothing changes (+inf: no fresh trace, or the Relay is in it).</summary>
    public float FreshUntil(FrontRoomsLampCircuits.Key key) =>
        areas.TryGetValue(key, out var a) && a.mark == Mark.Fresh && key != here && !RelayOnS3(a) ? AgeAt(a) : float.PositiveInfinity;

    // S3's own trace with the Relay (on the map) standing on one of its cells: it does not age then.
    bool RelayOnS3(Area a) => a.s3 && hereOnMap && a.cells.Contains(hereCell);

    /// <summary>A cell that never takes a trace: the start area, X and pools, the EXIT's 5 x 5, a Run! room (armed or tripped).</summary>
    public bool NeverTraces(GridCoord cell) => world.IsReserved(cell) || world.InExitApproach(cell) || world.RunRoomAt(cell) != null;

    // ---------- Binding ----------

    /// <summary>Bind to a map run: the Relay's catch, the game's floor, pause and end events, the map's revisit shifts.</summary>
    public void Bind(FrontRoomsMapWorld map, FrontRoomsMapHunter relay)
    {
        Unbind();
        BindCore(map);
        hunter = relay;
        if (relay != null) relay.Caught += OnCaught;
        FrontRooms3DGame.SetPieceLeftSpot += OnSetPieceLeftSpot;
        FrontRooms3DGame.FloorChanged += OnFloorChanged;
        FrontRooms3DGame.Paused += OnPaused;
        FrontRooms3DGame.MapRunEnded += OnRunEnded;
        Debug.Log("[FrontRoomsRelayTraces] on: live within " + LiveMetres + " m in an open space, a trace at presence " + Threshold + ", at most " + Cap + " fresh a floor");
    }

    /// <summary>Tools and tests: bind to a map with no Relay and no game events (TickForTools feeds the positions).</summary>
    public void BindForTools(FrontRoomsMapWorld map)
    {
        Unbind();
        BindCore(map);
    }

    void BindCore(FrontRoomsMapWorld map)
    {
        world = map;
        circuits = new FrontRoomsLampCircuits(map);
        bound = true;
        runHadGallery = false;
        ShowKey = default;
        ShowTraces = 0;
        paused = frozen = false;
        ClearAll(false);
        floorCache = map != null ? map.Cache : null;
        stationRevisionSeen = map != null ? map.StationRevision : 0;
        stationSeen = map != null && map.HasStation;
        exitSeen = map != null ? map.ExitRect : default;
        carveSeen = map != null && map.Cache != null ? map.Cache.Carve : null;
        if (map != null) map.ChunkShifted += OnChunkShifted;
        Current = this;
    }

    /// <summary>Let go of the run (every trace stays as it was: nothing is raised).</summary>
    public void Unbind()
    {
        if (!bound) return;
        bound = false;
        if (hunter != null) hunter.Caught -= OnCaught;
        FrontRooms3DGame.SetPieceLeftSpot -= OnSetPieceLeftSpot;
        FrontRooms3DGame.FloorChanged -= OnFloorChanged;
        FrontRooms3DGame.Paused -= OnPaused;
        FrontRooms3DGame.MapRunEnded -= OnRunEnded;
        if (world != null) world.ChunkShifted -= OnChunkShifted;
        if (live)
        {
            live = false;
            Raise(LiveChanged, false);
        }
        if (Current == this) Current = null;
        world = null;
        hunter = null;
    }

    void OnDestroy() => Unbind();

    void OnRunEnded() => Unbind();

    void OnPaused(bool on) => paused = on;

    void OnCaught() => frozen = true;

    // S3: the set piece's Relay left a spot it stood at (or the glass after its charge): a trace there, by the usual rules.
    void OnSetPieceLeftSpot(Vector3 feet, bool atGlass)
    {
        if (!bound || frozen || world == null || world.Cache == null) return;
        var cell = world.CellOf(feet);
        var key = circuits.CircuitOf(cell);
        // S3's own trace on the gallery cells near the spot (option (b)), never the block round it; a spot off the gallery, the usual rule.
        var inGallery = world.HasStation && world.StationLayout.HasGallery && world.StationLayout.InGallery(cell);
        if (inGallery)
        {
            S3GalleryCellsOf(world.StationLayout, atGlass, s3Scratch);
            for (var i = s3Scratch.Count - 1; i >= 0; i--)
                if (NeverTraces(s3Scratch[i])) s3Scratch.RemoveAt(i);
            key = S3Key(cell, atGlass);
        }
        bool left;
        markAtOverride = feet + Vector3.up * MarkHeight;
        try
        {
            left = inGallery ? LeaveTraceCells(key, s3Scratch) : LeaveTraceAt(cell);
        }
        finally
        {
            markAtOverride = null;
        }
        if (left || TraceOf(key) == 1 || setPieceRefusalLogged) return;
        setPieceRefusalLogged = true;
        Debug.Log("[FrontRoomsRelayTraces] S3: no trace at " + cell + " (" + key + (atGlass ? ", at the glass" : ", its stand") + "): "
            + (inGallery ? "its gallery cells never take one, or the cap is full" : "the area may take none (a cell that never takes one, 1-3 cells) or the cap is full"));
    }

    /// <summary>Tools and tests: what FrontRooms3DGame.SetPieceLeftSpot does here.</summary>
    public void SetPieceLeftSpotForTools(Vector3 feet, bool atGlass) => OnSetPieceLeftSpot(feet, atGlass);

    /// <summary>
    /// S3's gallery cells for a spot (option (b)): G0..S3GlassLast at the glass stop, S3StandFirst..S3StandLast at the stand, as far
    /// as the gallery reaches, into <paramref name="into"/> (cleared first); 0 with no gallery. Reads the layout only.
    /// </summary>
    public static int S3GalleryCellsOf(StartGroupLayout layout, bool atGlass, List<GridCoord> into)
    {
        into.Clear();
        if (!layout.HasGallery) return 0;
        var from = atGlass ? 0 : S3StandFirst;
        var to = Mathf.Min(atGlass ? S3GlassLast : S3StandLast, layout.galleryLength - 1);
        for (var i = from; i <= to; i++) into.Add(layout.Gallery(i));
        return into.Count;
    }

    /// <summary>Tools and tests: S3's path with these cells, under S3Key(spot, atGlass) (true when a trace is left).</summary>
    public bool LeaveTraceCellsForTools(GridCoord spot, bool atGlass, List<GridCoord> cells)
    {
        if (!bound || world == null || world.Cache == null) return false;
        FollowFloor();
        return LeaveTraceCells(S3Key(spot, atGlass), cells);
    }

    // S3's exception: a fresh trace with exactly these cells (no area rule, no 4-cell minimum) under S3's own key; the cap, the hold
    // and the events as for any trace. False with no cells, an invalid key, or one fresh already.
    bool LeaveTraceCells(FrontRoomsLampCircuits.Key key, List<GridCoord> cells)
    {
        if (!key.Valid || cells.Count == 0) return false;
        if (!areas.TryGetValue(key, out var a)) a = Open(key);
        if (a.mark == Mark.Fresh) return false;
        var p = a.p;
        var last = a.lastDwell;
        a.p = Threshold;
        a.lastDwell = now;
        var wasS3 = a.s3;
        a.s3 = true;
        if (Leave(a, cells)) return true;
        a.s3 = wasS3;
        a.p = p;
        a.lastDwell = last;
        Tidy();
        return false;
    }

    void OnFloorChanged(FrontRoomsMapWorld map, FrontRoomsMapHunter relay, int floor)
    {
        if (map != world) return;
        if (relay != hunter)
        {
            if (hunter != null) hunter.Caught -= OnCaught;
            hunter = relay;
            if (hunter != null) hunter.Caught += OnCaught;
        }
        frozen = false;
        Reset();
    }

    void LateUpdate()
    {
        if (!bound || paused || frozen || world == null) return;
        var player = world.Player;
        Step(Mathf.Min(Time.deltaTime, .1f), hunter != null && hunter.OnMap, hunter != null ? hunter.Position : Vector3.zero,
            player != null, player != null ? player.position : Vector3.zero);
    }

    /// <summary>Tools and tests: one tick of dt seconds, as LateUpdate runs it, with the Relay's state and feet and the player's feet given.</summary>
    public void TickForTools(float dt, bool relayOnMap, Vector3 relayPosition, Vector3 playerPosition) =>
        Step(dt, relayOnMap, relayPosition, true, playerPosition);

    /// <summary>Tools and tests: what CAUGHT does (no more ticks from LateUpdate; TickForTools still runs).</summary>
    public bool Frozen => frozen;

    /// <summary>
    /// Forget everything (a new floor): every trace removed (TraceRemoved, fresh or old), every count and draw gone, the partition
    /// cleared, live off.
    /// </summary>
    public void Reset()
    {
        ClearAll(true);
        if (circuits != null) circuits.Clear();
        floorCache = world != null ? world.Cache : null;
    }

    // ---------- The tick ----------

    void Step(float dt, bool onMap, Vector3 relay, bool hasPlayer, Vector3 player)
    {
        if (!bound || world == null || world.Cache == null) return;
        FollowFloor();
        if (!runHadGallery && world.Cache.Carve != null && world.Cache.Carve.HasGallery) runHadGallery = true;
        dt = Mathf.Max(0f, dt);
        now += dt;
        if (onMap)
        {
            var flat = new Vector2(relay.x, relay.z);
            if (!wasOnMap) speed = 0f;
            else if (dt > 0f) speed += ((flat - lastFlat).magnitude / dt - speed) * (1f - Mathf.Exp(-dt / SpeedSmoothing));
            lastFlat = flat;
        }
        if (wasOnMap && !onMap) AwayMoment();
        wasOnMap = onMap;
        hereOnMap = onMap;
        hereCell = onMap ? world.CellOf(relay) : default;
        here = onMap ? circuits.CircuitOf(hereCell) : default;

        // Presence: every area decays but the one under the Relay, which gains by its pace.
        foreach (var a in areas.Values)
            if (a.p > 0f && a.key != here) a.p = Mathf.Max(0f, a.p - DecayRate * dt);
        Area current = null;
        if (here.Valid)
        {
            var rate = speed < StandBelow ? StandRate : speed <= SlowUpTo ? SlowRate : 0f;
            if (!areas.TryGetValue(here, out current) && rate > 0f) current = Open(here);
            if (current != null && rate > 0f)
            {
                current.p = Mathf.Min(Threshold, current.p + rate * dt);
                current.lastDwell = now;
            }
        }

        // Ageing due (never the area the Relay is in), then a new trace.
        for (var i = freshList.Count - 1; i >= 0; i--)
        {
            var a = freshList[i];
            if (a.key != here && !RelayOnS3(a) && now >= AgeAt(a)) Age(a);
        }
        if (current != null && current.mark != Mark.Fresh && current.p >= Threshold) TryTrace(current);
        Tidy();
        UpdateLive(dt, onMap, relay, hasPlayer, player);
        BuildMarks();
        if (now >= seenNext)
        {
            seenNext = now + 1f / SeenHz;
            LookForSeen();
        }
    }

    void BuildMarks()
    {
        marks.Clear();
        if (live)
            marks.Add(new ThreatMark { position = trail, radius = LiveRadius, strength01 = LiveNear, ageSeconds = 0f, live = true });
        for (var i = 0; i < freshList.Count && marks.Count < MaxMarks; i++)
        {
            var a = freshList[i];
            var r = 0f;
            foreach (var cell in a.cells)
            {
                var c = world.CellCenter(cell);
                var dx = c.x - a.info.centre.x;
                var dz = c.z - a.info.centre.z;
                r = Mathf.Max(r, Mathf.Sqrt(dx * dx + dz * dz));
            }
            var age = Mathf.Max(0f, now - a.lastDwell);
            marks.Add(new ThreatMark
            {
                position = a.info.centre,
                radius = Mathf.Min(TraceRadiusMax, r + MapGrid.CellSize * .5f),
                strength01 = a.hold > 0f ? Mathf.Clamp01(1f - age / a.hold) : 0f,
                ageSeconds = age,
                live = false,
                key = a.key,
                s3 = a.s3,
            });
        }
    }

    /// <summary>
    /// A fresh trace at once in the area holding <paramref name="cell"/> (a scene's own, e.g. the S3 set piece; tools), as presence
    /// 3.0 would leave it: the same cells, the cap, the hold counted from now. False with no map, an unknown area, one fresh already,
    /// one that may take none (1-3 cells, a room or the station holding a cell that never takes one), or a full cap with none to age.
    /// </summary>
    public bool LeaveTraceAt(GridCoord cell)
    {
        if (!bound || world == null || world.Cache == null) return false;
        FollowFloor();
        var key = circuits.CircuitOf(cell);
        if (!key.Valid) return false;
        if (!areas.TryGetValue(key, out var a)) a = Open(key);
        if (a.mark == Mark.Fresh) return false;
        var p = a.p;
        var last = a.lastDwell;
        a.p = Threshold;
        a.lastDwell = now;
        if (TryTrace(a)) return true;
        a.p = p;
        a.lastDwell = last;
        Tidy();
        return false;
    }

    // The trace's wall points for FreshTraceSeen: each Wall-edge face of its cells, SeenInset into the cell, at SeenLow and SeenHigh.
    void WallPoints(Area a)
    {
        a.wall.Clear();
        foreach (var cell in a.cells)
        {
            var cc = world.CellCenter(cell);
            for (var k = 0; k < 4 && a.wall.Count < SeenPoints; k++)
            {
                var n = new GridCoord(cell.x + (k == 0 ? 1 : k == 1 ? -1 : 0), cell.y + (k == 2 ? 1 : k == 3 ? -1 : 0));
                if (world.Cache.Edge(cell, n) != EdgeKind.Wall) continue;
                var face = (cc + world.CellCenter(n)) * .5f;
                var inward = cc - face;
                inward.y = 0f;
                var at = face + inward.normalized * SeenInset;
                a.wall.Add(at + Vector3.up * SeenLow);
                a.wall.Add(at + Vector3.up * SeenHigh);
            }
        }
    }

    Camera SeenCamera()
    {
        if (ViewCamera != null) return ViewCamera;
        if (!gameLooked && world != null)
        {
            gameLooked = true;
            game = world.GetComponentInParent<FrontRooms3DGame>();
        }
        var cam = game != null ? game.BackdropCamera : null;
        return cam != null ? cam : Camera.main;
    }

    // Each fresh trace not seen yet in this fresh period: a wall point in the view camera's frustum, within reach, with a clear line.
    // FreshTraceSeen once for each that is seen now, after the bookkeeping, in the order the traces were left.
    void LookForSeen()
    {
        if (freshList.Count == 0) return;
        Camera cam = null;
        var frustum = default(FrontRoomsRelayFrustum);
        seenScratch.Clear();
        foreach (var a in freshList)
        {
            if (a.seen || a.wall.Count == 0) continue;
            if (cam == null)
            {
                cam = SeenCamera();
                if (cam == null) return;
                frustum = FrontRoomsRelayFrustum.Of(cam);
            }
            var eye = frustum.Eye;
            foreach (var point in a.wall)
            {
                if ((point - eye).sqrMagnitude > SeenMetres * SeenMetres || !frustum.Contains(point)) continue;
                if (!FrontRoomsSightLine.Clear(eye, point)) continue;
                a.seen = true;
                seenScratch.Add(a.info);
                break;
            }
        }
        foreach (var info in seenScratch) Raise(FreshTraceSeen, info);
        seenScratch.Clear();
    }

    Area Open(FrontRoomsLampCircuits.Key key)
    {
        var a = spare.Count > 0 ? spare.Pop() : new Area();
        a.Clear(key);
        areas[key] = a;
        return a;
    }

    float AgeAt(Area a) => Mathf.Max(a.lastDwell + a.hold, a.notBefore);

    // The area's cells that may take a trace, into traceScratch: a block's but those that never take one, a room's or the station's
    // all or none. False for 1-3 (coarse: never a cell).
    bool Traceable(FrontRoomsLampCircuits.Key key)
    {
        circuits.CellsOf(key, cellScratch);
        traceScratch.Clear();
        var whole = key.kind != FrontRoomsLampCircuits.Kind.Block;
        foreach (var cell in cellScratch)
        {
            if (!NeverTraces(cell)) { traceScratch.Add(cell); continue; }
            if (!whole) continue;
            traceScratch.Clear();
            break;
        }
        return traceScratch.Count > FrontRoomsLampCircuits.FragmentCells;
    }

    bool TryTrace(Area a) => Traceable(a.key) && Leave(a, traceScratch);

    // A fresh trace in the area with these cells: the cap first (a seventh ages the earliest it may, else waits). The cells and the
    // sound's point are taken before any event is raised, so a handler that reads this class (its scratch, LeaveTraceAt) changes
    // neither.
    bool Leave(Area a, List<GridCoord> cells)
    {
        Area oldest = null;
        if (freshList.Count >= Cap)
        {
            oldest = OldestAgeable();
            if (oldest == null) return false;
        }
        // Only now that a trace will be left (a waiting seventh allocates nothing a frame).
        var keep = new List<GridCoord>(cells);
        var markAt = markAtOverride;
        markAtOverride = null;
        if (oldest != null) Age(oldest);
        a.mark = Mark.Fresh;
        a.leftAt = now;
        a.hold = Mathf.Lerp(FreshMin, FreshMax, MapHash.Unit(KeyHash(a.key, SaltFresh, a.traces)));
        a.notBefore = float.NegativeInfinity;
        a.cells.Clear();
        a.cells.AddRange(keep);
        a.seen = false;
        WallPoints(a);
        var sum = Vector3.zero;
        foreach (var cell in a.cells) sum += world.CellCenter(cell);
        // CS5: the show stop's area: this trace is the show's (the mark goes with it).
        var show = ShowKey.Valid && a.key == ShowKey;
        if (show)
        {
            ShowKey = default;
            ShowTraces++;
        }
        a.info = new TraceInfo(a.key, sum / a.cells.Count, a.cells.Count, now, true, show);
        a.traces++;
        freshList.Add(a);
        freshInfos.Add(a.info);
        Raise(TraceLeft, a.info);
        Raise(WallMarked, markAt ?? a.info.centre + Vector3.up * MarkHeight, MarkTrace);
        return true;
    }

    // The cap's early ageing: the fresh trace left earliest that the Relay is not in and has not dwelt in for CapUntouched; null with none.
    Area OldestAgeable()
    {
        foreach (var a in freshList)
        {
            if (a.key == here || RelayOnS3(a) || now - a.lastDwell < CapUntouched) continue;
            return a;
        }
        return null;
    }

    // A fresh trace becomes old: presence back to 0, so the area needs the full 3.0 again.
    void Age(Area a)
    {
        Unfresh(a);
        a.mark = Mark.Old;
        a.p = 0f;
        a.info = new TraceInfo(a.key, a.info.centre, a.cells.Count, now, false, a.info.show);
        Raise(TraceAged, a.info);
    }

    void Unfresh(Area a)
    {
        var i = freshList.IndexOf(a);
        if (i < 0) return;
        freshList.RemoveAt(i);
        freshInfos.RemoveAt(i);
    }

    // At once (a shift, a re-plan, Reset): the area's state gone; a trace, fresh or old, raises TraceRemoved.
    void Remove(Area a)
    {
        var had = a.mark != Mark.None;
        var info = had ? new TraceInfo(a.key, a.info.centre, a.cells.Count, now, false, a.info.show) : default;
        Unfresh(a);
        areas.Remove(a.key);
        spare.Push(a);
        if (had) Raise(TraceRemoved, info);
    }

    // An area with no presence and no trace goes back to spare.
    void Tidy()
    {
        areaScratch.Clear();
        foreach (var a in areas.Values)
            if (a.mark == Mark.None && a.p <= 0f) areaScratch.Add(a);
        foreach (var a in areaScratch)
        {
            areas.Remove(a.key);
            spare.Push(a);
        }
        areaScratch.Clear();
    }

    // The Away moment: an ageing due within AwayClear seconds moves to AwayClear + AwayPush x U after it.
    void AwayMoment()
    {
        foreach (var a in freshList)
        {
            if (AgeAt(a) > now + AwayClear) continue;
            a.notBefore = now + AwayClear + AwayPush * MapHash.Unit(KeyHash(a.key, SaltAway, a.traces));
        }
    }

    void ClearAll(bool raise)
    {
        areaScratch.Clear();
        areaScratch.AddRange(areas.Values);
        foreach (var a in areaScratch)
        {
            if (raise) Remove(a);
            else
            {
                areas.Remove(a.key);
                spare.Push(a);
            }
        }
        areaScratch.Clear();
        areas.Clear();
        freshList.Clear();
        freshInfos.Clear();
        speed = 0f;
        wasOnMap = false;
        here = default;
        trailSet = false;
        marks.Clear();
        setPieceRefusalLogged = false;
        ShowKey = default;
        liveDistance = float.PositiveInfinity;
        if (live)
        {
            live = false;
            if (raise) Raise(LiveChanged, false);
        }
    }

    // ---------- A new floor, a revisit shift, a re-plan ----------

    // A new floor's cache without a Reset first forgets the old floor; then the floor's goal is looked at (CheckGoal).
    void FollowFloor()
    {
        if (world.Cache != floorCache)
        {
            if (floorCache != null) Reset();
            floorCache = world.Cache;
        }
        CheckGoal();
    }

    void OnChunkShifted(GridCoord chunk)
    {
        if (!bound || circuits == null) return;
        circuits.Invalidate(chunk);
        RemoveIn(chunk);
    }

    // Every state of the chunk's areas (and of the station's when its footprint touches the chunk) goes at once.
    void RemoveIn(GridCoord chunk)
    {
        var station = StationTouches(chunk);
        areaScratch.Clear();
        foreach (var a in areas.Values)
            if (a.key.kind == FrontRoomsLampCircuits.Kind.Station ? station : a.key.chunk == chunk || a.s3 && HasCellIn(a, chunk)) areaScratch.Add(a);
        foreach (var a in areaScratch) Remove(a);
        areaScratch.Clear();
    }

    // A lost-help re-plan moves the station, X and the EXIT's 5 x 5 and sets a new carve on the same cache: the station's area goes,
    // so does every area in a chunk the old or the new carve touches, and any trace holding a cell that never takes one now.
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
        if (stationMoved && areas.TryGetValue(FrontRoomsLampCircuits.Key.Station, out var s)) Remove(s);
        if (carve != oldCarve)
        {
            if (oldCarve != null)
                for (var i = 0; i < oldCarve.Touched.Count; i++) { circuits.Invalidate(oldCarve.Touched[i]); RemoveIn(oldCarve.Touched[i]); }
            if (carve != null)
                for (var i = 0; i < carve.Touched.Count; i++) { circuits.Invalidate(carve.Touched[i]); RemoveIn(carve.Touched[i]); }
        }
        areaScratch.Clear();
        foreach (var a in areas.Values)
        {
            if (a.mark == Mark.None) continue;
            foreach (var cell in a.cells)
                if (NeverTraces(cell)) { areaScratch.Add(a); break; }
        }
        foreach (var a in areaScratch) Remove(a);
        areaScratch.Clear();
    }

    // S3's own trace keeps its spot's chunk in its key; one of its cells in another chunk goes with that chunk too.
    static bool HasCellIn(Area a, GridCoord chunk)
    {
        foreach (var cell in a.cells)
            if (MapGrid.ChunkOf(cell) == chunk) return true;
        return false;
    }

    bool StationTouches(GridCoord chunk)
    {
        if (!world.HasStation) return false;
        var r = world.StationRect;
        var o = MapGrid.ChunkOrigin(chunk);
        return r.xMin < o.x + MapGrid.ChunkCells && o.x < r.xMax && r.yMin < o.y + MapGrid.ChunkCells && o.y < r.yMax;
    }

    // ---------- Live ----------

    void UpdateLive(float dt, bool onMap, Vector3 relay, bool hasPlayer, Vector3 player)
    {
        if (onMap)
        {
            if (!trailSet) { trail = relay; trailSet = true; }
            else trail += (relay - trail) * (1f - Mathf.Exp(-dt / TrailSeconds));
        }
        else trailSet = false;
        var on = false;
        var d = float.PositiveInfinity;
        if (onMap && hasPlayer)
        {
            var dx = relay.x - player.x;
            var dz = relay.z - player.z;
            d = Mathf.Sqrt(dx * dx + dz * dz);
            on = d <= (live ? LiveHoldMetres : LiveMetres) && OpenBetween(player, relay);
        }
        liveDistance = on ? d : float.PositiveInfinity;
        if (on != live)
        {
            live = on;
            Raise(LiveChanged, on);
            if (!on) return;
            // A wall near it begins to change.
            trailCell = world.CellOf(trail);
            grown = LiveNear >= LiveGrowAt;
            Raise(WallMarked, WallPoint(trail), MarkLive);
            return;
        }
        if (!on) return;
        // Live: the trail reaches another cell (other walls begin to change), or the change grows past half.
        var cell = world.CellOf(trail);
        var near = LiveNear;
        var mark = false;
        if (cell != trailCell) { trailCell = cell; mark = true; }
        if (!grown && near >= LiveGrowAt) { grown = true; mark = true; }
        else if (grown && near < LiveGrowRearm) grown = false;
        if (mark) Raise(WallMarked, WallPoint(trail), MarkLive);
    }

    // The nearest wall face (an edge whose kind is Wall) of the point's cell or its 8 neighbours, MarkHeight up; none: the point itself.
    Vector3 WallPoint(Vector3 at)
    {
        var c = world.CellOf(at);
        var best = at + Vector3.up * MarkHeight;
        var bestD = float.PositiveInfinity;
        for (var y = -1; y <= 1; y++)
        for (var x = -1; x <= 1; x++)
        {
            var a = new GridCoord(c.x + x, c.y + y);
            if (!world.IsBuilt(a)) continue;
            for (var k = 0; k < 4; k++)
            {
                var b = new GridCoord(a.x + (k == 0 ? 1 : k == 1 ? -1 : 0), a.y + (k == 2 ? 1 : k == 3 ? -1 : 0));
                if (world.Cache.Edge(a, b) != EdgeKind.Wall) continue;
                var face = (world.CellCenter(a) + world.CellCenter(b)) * .5f;
                var dx = face.x - at.x;
                var dz = face.z - at.z;
                var dd = dx * dx + dz * dz;
                if (dd >= bestD) continue;
                bestD = dd;
                best = new Vector3(face.x, face.y + MarkHeight, face.z);
            }
        }
        return best;
    }

    /// <summary>
    /// The straight flat line between two points crosses only open edges and arches between built cells (PassageBetween Open as
    /// well: never a reserved cell or a receding Run! room's shut part). Grid traversal over 3 m cells; at an exact corner either
    /// way round must be open. Never a door, open or shut, a window or a wall.
    /// </summary>
    public bool OpenBetween(Vector3 from, Vector3 to)
    {
        if (world == null || world.Cache == null) return false;
        var a = world.transform.InverseTransformPoint(from);
        var b = world.transform.InverseTransformPoint(to);
        float x0 = a.x / MapGrid.CellSize, y0 = a.z / MapGrid.CellSize, x1 = b.x / MapGrid.CellSize, y1 = b.z / MapGrid.CellSize;
        int cx = Mathf.FloorToInt(x0), cy = Mathf.FloorToInt(y0), ex = Mathf.FloorToInt(x1), ey = Mathf.FloorToInt(y1);
        var cell = new GridCoord(cx, cy);
        if (!world.IsBuilt(cell)) return false;
        float dx = x1 - x0, dy = y1 - y0;
        int sx = dx > 0f ? 1 : -1, sy = dy > 0f ? 1 : -1;
        var tdx = Mathf.Abs(dx) > 1e-6f ? 1f / Mathf.Abs(dx) : float.PositiveInfinity;
        var tdy = Mathf.Abs(dy) > 1e-6f ? 1f / Mathf.Abs(dy) : float.PositiveInfinity;
        var tx = Mathf.Abs(dx) > 1e-6f ? (sx > 0 ? cx + 1 - x0 : x0 - cx) * tdx : float.PositiveInfinity;
        var ty = Mathf.Abs(dy) > 1e-6f ? (sy > 0 ? cy + 1 - y0 : y0 - cy) * tdy : float.PositiveInfinity;
        for (var guard = 0; guard < 64; guard++)
        {
            if (cell.x == ex && cell.y == ey) return true;
            if (Mathf.Abs(tx - ty) < 1e-5f)
            {
                // Through a corner: open either way round.
                var viaX = new GridCoord(cell.x + sx, cell.y);
                var viaY = new GridCoord(cell.x, cell.y + sy);
                var diag = new GridCoord(cell.x + sx, cell.y + sy);
                if (!((OpenEdge(cell, viaX) && OpenEdge(viaX, diag)) || (OpenEdge(cell, viaY) && OpenEdge(viaY, diag)))) return false;
                cell = diag;
                tx += tdx;
                ty += tdy;
                continue;
            }
            var next = tx < ty ? new GridCoord(cell.x + sx, cell.y) : new GridCoord(cell.x, cell.y + sy);
            if (tx < ty) tx += tdx; else ty += tdy;
            if (!OpenEdge(cell, next)) return false;
            cell = next;
        }
        return false;
    }

    bool OpenEdge(GridCoord a, GridCoord b)
    {
        if (!world.IsBuilt(a) || !world.IsBuilt(b)) return false;
        var k = world.Cache.Edge(a, b);
        if (k == EdgeKind.Window) return LiveThroughGlass;
        return (k == EdgeKind.Open || k == EdgeKind.Arch) && world.PassageBetween(a, b) == FrontRoomsMapWorld.Passage.Open;
    }

    // ---------- Events and draws ----------

    static void Raise(Action<TraceInfo> handlers, TraceInfo info)
    {
        if (handlers == null) return;
        foreach (Action<TraceInfo> handler in handlers.GetInvocationList())
        {
            try { handler(info); }
            catch (Exception e) { Debug.LogException(e); }
        }
    }

    static void Raise(Action<Vector3, int> handlers, Vector3 at, int kind)
    {
        if (handlers == null) return;
        foreach (Action<Vector3, int> handler in handlers.GetInvocationList())
        {
            try { handler(at, kind); }
            catch (Exception e) { Debug.LogException(e); }
        }
    }

    static void Raise(Action<bool> handlers, bool on)
    {
        if (handlers == null) return;
        foreach (Action<bool> handler in handlers.GetInvocationList())
        {
            try { handler(on); }
            catch (Exception e) { Debug.LogException(e); }
        }
    }

    int Seed => world != null && world.Cache != null ? world.Cache.Generator.Seed : 0;

    // An area's draw: its chunk and code (as the territory lamps fold it) and the trace's index on the floor.
    uint KeyHash(FrontRoomsLampCircuits.Key key, int salt, int n) => MapHash.Hash(Seed, unchecked(key.chunk.x * 64 + key.Code + 1), key.chunk.y, salt, n);
}
