using System.Collections.Generic;
using FrontRooms.Map;
using UnityEngine;
using UnityEngine.Rendering;
using UnityEngine.Rendering.Universal;

/// <summary>
/// The black and white round the Relay (A106; Red's picks of 2026-12-19 and 12-20 in the lighting_zones chat, landed on their 12-20 02:06 「我预览了目前这样可以，给我直接合并到主工程。」).
/// What the player meets, from far to near:
/// - The lamps (FrontRoomsWarnLook.Lamps.cs): within 27 m of the Relay's way to them every lamp flickers by its own distance, the nearer the more wrong; within 7.5 m they are out. No lamp
///   flickers by itself any more while the Relay is away (FrontRoomsMapWorld.LampsSteady).
/// - Its beat (FrontRoomsWarnLook.Beat.cs): the squares turn in bursts and halts, all of them together.
/// - The squares (PanelsTick): whole 3 m squares of floor, wall and ceiling within <c>reach</c> metres of walking turn black and white, the edge on wall faces or in doorways, and stay so until
///   the Relay has moved <c>roomStep</c> metres. Red 12-20 00:3x: 「以一个方形墙面为terminal，不是整个房间都grey，只要hunter没有移动超过一个阈值，就会一直停在哪里」. They turn one after another, every pixel at its own moment;
///   between them and the real place lies a strip of a real 1990 colour screen (FrontRoomsWarnSurface.shader): the place's own colours, red green and blue, black and white.
/// - The arrows in them point one step along its way to it (A112, Red 12-19 19:27 「指向怪物」), through FrontRoomsWayCueDriver.Toward; where the lamps are out the print glows white.
/// - The screen (FrontRoomsWarnLook.Screen.cs): once the player stands wholly in it, the whole picture ages into a black and white tube from the bottom up, and bulges as the Relay comes near.
/// - Its own light: in the dark it makes, a cool light at its lens keeps the Relay to be seen (RULES 11: darkness is never cover).
/// Every number that may be tuned is in <see cref="FrontRoomsWarnTuning"/> (Active, Apply(json), Preset); a tuning console with a timeline writes such sets.
/// Bound like the wall arrows' driver: a static hook on FrontRooms3DGame.MapRunStarted adds it to the map's object; it goes with the map. While no Relay is near it does nothing: no field, no
/// table, no pass, no copy. Off: the level profile's warnLook, or -warnLookOff (the Editor and desktop players); then everything is as before it.
/// Where the Relay is: its own place while it is on the map; before that the floor-1 scene's staged one (FrontRooms3DGame.WarnStagedNow, WarnPositionNow).
/// </summary>
[DefaultExecutionOrder(2000)]
public sealed partial class FrontRoomsWarnLook : MonoBehaviour, FrontRoomsMapWorld.ILampLook
{
    /// <summary>The look of the run now, or null.</summary>
    public static FrontRoomsWarnLook Current { get; private set; }

    /// <summary>Metres of the Relay's way: the lamps are out, the arrows turn and the lamps are at their near ring's worst, the first lamp feels it; how far ahead of a walking Relay it all leans.</summary>
    public const float Core = 7.5f, Near = 15f, Alert = 27f, Lead = 15f, Hyst = 1.5f;
    /// <summary>The table of the cells: Side x Side, toroidal, as the arrows' (_FR_WayCells).</summary>
    public const int Side = 64, Slots = Side * Side, Reach = 31;
    const float Far = 40f, FieldCap = Alert + Hyst + 6f;

    FrontRoomsMapWorld map;
    FrontRoomsMapHunter relay;
    FrontRoomsRelayRig rig;
    FrontRoomsRelayBody body;
    FrontRooms3DGame game;
    Camera cam;
    float clock, rigAt;

