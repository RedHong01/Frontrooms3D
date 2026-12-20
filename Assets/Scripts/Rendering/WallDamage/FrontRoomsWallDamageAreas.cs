using System;
using System.Collections;
using System.Collections.Generic;
using System.Threading.Tasks;
using FrontRooms.Map;
using UnityEngine;
using UnityEngine.Rendering;

/// <summary>
/// Where the Relay has been, the paper is off, and in the office the paint: Red 2026-12-20, 「在怪物去过的地方，如果玩家再回来，就会发现它整个区域的墙纸都会随机的大面积的脱落…如果是怪物巡逻
/// 过的地方的话，可能再回去就没有什么好处了」, and 「玩家就是3番5次去到同一个区域的话，它最终会脱落到整个屋子就是只有原始的墙面，没有任何的墙纸」.
/// - An area is a room as the map knows it (FrontRoomsMapWorld.RoomCells: it ends at every doorway). One the Relay has walked in for WalkedFor s
///   is marked. While the player is away from it and can see none of it, its walls lose their paper at random, by the roll (Level 0), or their
///   paint, in ragged patches (Office). Other zones keep their walls.
/// - Levels: the first time he comes back about 55 % is bare, then 75 %, 90 %, and from the fourth visit on all of it: the bare board in the whole
///   room. A step counts when he has been in the room as it stands and has left it again. What was bare stays bare.
/// - Honest: a room that still holds something he needs keeps its paper (Needed). Nothing leaves the game; only the walls speak (Red, asked:
///   「只用墙纸提示」).
/// - The bare board has no print, so it shows none of the arrows; the warning look draws it plain black.
/// How: a mesh a chunk (FrontRoomsWallDamageSkin, on a worker) 0.5 mm in front of the wall's own paper, and one of the room's walls with a recording's
/// end on it (FrontRoomsWallDamage.HangIn: strips hanging, a roll on the floor). Nothing moves and nothing is computed while it stands.
/// A chunk that streams out hides its part and shows it again; one that shifts (other walls) is stripped again; a new floor forgets everything.
/// The switch is FrontRoomsWallDamage.On. Phones: the bare board alone, no loose edges. WebGL: off.
/// </summary>
public sealed class FrontRoomsWallDamageAreas : MonoBehaviour
{
    /// <summary>The share of a room's rolls that have come off at each level (some tear, so about 55, 75, 90 and 100 % of the wall is bare).</summary>
    public static readonly float[] Share = { 0f, .66f, .85f, .95f, 1.01f };
    /// <summary>The same for the office's paint, by area.</summary>
    public static readonly float[] PaintShare = { 0f, .55f, .75f, .92f, 1.01f };
    /// <summary>The Relay must have been in a room this long, in all (s); the player must have been in it this long for a step (s).</summary>
    public const float WalkedFor = 1.5f, VisitFor = 2f;
    const float Every = .25f, Away = 5f, HangWithin = 2.5f;
    static readonly GridCoord[] Steps = { new GridCoord(1, 0), new GridCoord(-1, 0), new GridCoord(0, 1), new GridCoord(0, -1) };

    // What is bare of a room in one chunk: that chunk's walls.
    sealed class Part
    {
        public GridCoord chunk;
        public GameObject go;
        public Mesh mesh;
        public int walls;                     // the chunk's walls it was cut from (Walls)
        public int glass = -1;                // for the traced reflections in windows (Macs): its handle
        public List<GridCoord> cells;         // its room's, as it was then
    }

    sealed class Room
    {
        public readonly List<GridCoord> cells = new List<GridCoord>();
        public readonly List<Part> parts = new List<Part>();
        public GridCoord min, max;
        public float visited, notBefore;
        public int shown;                     // the level its parts show
        public bool dirty;                    // it is to be stripped (further)
        public readonly List<Vector3> touched = new List<Vector3>();      // only at these places it is to be cut anew, as bare as it is
        public bool open;                     // it runs on into a chunk that is not built: what lies there is not known, so it waits
        public bool gone;                     // the map round it has changed: it is asked for again
        public readonly List<GridCoord> missing = new List<GridCoord>();      // chunks that were not built when it was stripped, with a wall of its
    }

    // Kept by the cell for the whole floor: rooms are only how the map stands now.
    struct Wear
    {
        public float walked;                  // how long the Relay has been there (s)
        public int level;
    }