    // ---------------------------------------------------------------- its life
    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.SubsystemRegistration)]
    static void Boot()
    {
        FrontRooms3DGame.MapRunStarted -= OnRunStarted;
        FrontRooms3DGame.MapRunStarted += OnRunStarted;
        Current = null;
        FrontRoomsWarnLamps.LampsTaken = false;
        FrontRoomsWarnTuning.Reset();
        BootPass();
    }

    static bool Wanted(FrontRoomsMapWorld world)
    {
        var on = world.Profile == null || world.Profile.warnLook;
#if UNITY_EDITOR || UNITY_STANDALONE
        var args = System.Environment.GetCommandLineArgs();
        if (System.Array.IndexOf(args, "-warnLookOff") >= 0) on = false;
        else if (System.Array.IndexOf(args, "-warnLookOn") >= 0) on = true;
#endif
        return on;
    }

    static void OnRunStarted(FrontRoomsMapWorld world, FrontRoomsMapHunter hunter)
    {
        if (world == null || !Wanted(world)) return;
        var look = world.GetComponent<FrontRoomsWarnLook>();
        if (look == null) look = world.gameObject.AddComponent<FrontRoomsWarnLook>();
        look.Bind(world, hunter);
    }

    /// <summary>Take a map and its Relay (the run's start; tools).</summary>
    public void Bind(FrontRoomsMapWorld world, FrontRoomsMapHunter hunter)
    {
        Unbind();
        bound = true;
        map = world;
        relay = hunter;
        Current = this;
        game = null;
        cam = null;
        clock = 0f;
        Clear();
        SetupTables();
        map.LampLook = this;
        map.LampsSteady = true;
        FrontRoomsWarnLamps.LampsTaken = true;
        FrontRooms3DGame.FloorChanged += OnFloorChanged;
        if (relay != null) relay.Caught += OnCaught;
        if (map.transform.rotation != Quaternion.identity || map.transform.lossyScale != Vector3.one)
            Debug.LogWarning("[FrontRoomsWarnLook] the map root is rotated or scaled: the look assumes it is not");
        Debug.Log("[FrontRoomsWarnLook] on: map seed " + map.Seed);
    }

    bool bound;

    void Unbind()
    {
        if (!bound) return;           // (not "no map": on the way out the map's own object may be gone first)
        bound = false;
        FrontRooms3DGame.FloorChanged -= OnFloorChanged;
        if (relay != null) relay.Caught -= OnCaught;
        if (map != null && ReferenceEquals(map.LampLook, this)) { map.LampLook = null; map.LampsSteady = false; }
        FrontRoomsWarnLamps.LampsTaken = false;
        var cue = FrontRoomsWayCueDriver.Current;
        if (cue != null) cue.TowardClear();
        ReleaseTables();
        if (fill != null) { Destroy(fill.gameObject); fill = null; }
        map = null;
        relay = null;
        if (Current == this) Current = null;
    }

    void OnDestroy() => Unbind();

    // a new floor: its cells are other cells, and it is changed in the dark: everything starts from the real place
    void OnFloorChanged(FrontRoomsMapWorld world, FrontRoomsMapHunter hunter, int floor)
    {
        if (world != map) return;
        if (relay != hunter)
        {
            if (relay != null) relay.Caught -= OnCaught;
            relay = hunter;
            if (relay != null) relay.Caught += OnCaught;
        }
        Clear();
    }

    // the catch: the caught TV's picture goes on from how far the screen already lay on its pane
    void OnCaught() => FrontRoomsCaughtTv.ApproachTube = Tube * Flatter;

    void Clear()
    {
        fieldsFor = -1;
        builtAt = new Vector3(1e9f, 0f, 0f);
        haveA = haveB = leadOn = false;
        lastAt = null;
        speed = 0f;
        panelSet.Clear(); panelHold.Clear(); panelStep.Clear(); panelStart.Clear();
        panelAt = new Vector3(1e9f, 0f, 0f);
        panelLead = false;
        ClearBeat();
        ClearTables();
        ClearLamps();
        ClearScreen();
    }

    // ---------------------------------------------------------------- where it is
    Vector3 heading = Vector3.forward, relayAt;
    Vector3? lastAt;
    float speed;
    bool staged;

    bool Find(float dt, out Vector3 at, out bool moving, out Vector3 way)
    {
        moving = false;
        way = heading;
        staged = false;
        at = Vector3.zero;
        if (relay != null && relay.OnMap)
        {
            at = relay.Position;
            moving = relay.Moving;
            way = relay.Heading;
            lastAt = at;
            return true;
        }
        if (!FrontRooms3DGame.WarnStagedNow) { lastAt = null; speed = 0f; return false; }
        staged = true;
        at = FrontRooms3DGame.WarnPositionNow;
        if (lastAt.HasValue && dt > 0f)
        {
            var d = at - lastAt.Value; d.y = 0f;
            speed = Mathf.Lerp(speed, Mathf.Min(d.magnitude / dt, 8f), 1f - Mathf.Exp(-dt / .2f));
            if (d.sqrMagnitude > 1e-6f) heading = d.normalized;
        }
        lastAt = at;
        moving = speed > .3f;
        way = heading;
        return true;
    }

    static float Flat(Vector3 a, Vector3 b) { a.y = 0f; b.y = 0f; return Vector3.Distance(a, b); }
    static float Step(float a, float b, float x) { var t = Mathf.Clamp01((x - a) / (b - a)); return t * t * (3f - 2f * t); }

    bool Passable(GridCoord a, GridCoord b)
    {
        if (!map.IsBuilt(b)) return false;
        var e = map.EffectiveEdge(a, b);
        return e != EdgeKind.Wall && e != EdgeKind.Window;
    }

    static readonly int[] DX = { 1, -1, 0, 0 }, DY = { 0, 0, 1, -1 };      // the four sides, as the tables have them: +x, -x, +z, -z
    static GridCoord Beside(GridCoord c, int k) => new GridCoord(c.x + DX[k], c.y + DY[k]);

    // ---------------------------------------------------------------- how far every cell is from it, by its own way through cells and doors
    readonly FrontRoomsMapPathField fieldA = new FrontRoomsMapPathField(FieldCap), fieldB = new FrontRoomsMapPathField(FieldCap), fieldL = new FrontRoomsMapPathField(FieldCap);
    bool haveA, haveB, leadOn, leadFull;
    float offA, offB, slide;
    int fieldsFor = -1;
    Vector3 builtAt;
    bool builtMoving;
    GridCoord leadCell, leadBase, leadDir;

    // two roots (its cell and the nearest neighbour, each at its own distance from the centre), so that everything slides with it; and one ahead of a walking Relay, at the core's edge
    void BuildFields(Vector3 rp, bool moving, Vector3 way)
    {
        var a = map.CellOf(rp);
        haveA = map.IsBuilt(a);
        haveB = leadOn = false;
        if (!haveA) return;
        var ca = map.CellCenter(a);
        offA = Flat(rp, ca);
        fieldA.Build(map, a);
        float dx = rp.x - ca.x, dz = rp.z - ca.z;
        var b = Mathf.Abs(dx) >= Mathf.Abs(dz) ? new GridCoord(a.x + (dx >= 0f ? 1 : -1), a.y) : new GridCoord(a.x, a.y + (dz >= 0f ? 1 : -1));
        if (Passable(a, b))
        {
            haveB = true;
            offB = Flat(rp, map.CellCenter(b));
            fieldB.Build(map, b);
        }
        way.y = 0f;
        if (!moving || way.sqrMagnitude <= .01f) return;
        var hs = Mathf.Abs(way.x) >= Mathf.Abs(way.z) ? new GridCoord(way.x >= 0f ? 1 : -1, 0) : new GridCoord(0, way.z >= 0f ? 1 : -1);
        var c = a;
        var n = 0;
        var want = Mathf.RoundToInt(Lead / MapGrid.CellSize);
        while (n < want)
        {
            var next = new GridCoord(c.x + hs.x, c.y + hs.y);
            if (!Passable(c, next)) break;
            c = next;
            n++;
        }
        if (n == 0) return;
        leadOn = true;
        leadFull = n == want;
        leadCell = c;
        leadBase = a;
        leadDir = hs;
        fieldL.Build(map, c);
    }

    // the root ahead moves from cell to cell; what is drawn slides with the Relay instead (a lead cut short by a wall does not)
    float LeadSlide(Vector3 rp)
    {
        if (!leadOn || !leadFull) return 0f;
        var cc = map.CellCenter(leadBase);
        return Mathf.Clamp((rp.x - cc.x) * leadDir.x + (rp.z - cc.z) * leadDir.y, -1.5f, 1.5f);
    }

    /// <summary>The Relay's own way to a cell, in metres (infinity: not within reach).</summary>
    float BodyDist(GridCoord c)
    {
        var d = float.PositiveInfinity;
        if (haveA) d = Mathf.Min(d, fieldA.DistanceTo(c) + offA);
        if (haveB) d = Mathf.Min(d, fieldB.DistanceTo(c) + offB);
        return d;
    }

    // the same, leaning ahead of it
    float Dist(GridCoord c, float by = 0f)
    {
        var d = BodyDist(c);
        if (leadOn) d = Mathf.Min(d, fieldL.DistanceTo(c) + Core + .01f - by);
        return d;
    }

    // ---------------------------------------------------------------- the squares
    readonly HashSet<GridCoord> panelSet = new HashSet<GridCoord>(), panelNew = new HashSet<GridCoord>(), panelTmp = new HashSet<GridCoord>();
    readonly Dictionary<GridCoord, float> panelHold = new Dictionary<GridCoord, float>();
    readonly Dictionary<GridCoord, int> panelStep = new Dictionary<GridCoord, int>();        // how many squares from where the grey began
    readonly Dictionary<GridCoord, Vector2> panelStart = new Dictionary<GridCoord, Vector2>();   // when this square starts to turn, or to turn back: by the clock, by the shared beat's
    readonly Dictionary<GridCoord, int> spread = new Dictionary<GridCoord, int>();
    readonly Queue<GridCoord> queue = new Queue<GridCoord>();
    readonly FrontRoomsMapPathField panelA = new FrontRoomsMapPathField(30f), panelL = new FrontRoomsMapPathField(30f);
    Vector3 panelAt = new Vector3(1e9f, 0f, 0f);
    bool panelLead;
    GridCoord panelLeadCell;

    /// <summary>Squares black and white now (or on their way).</summary>
    public int Squares => panelSet.Count;

    static float P0 => FrontRoomsWarnTuning.Active.reach;

    bool PlainOpen(GridCoord c, int k) => Kind(c, k) == 1;

    int OpenSides(GridCoord c, bool mine)
    {
        var n = 0;
        for (var k = 0; k < 4; k++)
            if (PlainOpen(c, k) && (!mine || panelNew.Contains(Beside(c, k)))) n++;
        return n;
    }

    // which squares are black and white, worked out from where the Relay stood when it last moved roomStep metres: short of that nothing of it moves
    void PanelsTick(bool on, Vector3 rp, bool refresh)
    {
        var tune = FrontRoomsWarnTuning.Active;
        var each = 3f / Mathf.Max(.5f, tune.spreadSpeed);
        if (!on)
        {
            if (panelSet.Count > 0)
            {
                // it has gone: the farthest turn back first
                var last0 = 0;
                foreach (var c in panelSet) if (panelStep.TryGetValue(c, out var k0)) last0 = Mathf.Max(last0, k0);
                foreach (var c in panelSet) Begin(c, last0 - (panelStep.TryGetValue(c, out var k1) ? k1 : last0), each);
                panelSet.Clear();
            }
            panelHold.Clear();
            panelAt = new Vector3(1e9f, 0f, 0f);
            return;
        }
        var moved = Flat(rp, panelAt) > tune.roomStep;
        if (!moved && !refresh) return;
        if (moved)
        {
            panelAt = rp;
            panelLead = leadOn;
            panelLeadCell = leadCell;
            if (panelLead) panelL.Build(map, panelLeadCell);
        }
        var root = map.CellOf(panelAt);
        if (!map.IsBuilt(root)) return;
        panelA.Build(map, root);
        var p0 = P0;
        var off = Flat(panelAt, map.CellCenter(root));
        panelNew.Clear();
        var ring = Mathf.CeilToInt(p0 / MapGrid.CellSize) + 1;
        for (var o = 0; o < (panelLead ? 2 : 1); o++)
        {
            var from = o == 0 ? root : panelLeadCell;
            for (var y = -ring; y <= ring; y++)
                for (var x = -ring; x <= ring; x++)
                {
                    var c = new GridCoord(from.x + x, from.y + y);
                    var d = panelA.DistanceTo(c) + off;
                    if (panelLead) d = Mathf.Min(d, panelL.DistanceTo(c) + Core);
                    if (d < p0) panelNew.Add(c);
                }
        }
        // a row or a column of it runs on to the wall it would meet within two squares, so the edge lies on wall faces
        panelTmp.Clear();
        foreach (var c in panelNew)
            for (var k = 0; k < 4; k++)
            {
                var a = c;
                var n = 0;
                while (n <= 2)
                {
                    if (!PlainOpen(a, k)) break;
                    var b = Beside(a, k);
                    if (n == 0 && panelNew.Contains(b)) { n = 9; break; }
                    a = b;
                    n++;
                }
                if (n < 1 || n > 2) continue;
                a = c;
                for (var i = 0; i < n; i++) { a = Beside(a, k); panelTmp.Add(a); }
            }
        panelNew.UnionWith(panelTmp);
        // no single notch and no single spike
        for (var pass = 0; pass < 3; pass++)
        {
            panelTmp.Clear();
            foreach (var c in panelNew)
                for (var k = 0; k < 4; k++)
                {
                    var n = Beside(c, k);
                    if (!panelNew.Contains(n) && OpenSides(n, true) >= 3) panelTmp.Add(n);
                }
            var add = panelTmp.Count;
            panelNew.UnionWith(panelTmp);
            panelTmp.Clear();
            foreach (var c in panelNew) if (c != root && OpenSides(c, false) >= 3 && OpenSides(c, true) <= 1) panelTmp.Add(c);
            panelNew.ExceptWith(panelTmp);
            if (add == 0 && panelTmp.Count == 0) break;
        }
        foreach (var c in panelNew) panelHold[c] = clock + tune.holdSeconds;
        panelTmp.Clear();
        foreach (var kv in panelHold) if (moved && kv.Value < clock) panelTmp.Add(kv.Key); else panelNew.Add(kv.Key);
        foreach (var c in panelTmp) panelHold.Remove(c);
        if (moved)
        {
            // the new squares turn one after another, the nearer to the old ones the sooner; those it leaves turn back, the farthest first
            spread.Clear();
            queue.Clear();
            foreach (var c in panelNew) if (panelSet.Contains(c)) { queue.Enqueue(c); spread[c] = 0; }
            if (queue.Count == 0) { queue.Enqueue(root); spread[root] = 0; shared = new Beat { rng = Seed(root, (uint)(clock * 60f)) }; }      // it begins: a beat of its own
            while (queue.Count > 0)
            {
                var c = queue.Dequeue();
                for (var k = 0; k < 4; k++)
                {
                    var n = Beside(c, k);
                    if (spread.ContainsKey(n) || !panelNew.Contains(n)) continue;
                    spread[n] = spread[c] + 1;
                    queue.Enqueue(n);
                }
            }
            foreach (var kv in spread)
            {
                panelStep[kv.Key] = kv.Value;
                if (!panelSet.Contains(kv.Key)) Begin(kv.Key, kv.Value, each);
            }
            var last = 0;
            foreach (var c in panelSet) if (!panelNew.Contains(c) && panelStep.TryGetValue(c, out var k0)) last = Mathf.Max(last, k0);
            foreach (var c in panelSet) if (!panelNew.Contains(c)) Begin(c, last - (panelStep.TryGetValue(c, out var k1) ? k1 : last), each);
        }
        panelSet.Clear();
        panelSet.UnionWith(panelNew);
    }

    // a whole square at a time: its own number (the pass's tables: P0 + 4 and more real, P0 - 4 black and white, P0 - 7 at rest). The turn is 8 m of it, in squareSeconds, every pixel at its own
    // moment; the last 3 m are the strip's, which runs out of the openings in settleSeconds (Red 12-20 02:0x: it must not be there in one stroke); leaving, the strip draws back first
    float SquareNumber(int s, GridCoord c, float path, float was, bool known, float dt)
    {
        var tune = FrontRoomsWarnTuning.Active;
        var p0 = P0;
        var grey = panelSet.Contains(c);
        var goal = grey ? Mathf.Min(path, p0 - 7f) : Mathf.Max(path, p0 + 4f);
        if (!known) was = grey ? p0 + 4f : goal;
        if (!grey && was < p0 - 7f) was = p0 - 7f;
        var ours = Together(c, tune);
        if ((was < p0) != grey && panelStart.TryGetValue(c, out var t0) && (ours ? march < t0.y : clock < t0.x)) return was;
        var settling = grey ? was <= p0 - 4f : was < p0 - 4f;
        var pace = settling ? 3f / Mathf.Max(.05f, tune.settleSeconds) : 8f / Mathf.Max(.05f, grey ? tune.squareSeconds : tune.leaveSeconds);
        if (was > p0 + 4.01f || was < p0 - 7.01f) pace = Mathf.Max(pace, 3f * Mathf.Abs(goal - was));
        else dt = ours ? marched : Run(ref beats[s], dt, tune);       // on its way: by its beat
        return Mathf.MoveTowards(was, goal, pace * dt);
    }

    // ---------------------------------------------------------------- each frame
    void LateUpdate()
    {
        var dt = Time.deltaTime;
        if (dt <= 0f || map == null || map.Cache == null) return;
        clock += dt;
        FindOthers();
        var on = Find(dt, out var rp, out var moving, out var way);
        relayAt = rp;
        if (!on)
        {
            haveA = haveB = leadOn = false;
            if (!Busy) { Quiet(); return; }        // nothing of it anywhere: nothing to do
        }
        else if (fieldsFor != map.PassageRevision || Flat(rp, builtAt) > .25f || moving != builtMoving)
        {
            BuildFields(rp, moving, way);
            builtAt = rp;
            builtMoving = moving;
            fieldsFor = map.PassageRevision;
        }
        quiet = false;
        BeatTick(dt);
        slide = on ? LeadSlide(rp) : 0f;
        var feet = map.Player != null ? map.Player.position : Vector3.zero;
        var refresh = TablesRefresh(feet);
        PanelsTick(on, rp, refresh);
        TablesTick(on, feet, dt);
        LampsTick(on, dt);
        ArrowsTick(on, rp);
        FillTick(on, rp, dt);
        ScreenTick(on, rp, feet, dt);
        PushTables();
    }

    // anything of it still to be seen, or easing back
    bool Busy => live > 0 || lampCells.Count > 0 || panelSet.Count > 0 || AgeClock > 0f || Tube > 0f || bend > 0f || severity > 0f;

    void Quiet()
    {
        if (quiet) return;
        quiet = true;
        var cue = FrontRoomsWayCueDriver.Current;
        if (cue != null) cue.TowardClear();
        if (fill != null) fill.enabled = false;
        fillDark = 0f;
        panelStart.Clear();
        panelStep.Clear();
    }
    bool quiet = true;

    void FindOthers()
    {
        if (game == null) game = FindAnyObjectByType<FrontRooms3DGame>();
        if (game != null && cam == null) cam = game.BackdropCamera;
        if (rig != null && body != null || clock < rigAt) return;
        rigAt = clock + 1f;
        if (rig == null) rig = FindAnyObjectByType<FrontRoomsRelayRig>(FindObjectsInactive.Include);
        if (rig != null && body == null) body = rig.GetComponentInChildren<FrontRoomsRelayBody>(true);
    }

    // ---------------------------------------------------------------- the arrows (A112)
    static readonly int[] WayX = { 1, 0, -1, 0 }, WayY = { 0, 1, 0, -1 };   // the arrows' own four directions: +x, +z, -x, -z
    float arrowsAt;

    void ArrowsTick(bool on, Vector3 rp)
    {
        var cue = FrontRoomsWayCueDriver.Current;
        if (cue == null || cue.World != map || clock < arrowsAt) return;
        arrowsAt = clock + .1f;
        cue.TowardBegin();
        if (on)
        {
            var own = map.CellOf(rp);
            var p0 = P0;
            for (var i = 0; i < live; i++)
            {
                var s = list[i];
                var c = cells[s];
                if (number[s] >= p0 && Dist(c) > Near) continue;
                if (c == own || staged && map.InStation(c)) continue;
                var dc = BodyDist(c);
                if (float.IsInfinity(dc)) continue;
                // still a way down to it: kept, so no flicker between two equal ways
                var best = -1;
                if (cue.TowardOf(c, out var last))
                {
                    var n0 = new GridCoord(c.x + WayX[last], c.y + WayY[last]);
                    if (Passable(c, n0) && BodyDist(n0) < dc - .01f) best = last;
                }
                if (best < 0)
                {
                    var bd = dc - .01f;
                    for (var k = 0; k < 4; k++)
                    {
                        var n = new GridCoord(c.x + WayX[k], c.y + WayY[k]);
                        if (!Passable(c, n)) continue;
                        var dn = BodyDist(n);
                        if (dn < bd) { bd = dn; best = k; }
                    }
                }
                if (best >= 0) cue.Toward(c, best);
            }
        }
        cue.TowardEnd();
    }

    // ---------------------------------------------------------------- the Relay's own light in the dark it makes
    const float FillIntensity = 1.6f, FillRange = 2.4f;
    static readonly Color FillColour = new Color(.78f, .86f, 1f);
    Light fill;
    float fillDark;

    void FillTick(bool on, Vector3 rp, float dt)
    {
        if (!on || body == null)
        {
            fillDark = 0f;
            if (fill != null) fill.enabled = false;
            return;
        }
        if (fill == null)
        {
            var go = new GameObject("FrontRoomsWarnLook lens light");
            go.transform.SetParent(transform, false);
            fill = go.AddComponent<Light>();
            fill.type = LightType.Point;
            fill.shadows = LightShadows.None;
            fill.color = FillColour;
            fill.range = FillRange;
        }
        var own = map.LampLevel(map.CellOf(rp));
        var dark = 1f - Mathf.Clamp01(Mathf.Max(0f, own) / .5f);
        fillDark += (dark - fillDark) * (1f - Mathf.Exp(-dt));
        fill.enabled = fillDark > .01f && body.isActiveAndEnabled;
        fill.transform.position = body.LensWorld + body.LensDirWorld * .25f;
        fill.intensity = FillIntensity * fillDark * Mathf.Max(.5f, FrontRoomsWarnTuning.Active.relayGlow);      // (never less than it takes to see it: RULES 11)
    }

    // the light it carries: the strongest lit one under its rig
    Light[] rigLights;
    float rigLightsAt;

    bool RelayLight(out Vector3 at, out float level)
    {
        at = Vector3.zero;
        level = 0f;
        if (rig == null || !(haveA || staged)) return false;
        if (rigLights == null || clock >= rigLightsAt) { rigLights = rig.GetComponentsInChildren<Light>(true); rigLightsAt = clock + 2f; }
        foreach (var l in rigLights)
        {
            if (l == null || !l.isActiveAndEnabled || l.type == LightType.Directional || l.intensity <= level) continue;
            level = l.intensity;
            at = l.transform.position;
        }
        if (level <= 0f) return false;
        level = Mathf.Clamp(level * .5f, .3f, 1.5f);
        return true;
    }
}