    public static FrontRoomsWallDamageAreas Current { get; private set; }

    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.SubsystemRegistration)]
    static void Boot()
    {
        Current = null;
        CollisionForTools = false;
        FrontRooms3DGame.MapRunStarted -= OnMapRunStarted;
#if !UNITY_WEBGL || UNITY_EDITOR
        if (FrontRoomsWallDamage.On) FrontRooms3DGame.MapRunStarted += OnMapRunStarted;
#endif
    }

    static void OnMapRunStarted(FrontRoomsMapWorld map, FrontRoomsMapHunter relay)
    {
        if (map == null) return;
        var a = map.GetComponent<FrontRoomsWallDamageAreas>();
        if (a == null) a = map.gameObject.AddComponent<FrontRoomsWallDamageAreas>();
        a.Bind(map, relay);
    }

    FrontRoomsMapWorld world;
    FrontRoomsMapHunter hunter;
    FrontRooms3DGame game;
    FrontRoomsMapCache floor;
    readonly Material[] boards = new Material[2], backs = new Material[2];      // the paper's, the paint's
    MaterialPropertyBlock block;
    Coroutine stripping;
    Task cutting;                                // the worker that has the skin's lists
    bool bound, paused, incomplete, told;        // told: the tracer has been given a part in this look
    float next, strippingSince;
    int turn, check, sheets;
    readonly FrontRoomsWallDamageSkin skin = new FrontRoomsWallDamageSkin();
    readonly Dictionary<GridCoord, Wear> wear = new Dictionary<GridCoord, Wear>();
    readonly Dictionary<GridCoord, Room> rooms = new Dictionary<GridCoord, Room>(), before = new Dictionary<GridCoord, Room>();      // by the cell
    readonly List<Room> list = new List<Room>(), gone = new List<Room>();
    readonly List<(GridCoord chunk, FrontRoomsWallDamageSkin.Stretch stretch)> bared = new List<(GridCoord, FrontRoomsWallDamageSkin.Stretch)>();
    readonly List<Part> old = new List<Part>();                                          // of rooms that have changed since: they stay until the new ones are done
    readonly HashSet<GridCoord> changed = new HashSet<GridCoord>();                      // chunks built or shifted since the last look
    readonly List<GridCoord> seeds = new List<GridCoord>();
    static readonly RaycastHit[] hits = new RaycastHit[24];
    readonly List<Part> coming = new List<Part>();
    readonly List<GridCoord> chunks = new List<GridCoord>(), asked = new List<GridCoord>();
    readonly List<Vector3> spots = new List<Vector3>();
    readonly HashSet<Vector3Int> near = new HashSet<Vector3Int>();
    readonly Dictionary<Material, Material> prints = new Dictionary<Material, Material>();
    readonly Plane[] planes = new Plane[6];
    static readonly int TileId = Shader.PropertyToID("_TileSize"), BaseId = Shader.PropertyToID("_BaseMap"), SheetId = Shader.PropertyToID("_SheetParams"),
        SnapId = Shader.PropertyToID("_FR_PlanarSnap"), CeilingId = Shader.PropertyToID("_CeilingHeight"), MeshUvId = Shader.PropertyToID("_MeshUV");

    /// <summary>Rooms stripped now.</summary>
    public int Stripped { get { var k = 0; foreach (var r in list) if (r.parts.Count > 0) k++; return k; } }
    /// <summary>How far the room of this cell is stripped: 1 to 4 (4: no paper or paint left), 0 while its walls are whole, or it has none that could be
    /// bare. The codex reads it when the player walks into a room (FrontRoomsCodexWatch).</summary>
    public int LevelAt(GridCoord cell) => bound && rooms.TryGetValue(cell, out var r) && r.parts.Count > 0 ? r.shown : 0;
    /// <summary>The main thread's longest slice so far, and where it was (ms; tools).</summary>
    public float WorstMs { get; private set; }
    public string WorstAt { get; private set; } = "";
    public void ResetMeter() { WorstMs = 0f; WorstAt = ""; worst.Clear(); }
    /// <summary>The longest of each kind of slice so far (tools).</summary>
    public string WorstForTools
    {
        get
        {
            var all = "";
            foreach (var k in worst) all += (all.Length > 0 ? ", " : "") + k.Key + " " + k.Value.ToString("0.00");
            return all;
        }
    }
    readonly Dictionary<string, float> worst = new Dictionary<string, float>();
    /// <summary>Tools: cut from the chunks' collision in the Editor too, as on a phone.</summary>
    public static bool CollisionForTools { get; set; }
    /// <summary>The loose edges and scraps: not on phones.</summary>
    static bool Detail => !FrontRoomsHandheld.Active && !CollisionForTools;

    void Bind(FrontRoomsMapWorld map, FrontRoomsMapHunter relay)
    {
        Unbind();
        world = map;
        hunter = relay;
        game = map.GetComponentInParent<FrontRooms3DGame>();
        floor = map.Cache;
        bound = true;
        block = new MaterialPropertyBlock();
        Current = this;
        world.ChunkShifted += OnChunkShifted;
        world.ChunkBuiltAt += OnChunkBuilt;
        FrontRooms3DGame.MapRunEnded += Unbind;
        FrontRooms3DGame.Paused += OnPaused;
        FrontRooms3DGame.FloorChanged += OnFloorChanged;
    }

    void Unbind()
    {
        if (!bound) return;
        bound = false;
        if (world != null)
        {
            world.ChunkShifted -= OnChunkShifted;
            world.ChunkBuiltAt -= OnChunkBuilt;
        }
        FrontRooms3DGame.MapRunEnded -= Unbind;
        FrontRooms3DGame.Paused -= OnPaused;
        FrontRooms3DGame.FloorChanged -= OnFloorChanged;
        Forget();
        foreach (var m in prints.Values) if (m != null) Destroy(m);
        prints.Clear();
        if (Current == this) Current = null;
        world = null;
        hunter = null;
    }

    void OnDestroy() => Unbind();

    void OnPaused(bool on) => paused = on;

    // At once: the last floor's bare walls must not stand for one picture of the next.
    void OnFloorChanged(FrontRoomsMapWorld map, FrontRoomsMapHunter relay, int number)
    {
        if (map != world) return;
        floor = world.Cache;
        Forget();
    }

    void Forget()
    {
        if (stripping != null) StopCoroutine(stripping);
        stripping = null;
        Drop(coming);
        Drop(old);
        foreach (var r in list) Drop(r.parts);
        list.Clear();
        rooms.Clear();
        wear.Clear();
        changed.Clear();
        bared.Clear();
    }

    static void Drop(List<Part> parts)
    {
        foreach (var p in parts) Drop(p);
        parts.Clear();
    }

    static void Drop(Part p)
    {
        if (p.glass >= 0) FrontRoomsGlassRT.Unregister(p.glass);
        if (p.go != null) Destroy(p.go);
        if (p.mesh != null) Destroy(p.mesh);
    }

    // The chunk is about to be built with other walls (it is not built now): what was bare there goes with the old ones.
    void OnChunkShifted(GridCoord chunk) => Changed(chunk, true);

    void OnChunkBuilt(GridCoord chunk) => Changed(chunk, false);

    void Changed(GridCoord chunk, bool shifted)
    {
        changed.Add(chunk);
        foreach (var r in list)
        {
            if (!shifted && r.missing.Remove(chunk)) r.dirty = true;
            r.dirty |= Lose(r.parts);
        }
        Lose(old);
        if (shifted) for (var i = bared.Count - 1; i >= 0; i--) if (bared[i].chunk == chunk) bared.RemoveAt(i);

        bool Lose(List<Part> parts)
        {
            var lost = false;
            for (var i = parts.Count - 1; i >= 0; i--)
            {
                if (parts[i].chunk != chunk || !shifted && parts[i].walls == Walls(chunk)) continue;
                Drop(parts[i]);
                parts.RemoveAt(i);
                lost = true;
            }
            return lost;
        }
    }

    // The walls a chunk builds (its cells' east and north edges), as one number: they can change without a shift, as when the start area is given
    // back and its outer walls go.
    int Walls(GridCoord chunk)
    {
        var o = MapGrid.ChunkOrigin(chunk);
        var h = 17;
        unchecked
        {
            for (var y = 0; y < MapGrid.ChunkCells; y++)
                for (var x = 0; x < MapGrid.ChunkCells; x++)
                {
                    var c = new GridCoord(o.x + x, o.y + y);
                    h = h * 31 + (int)world.EffectiveEdge(c, new GridCoord(c.x + 1, c.y));
                    h = h * 31 + (int)world.EffectiveEdge(c, new GridCoord(c.x, c.y + 1));
                }
        }
        return h;
    }

    // ---------- rooms ----------

    Room At(GridCoord cell, bool make)
    {
        if (rooms.TryGetValue(cell, out var r) || !make) return r;
        if (!world.IsBuilt(cell)) return null;
        r = new Room { min = cell, max = cell };
        world.RoomCells(cell, r.cells);
        for (var i = r.cells.Count - 1; i >= 0; i--)
        {
            var c = r.cells[i];
            if (rooms.ContainsKey(c)) { r.cells.RemoveAt(i); continue; }           // (a hall of more cells than a room is asked for)
            rooms[c] = r;
            r.min = new GridCoord(Mathf.Min(r.min.x, c.x), Mathf.Min(r.min.y, c.y));
            r.max = new GridCoord(Mathf.Max(r.max.x, c.x), Mathf.Max(r.max.y, c.y));
            foreach (var step in Steps) r.open |= RunsOn(c, new GridCoord(c.x + step.x, c.y + step.y));
        }
        if (r.cells.Count == 0) return null;
        list.Add(r);
        return r;
    }

    // Into a chunk that is not built: the seed's border rule says what will stand there.
    bool RunsOn(GridCoord c, GridCoord n) => !world.IsChunkBuiltAt(n) && world.SheetEdge(c, n) == EdgeKind.Open;

    static bool Touches(Room r, GridCoord chunk)
    {
        var o = MapGrid.ChunkOrigin(chunk);
        if (r.max.x < o.x - 1 || r.min.x > o.x + MapGrid.ChunkCells || r.max.y < o.y - 1 || r.min.y > o.y + MapGrid.ChunkCells) return false;
        foreach (var c in r.cells)
            if (c.x >= o.x - 1 && c.x <= o.x + MapGrid.ChunkCells && c.y >= o.y - 1 && c.y <= o.y + MapGrid.ChunkCells) return true;
        return false;
    }

    // Chunks were built or shifted: the rooms that touch them are worked out again from the cells that are worn. One that came out as it was keeps its
    // parts; of the others the parts stay, where their walls do, until the new rooms are stripped.
    void Renew()
    {
        gone.Clear();
        seeds.Clear();
        before.Clear();
        for (var i = list.Count - 1; i >= 0; i--)
        {
            var r = list[i];
            var touched = false;
            foreach (var chunk in changed) touched |= Touches(r, chunk);
            if (!touched) continue;
            list.RemoveAt(i);
            gone.Add(r);
            r.gone = true;
            foreach (var c in r.cells)
            {
                rooms.Remove(c);
                before[c] = r;
                if (wear.ContainsKey(c)) seeds.Add(c);
            }
        }
        foreach (var chunk in changed)
        {
            if (!world.ChunkBuilt(chunk)) continue;
            var o = MapGrid.ChunkOrigin(chunk);
            for (var q = 0; q < MapGrid.ChunkCells * MapGrid.ChunkCells; q++)
            {
                var c = new GridCoord(o.x + q % MapGrid.ChunkCells, o.y + q / MapGrid.ChunkCells);
                if (wear.ContainsKey(c)) seeds.Add(c);
            }
        }
        changed.Clear();
        foreach (var seed in seeds)
        {
            if (rooms.ContainsKey(seed)) continue;
            var r = At(seed, true);
            if (r == null) continue;
            Room was = null;
            var same = true;
            foreach (var c in r.cells)
            {
                if (!before.TryGetValue(c, out var b) || was != null && b != was) { same = false; break; }
                was = b;
            }
            if (same && was != null && was.cells.Count == r.cells.Count)
            {
                r.parts.AddRange(was.parts);
                was.parts.Clear();
                r.missing.AddRange(was.missing);
                r.touched.AddRange(was.touched);
                r.shown = was.shown;
                r.visited = was.visited;
                r.dirty = was.dirty;
            }
            r.dirty |= LevelOf(r) != r.shown;
        }
        foreach (var r in gone) old.AddRange(r.parts);
        before.Clear();
    }

    // A room's level from its cells': the Relay was in any of it, 1; more when at least half of it has come that far.
    int LevelOf(Room r)
    {
        var level = 0;
        for (var k = Share.Length - 1; k > 1 && level == 0; k--)
        {
            var n = 0;
            foreach (var c in r.cells) if (wear.TryGetValue(c, out var w) && w.level >= k) n++;
            if (2 * n >= r.cells.Count) level = k;
        }
        if (level == 0) foreach (var c in r.cells) if (wear.TryGetValue(c, out var w) && w.level > 0) return 1;
        return level;
    }

    void Wears(Room r, int level)
    {
        foreach (var c in r.cells)
        {
            wear.TryGetValue(c, out var w);
            w.level = level;
            wear[c] = w;
        }
        r.dirty = r.shown != level;
    }

    // The room of this cell, stripped but not to the last, is to be cut again at this place: a recording has gone from there, or something hangs there now.
    void Recut(GridCoord cell, Vector3 at, Vector3 along, float half)
    {
        if (!bound || !rooms.TryGetValue(cell, out var r) || r.parts.Count == 0 || r.shown >= Share.Length - 1) return;
        for (var k = -1; k <= 1; k++) r.touched.Add(at + along * (half * k));
    }

    /// <summary>A recording that stood on a wall of this cell was taken for another wall. In a stripped room its stretch stays bare.</summary>
    public void Released(GridCoord cell, FrontRoomsWallDamageSkin.Stretch stretch)
    {
        if (!bound || !rooms.TryGetValue(cell, out var r) || r.parts.Count == 0) return;
        bared.Add((MapGrid.ChunkOf(cell), stretch));
        Recut(cell, stretch.origin + stretch.normal * .3f + Vector3.up * 1.3f, stretch.along, stretch.half);
    }

    /// <summary>Tools and tests: the room of this cell counts as walked in, with the player having come back so often.</summary>
    public void MarkForTools(GridCoord cell, int level)
    {
        var r = At(cell, true);
        if (r != null) Wears(r, Mathf.Clamp(level, 1, Share.Length - 1));
    }

    /// <summary>Tools: the level the room of this cell is to have the next time (0: the Relay has not walked there); whether it is kept as it is.</summary>
    public int MarkedForTools(GridCoord cell) => rooms.TryGetValue(cell, out var r) ? LevelOf(r) : 0;
    public bool NeededForTools(GridCoord cell)
    {
        var r = At(cell, true);
        return r == null || r.open || Needed(r);
    }

    static bool OnTheMap(HunterState s) => s != HunterState.Away && s != HunterState.Arrive && s != HunterState.Dormant;

    Camera Eye() => game != null && game.BackdropCamera != null ? game.BackdropCamera : Camera.main;

    void LateUpdate()
    {
        if (!bound || paused || world == null || Time.time < next) return;
        next = Time.time + Every;
        var t0 = Time.realtimeSinceStartupAsDouble;
        Look();
        Meter(t0, "look");
    }

    void Meter(double t0, string at)
    {
        var ms = (float)((Time.realtimeSinceStartupAsDouble - t0) * 1000.0);
        if (!worst.TryGetValue(at, out var most) || ms > most) worst[at] = ms;
        if (ms <= WorstMs) return;
        WorstMs = ms;
        WorstAt = at;
    }

    // Four times a second: where the Relay walks, where the player is, and the next room to strip.
    void Look()
    {
        if (world.Cache != floor)
        {
            floor = world.Cache;
            Forget();
        }
        var cam = Eye();
        if (cam == null || floor == null) return;
        var t0 = Time.realtimeSinceStartupAsDouble;
        if (changed.Count > 0)
        {
            Renew();
            Meter(t0, "renew");
        }
        if (hunter != null && hunter.Released && OnTheMap(hunter.State))
        {
            var cell = world.CellOf(hunter.Position);
            var r = At(cell, true);
            if (r != null)
            {
                wear.TryGetValue(cell, out var w);
                w.walked += Every;
                wear[cell] = w;
                if (w.level == 0 && LevelOf(r) == 0)
                {
                    var walked = 0f;
                    foreach (var c in r.cells) if (wear.TryGetValue(c, out var v)) walked += v.walked;
                    if (walked >= WalkedFor) Wears(r, 1);
                }
            }
        }
        Meter(t0, "relay");
        told = false;
        var eye = cam.transform.position;
        var here = At(world.CellOf(eye), false);
        t0 = Time.realtimeSinceStartupAsDouble;
        foreach (var r in list)
        {
            r.dirty |= Follow(r.parts);
            if (r == here)
            {
                r.visited += Every;
                continue;
            }
            // he has been in it, stripped as it was, and has left: the next time more is gone
            if (r.visited >= VisitFor && r.shown > 0 && !r.dirty && r.shown < Share.Length - 1) Wears(r, r.shown + 1);
            r.visited = 0f;
        }
        Follow(old);
        Meter(t0, "follow");
        // a lost player's sheet was hung or moved: the room it hangs in is cut again, without loose edges round it
        var director = game != null ? game.SheetDirector : null;
        var hung = director != null ? director.Hung + director.Moved + director.Rehung : 0;
        if (hung != sheets)
        {
            sheets = hung;
            if (director != null && director.Live != null)
            {
                var at = director.Live.input;
                Recut(director.Live.spot.cell, at.position + at.rotation * Vector3.forward * .1f, at.rotation * Vector3.right, .24f);
            }
        }
        if (stripping != null)
        {
            // it ends by itself within seconds; one that failed in the middle must not keep the others waiting for good
            if (incomplete || Time.time - strippingSince < 30f) return;
            StopCoroutine(stripping);
            stripping = null;
            Drop(coming);
        }
        if (list.Count == 0) return;
        GeometryUtility.CalculateFrustumPlanes(cam, planes);
        t0 = Time.realtimeSinceStartupAsDouble;
        var went = TakeDown(here, eye);
        Meter(t0, "take down");
        if (went) return;
        t0 = Time.realtimeSinceStartupAsDouble;
        for (var i = 0; i < list.Count; i++)
        {
            turn = (turn + 1) % list.Count;
            var r = list[turn];
            if (!r.dirty && r.touched.Count == 0 || r.open || Time.time < r.notBefore || !Built(r)) continue;
            // only a place of it changes: the rest comes out as it stands, so only that place must be out of sight
            var go = !r.dirty ? Unseen(r.touched, eye) : r != here && Unseen(r, eye) && !Needed(r);
            Meter(t0, "ask");
            if (go) stripping = StartCoroutine(Strip(r, !r.dirty));
            else if (r == here) continue;
            return;                                     // one room a look; asked again in its turn: it may be out of sight, or its key taken, by then
        }
    }

    // A part stands while its chunk does. One whose chunk has been gone so long that it can only come back shifted is let go (true).
    bool Follow(List<Part> parts)
    {
        var lost = false;
        for (var i = parts.Count - 1; i >= 0; i--)
        {
            var p = parts[i];
            if (world.ChunkGone(p.chunk))
            {
                Drop(p);
                parts.RemoveAt(i);
                lost = true;
                continue;
            }
            if (p.go.activeSelf != world.ChunkBuilt(p.chunk)) p.go.SetActive(!p.go.activeSelf);
            // the tracer of window reflections (Macs) knows the chunks' walls by itself, not these: a pane would still show the paper. One a look: it takes
            // the mesh from the graphics card, and for that the main thread waits until the render thread has caught up (up to 4 ms).
            if (p.glass >= 0 || told || !FrontRoomsGlassRT.Supported || FrontRoomsGlassRT.Quality == FrontRoomsGlassRTQuality.Off) continue;
            var t0 = Time.realtimeSinceStartupAsDouble;
            p.glass = FrontRoomsGlassRT.Register(p.go.GetComponent<MeshRenderer>(), FrontRoomsGlassRTFlags.None);
            told = p.glass >= 0;
            Meter(t0, "glass");
        }
        return lost;
    }

    // Two things go back, never before his eyes: a room that holds the EXIT, the station or a Run! room after all (the map was planned again round it),
    // and parts of rooms that are no more, once every room in their place is done. One a look. True: something went.
    bool TakeDown(Room here, Vector3 eye)
    {
        check = (check + 1) % list.Count;
        var r = list[check];
        if (r.parts.Count > 0 && r != here && Holds(r) && Unseen(r, eye))
        {
            Drop(r.parts);
            r.shown = 0;
            r.dirty = true;
            if (FrontRoomsWallDamage.Current != null) FrontRoomsWallDamage.Current.ReleaseIn(r.cells);
            return true;
        }
        for (var i = old.Count - 1; i >= 0; i--)
        {
            var p = old[i];
            if (!world.ChunkBuilt(p.chunk)) continue;
            var done = true;
            Room kept = null;
            foreach (var c in p.cells)
            {
                done = world.IsBuilt(c);
                if (!done) break;
                if (!rooms.TryGetValue(c, out var q) || !q.dirty || q == kept) continue;
                done = q != here && Needed(q) && Unseen(q, eye);             // one that keeps its walls now: they go back while he is away
                if (!done) break;
                kept = q;
            }
            if (!done) continue;
            Drop(p);
            old.RemoveAt(i);
            return true;
        }
        return false;
    }

    bool Built(Room r)
    {
        foreach (var c in r.cells) if (!world.IsChunkBuiltAt(c)) return false;
        return r.cells.Count > 0;
    }

    /// <summary>
    /// The one place that says whether a room still holds something for the player (Red 2026-12-20, asked whether rewards should leave a patrolled
    /// area: 「只用墙纸提示」: nothing leaves, only the walls speak, so they must never lie): the start, X and the EXIT with what surrounds it, the
    /// station, a Run! room, his phone where he set it down, a zone's key that still lies there, an office's terminal (its floor plan and memos).
    /// </summary>
    bool Needed(Room r)
    {
        if (Holds(r)) return true;
        var phone = world.PhoneSetObject;
        if (phone != null && phone.activeInHierarchy && r.cells.Contains(world.CellOf(phone.transform.position))) return true;
        // no zone key is made on a floor whose one key hangs in its station, though the map's data keeps every key's place
        var keys = !world.FloorKeyRule && !world.ZoneKeysOff;
        asked.Clear();
        foreach (var c in r.cells) if (!asked.Contains(MapGrid.ChunkOf(c))) asked.Add(MapGrid.ChunkOf(c));
        foreach (var at in asked)
        {
            if (!floor.TryGetGenerated(at, out var chunk)) continue;
            if (keys && chunk.hasKey && !world.HasKeyFor(chunk.ownZone.id) && r.cells.Contains(chunk.keySpot ? chunk.keyCell : chunk.keySiteCell)) return true;
            if (!FrontRoomsMapWorld.OfficeTerminals || chunk.ownZone.theme != ZoneTheme.Office) continue;
            var desk = world.OfficeTerminalSpotOf(chunk);
            if (desk.valid && r.cells.Contains(desk.cell)) return true;
        }
        return false;
    }

    // What the map itself put there.
    bool Holds(Room r)
    {
        foreach (var c in r.cells) if (world.IsReserved(c) || world.InExitApproach(c) || world.InStation(c) || world.RunRoomAt(c) != null) return true;
        return false;
    }

    // He is not near it and can see none of it: every cell is out of the picture, or hidden behind walls.
    bool Unseen(Room r, Vector3 eye)
    {
        foreach (var c in r.cells)
        {
            var p = world.CellCenter(c) + Vector3.up * 1.3f;
            if (Vector3.Distance(p, eye) < Away) return false;
            if (!GeometryUtility.TestPlanesAABB(planes, new Bounds(p, new Vector3(3.4f, 2.8f, 3.4f)))) continue;
            for (var k = 0; k < 3; k++)
            {
                var side = Vector3.Cross(Vector3.up, (p - eye).normalized) * (k == 0 ? 0f : k == 1 ? 1.2f : -1.2f);
                if (!Hidden(eye, p + side)) return false;
            }
        }
        return true;
    }

    // The same, asked of the very stretches that change (behind a wall they may be close).
    bool Unseen(List<Vector3> at, Vector3 eye)
    {
        foreach (var p in at)
        {
            var inside = true;
            foreach (var plane in planes) inside &= plane.GetDistanceToPoint(p) > -1f;
            if (inside && !Hidden(eye, p)) return false;
        }
        return true;
    }

    // Behind a wall or a shut door. Not behind glass (a window, a door's light), nor behind furniture: what stands above it would be seen.
    bool Hidden(Vector3 eye, Vector3 at) => Hidden(world, eye, at);

    internal static bool Hidden(FrontRoomsMapWorld world, Vector3 eye, Vector3 at)
    {
        var d = at - eye;
        var far = d.magnitude;
        if (far < .05f) return false;
        var n = Physics.RaycastNonAlloc(eye, d / far, hits, far, ~0, QueryTriggerInteraction.Ignore);
        for (var i = 0; i < n; i++)
        {
            var c = hits[i].collider;
            if (world.IsArchitecture(c) && !world.IsWindowCollider(c) && !FrontRoomsDoorLite.PassesPlayerSight(c, hits[i].point)) return true;
        }
        return false;
    }

    // ---------- stripping a room ----------

    IEnumerator Strip(Room r, bool place)
    {
        strippingSince = Time.time;
        yield return null;                               // never over before `stripping` holds it
        while (cutting != null && !cutting.IsCompleted) yield return null;      // a strip that was stopped may still be at work
        var level = LevelOf(r);
        place &= level == r.shown;                       // it has come further meanwhile: all of it changes
        var last = level >= Share.Length - 1;
        var theme = world.ZoneOf(r.cells[0]).theme;
        var kind = theme == ZoneTheme.Level0 ? 0 : theme == ZoneTheme.Office ? 1 : -1;
        var wall = world.WallPaperOf(r.cells[0]);
        if (level == 0 || kind < 0 || wall == null)
        {
            r.shown = level;                             // a zone whose walls stay
            r.dirty = false;
            stripping = null;
            yield break;
        }
        if (boards[kind] == null)
        {
            var ask = Resources.LoadAsync<Material>(kind == 0 ? "WallDamage/paper_under" : "WallDamage/office_bare");
            yield return ask;
            var askBack = Resources.LoadAsync<Material>(kind == 0 ? "WallDamage/paper_back" : "WallDamage/office_film");
            yield return askBack;
            boards[kind] = ask.asset as Material;
            backs[kind] = askBack.asset as Material;
            if (boards[kind] == null || backs[kind] == null)
            {
                Debug.LogWarning("[FrontRoomsWallDamage] Resources/WallDamage is not complete: no room is stripped");
                incomplete = true;                       // and none is tried again
                yield break;
            }
        }
        // one of its walls gets strips that hang and a roll on the floor; the loose edges then stay clear of it
        var damage = FrontRoomsWallDamage.Current;
        if (!last && damage != null && r.parts.Count == 0 && !BareAlready(r) && damage.HangIn(r.cells))        // a recording's wall has paper on it
        {
            for (var until = Time.time + HangWithin; Time.time < until && damage.HangingIn(r.cells);) yield return null;
            damage.GiveUpIn(r.cells);
        }
        chunks.Clear();
        skin.ceilings.Clear();
        skin.lined.Clear();
        r.missing.Clear();
        foreach (var c in r.cells)
        {
            var zone = world.ZoneOf(c);
            if (zone.theme != theme) continue;
            foreach (var step in Steps)
            {
                var n = new GridCoord(c.x + step.x, c.y + step.y);
                var edge = world.EffectiveEdge(c, n);
                if (edge == EdgeKind.Door || edge == EdgeKind.Window) skin.lined.Add((c, n));
            }
            skin.ceilings[c] = world.transform.position.y + MapGrid.CeilingHeight(zone.height);
            // an edge is built by the cell west or south of it
            AddChunk(c);
            AddChunk(new GridCoord(c.x - 1, c.y));
            AddChunk(new GridCoord(c.x, c.y - 1));
        }
        skin.keep.Clear();
        if (damage != null) damage.StretchesInto(skin.keep);
        var walls = damage != null ? damage.Broken : 0;
        skin.bared.Clear();
        foreach (var b in bared) skin.bared.Add(b.stretch);
        Hanging();
        skin.toMap = world.transform.worldToLocalMatrix;
        skin.floorY = world.transform.position.y;
        skin.paint = kind == 1;
        skin.before = Share[level - 1];
        skin.share = kind == 1 ? PaintShare[level] : Share[level];
        skin.seed = floor.Generator.Seed;
        skin.scraps = last ? 0 : 4 - level;
        skin.detail = Detail;
        spots.Clear();
        near.Clear();
        Drop(coming);
        var ceiling = 0f;
        foreach (var y in skin.ceilings.Values) ceiling = Mathf.Max(ceiling, y);
        skin.top = ceiling;
        for (var i = 0; i < chunks.Count; i++)
        {
            yield return null;
            var root = world.ChunkRoot(chunks[i]);
            if (root == null)
            {
                // only a neighbour's wall: it is stripped when it stands; a chunk of the room itself has gone: another time
                r.missing.Add(chunks[i]);
                r.gone |= !Built(r);
                if (r.gone) break;
                continue;
            }
            var t0 = Time.realtimeSinceStartupAsDouble;
            var paper = Gather(root.transform, kind == 1 ? wall : null);
            Meter(t0, "gather");
            if (skin.used == 0) continue;
            cutting = Task.Run(skin.Cut);
            while (!cutting.IsCompleted) yield return null;
            if (cutting.IsFaulted)
            {
                Debug.LogException(cutting.Exception);
                r.dirty = false;
                Drop(coming);
                stripping = null;
                yield break;
            }
            if (skin.triangles[0].Count == 0) continue;
            t0 = Time.realtimeSinceStartupAsDouble;
            coming.Add(Make(chunks[i], paper, ceiling, kind, r));
            // one of them every 0.7 m or so will do
            foreach (var p in skin.spots) if (near.Add(new Vector3Int(Mathf.RoundToInt(p.x * 1.4f), Mathf.RoundToInt(p.y), Mathf.RoundToInt(p.z * 1.4f)))) spots.Add(p);
            Meter(t0, "mesh");
        }
        // all of it at once, and never before his eyes
        var wait = 0;
        while (true)
        {
            yield return null;
            var cam = Eye();
            // a wall of it has begun to come down meanwhile: another time, round that one
            if (damage != null && damage.Broken != walls) r.gone = r.gone || BrokeIn(r, damage);
            if (cam != null && !r.gone && Built(r))
            {
                var t0 = Time.realtimeSinceStartupAsDouble;
                GeometryUtility.CalculateFrustumPlanes(cam, planes);
                var eye = cam.transform.position;
                var free = place ? Unseen(r.touched, eye) : At(world.CellOf(eye), false) != r && Unseen(r, eye) && Unseen(spots, eye);       // he may have run through it meanwhile
                Meter(t0, "sight");
                if (free) break;
            }
            if (r.gone || ++wait > 60)
            {
                Drop(coming);                            // the map has changed, or he sees some of it now: asked again in its turn
                r.notBefore = Time.time + 3f;
                stripping = null;
                yield break;
            }
        }
        Drop(r.parts);
        var triangles = 0;
        foreach (var p in coming)
        {
            p.go.SetActive(world.ChunkBuilt(p.chunk));
            for (var s = 0; s < p.mesh.subMeshCount; s++) triangles += (int)p.mesh.GetIndexCount(s) / 3;
        }
        r.parts.AddRange(coming);
        coming.Clear();
        r.shown = level;
        r.touched.Clear();
        Wears(r, level);                                 // all its cells have come as far now
        if (last && damage != null) damage.ReleaseIn(r.cells);
        Debug.Log("[FrontRoomsWallDamage] the room of cell " + r.cells[0] + " (" + r.cells.Count + " cells) stripped to level " + level + ": " + spots.Count + " stretches, " + r.parts.Count + " parts, " + triangles + " triangles");
        stripping = null;
    }

    // What hangs on the walls of these chunks and must not be stood in front of: the outlet plates, a lost player's evacuation sheet.
    void Hanging()
    {
        skin.clear.Clear();
        foreach (var set in FrontRoomsWallFixtureSet.Registry)
        {
            if (set == null || !chunks.Contains(set.coord) || !set.transform.IsChildOf(world.transform)) continue;
            for (var i = 0; i < set.fixtures.Count; i++) skin.clear.Add((set.WorldPosition(i), .09f));
        }
        foreach (var chunk in chunks)
        {
            var root = world.ChunkRoot(chunk);
            if (root == null) continue;
            for (var i = 0; i < root.transform.childCount; i++)
            {
                if (!root.transform.GetChild(i).TryGetComponent<FrontRoomsEgressSheet>(out var sheet)) continue;
                if (sheet.Frame != null) skin.clear.Add((sheet.Frame.transform.position, .36f));        // (its own place, not its root's; the frame may still be switched off)
            }
        }
    }

    // Since the stretches were noted a wall of this very room was broken; the number alone may be another room's.
    bool BrokeIn(Room r, FrontRoomsWallDamage damage)
    {
        asked.Clear();
        damage.CellsInto(asked);
        foreach (var c in asked)
        {
            if (!rooms.TryGetValue(c, out var q) || q != r) continue;
            var known = false;
            foreach (var k in skin.keep) known |= world.CellOf(k.origin + k.normal * .6f) == c;
            if (!known) return true;
        }
        return false;
    }

    // Parts of rooms that were there before stand on its walls.
    bool BareAlready(Room r)
    {
        foreach (var p in old) foreach (var c in p.cells) if (rooms.TryGetValue(c, out var q) && q == r) return true;
        return false;
    }

    void AddChunk(GridCoord cell)
    {
        var chunk = MapGrid.ChunkOf(cell);
        if (!chunks.Contains(chunk)) chunks.Add(chunk);
    }

    // The chunk's papered walls (the office: those of this paint), copied for the worker. Phones keep no copy of a wall's mesh the processor can read (FrontRoomsMemoryRelease):
    // there the chunk's collision is cut, the same boxes without the corners' rounds.
    Material Gather(Transform root, Material paint)
    {
        skin.used = 0;
        Material paper = null;
        var sealed_ = CollisionForTools;
        for (var b = 0; b < root.childCount; b++)
        {
            var shell = root.GetChild(b);
            if (!shell.name.StartsWith("Block", StringComparison.Ordinal)) continue;
            for (var i = 0; i < shell.childCount; i++)
            {
                var child = shell.GetChild(i);
                if (!child.TryGetComponent<MeshRenderer>(out var r) || !child.TryGetComponent<MeshFilter>(out var f)) continue;
                var m = r.sharedMaterial;
                if (m == null || f.sharedMesh == null || (paint != null ? m != paint : !m.IsKeywordEnabled("_FR_PRINT"))) continue;
                if (paper == null) paper = m;
                if (sealed_ || !f.sharedMesh.isReadable) sealed_ = true;
                else Take(f.sharedMesh, child);
            }
        }
        if (paper == null) return null;                  // no such wall in this chunk
        if (sealed_)
        {
            skin.used = 0;
            var solid = root.Find("Collision");
            if (solid != null && solid.TryGetComponent<MeshCollider>(out var c) && c.sharedMesh != null && c.sharedMesh.isReadable) Take(c.sharedMesh, solid);
        }
        skin.solid = sealed_;
        if (paint != null) return paper;
        var tile = paper.GetVector(TileId);
        skin.roll = tile.x / Mathf.Max(.001f, paper.GetTextureScale(BaseId).x);
        skin.seam = (paper.GetVector(SheetId).x - paper.GetTextureOffset(BaseId).x) * skin.roll;
        return paper;
    }

    void Take(Mesh mesh, Transform at)
    {
        if (skin.used == skin.shells.Count) skin.shells.Add(new FrontRoomsWallDamageSkin.Shell());
        var s = skin.shells[skin.used++];
        mesh.GetVertices(s.vertices);
        mesh.GetNormals(s.normals);
        mesh.GetTriangles(s.triangles, 0);
        s.toWorld = at.localToWorldMatrix;
    }

    Part Make(GridCoord chunk, Material paper, float ceiling, int kind, Room room)
    {
        const MeshUpdateFlags Quiet = MeshUpdateFlags.DontRecalculateBounds | MeshUpdateFlags.DontValidateIndices | MeshUpdateFlags.DontNotifyMeshUsers | MeshUpdateFlags.DontResetBoneBounds;
        var mesh = new Mesh { name = "Bare walls " + chunk };
        int n = skin.vertices.Count, all = skin.from[3];
        mesh.SetVertexBufferParams(n, FrontRoomsWallDamageSkin.Layout);
        mesh.SetVertexBufferData(skin.points, 0, 0, n, 0, Quiet);
        mesh.SetIndexBufferParams(all, skin.Wide ? IndexFormat.UInt32 : IndexFormat.UInt16);
        if (skin.Wide) mesh.SetIndexBufferData(skin.index32, 0, 0, all, Quiet);
        else mesh.SetIndexBufferData(skin.index16, 0, 0, all, Quiet);
        var loose = all > skin.from[1];
        mesh.subMeshCount = loose ? 3 : 1;
        for (var s = 0; s < mesh.subMeshCount; s++)
            mesh.SetSubMesh(s, new SubMeshDescriptor(skin.from[s], skin.from[s + 1] - skin.from[s]) { vertexCount = n, bounds = skin.bounds }, Quiet);
        mesh.bounds = skin.bounds;
        mesh.UploadMeshData(true);
        var go = new GameObject(mesh.name);
        go.SetActive(false);
        go.transform.SetParent(FrontRoomsWallDamage.SurfacesOf(world), false);
        go.transform.SetPositionAndRotation(Vector3.zero, Quaternion.identity);
        go.AddComponent<MeshFilter>().sharedMesh = mesh;
        var r = go.AddComponent<MeshRenderer>();
        r.shadowCastingMode = ShadowCastingMode.Off;
        r.sharedMaterials = loose ? new[] { boards[kind], PrintOf(paper), backs[kind] } : new[] { boards[kind] };
        block.SetFloat(SnapId, 1f);
        block.SetFloat(CeilingId, ceiling);
        r.SetPropertyBlock(block);
        return new Part { chunk = chunk, go = go, mesh = mesh, walls = Walls(chunk), cells = room.cells };
    }

    // The wall's own paper, drawn by the mesh's planar metres: the print of a loose edge runs on from the wall's.
    Material PrintOf(Material paper)
    {
        if (prints.TryGetValue(paper, out var m)) return m;
        m = new Material(paper) { name = paper.name + " (loose)" };
        m.EnableKeyword("_FR_MESH_UV");
        if (m.HasProperty(MeshUvId)) m.SetFloat(MeshUvId, 1f);
        if (m.HasProperty(SnapId)) m.SetFloat(SnapId, 1f);
        prints[paper] = m;
        return m;
    }
}
