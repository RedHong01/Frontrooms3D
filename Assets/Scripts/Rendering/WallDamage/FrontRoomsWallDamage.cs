using System;
using System.Collections;
using System.Collections.Generic;
using System.Threading.Tasks;
using FrontRooms.Audio;
using FrontRooms.Map;
using UnityEngine;

/// <summary>
/// The walls break where the Relay has stood: the look of its fresh traces (FrontRoomsRelayTraces; RULES.md rule 11, the wall W1) on
/// Level 0's wallpaper. Red 2026-12-20, after the film: 「可以，这个墙纸没问题了。直接进入主项目」. (The office's paint follows; until then an
/// office trace breaks nothing.)
/// - When an area takes a fresh trace (TraceLeft) ONE wall of it gives way: the nearest stretch of paper, four rolls wide and cut on the
///   paper's own seams, that is whole (no opening, casing, sign or furniture, free floor in front). One roll frees its top and hangs,
///   the next comes down whole, the third folds a corner, over about 19 s. It is a recording (FrontRoomsWallDamagePlayer), so it costs
///   next to nothing and starts without a hitch: one made in a 2.4 m room, two in a 2.9 m one, each also mirrored. A Tall hall (5.4 m)
///   has none: its walls stay whole.
/// - Never over an arrow that is turning (FrontRoomsWayCueDriver): such a wall waits until its cells stand still, or is not taken.
/// - It never starts within reach of the player's eyes or of the Relay's body: it waits until they are 0.8 m clear of where the paper falls.
/// - What lies on the floor is gone once the player has seen it and has left: behind walls or 18 m off, out of the picture, for 2 s (Red
///   2026-12-19: 「玩家离开了这个房间整个区域之后，它可能就消散了，只留下剥脱的墙面」). The stripped wall stays, through the trace's ageing
///   too: old wear.
/// - A trace that goes (a new floor, a revisit shift, a re-plan) takes its wall along. A chunk streamed out hides its walls until it is back.
/// - Tiers: desktop full. Phones, and Reduce Motion anywhere: the end only, put up while the player cannot see the wall, and nothing ever
///   moves (phones: without the fallen roll). WebGL players: off.
/// - Sound: Relay/WallDamage (Crack when paper tears, Settle when a roll is down), heard near only, as the Relay's own use of it.
/// <see cref="On"/> is the one switch. Tools and tests: QualityForTools, DamageForTools.
/// Bound like FrontRoomsRelayTraces: a static hook on FrontRooms3DGame.MapRunStarted adds it to the map's object, so what it makes moves
/// with the map's root.
/// </summary>
public sealed class FrontRoomsWallDamage : MonoBehaviour
{
    /// <summary>The one switch: false, and nothing is loaded, listened to or drawn.</summary>
    public const bool On = true;

    static readonly string[] Recordings = { "paper_low_a", "paper_std_a", "paper_std_b" };

    /// <summary>Walls at once, and moving at once; on phones.</summary>
    public const int MaxWalls = 6, MaxMoving = 2, MaxWallsOnPhones = 2;
    /// <summary>A roll's width must be the recording's; the room's height within this of it (m).</summary>
    const float HeightPlay = .05f;
    /// <summary>How clear of where the paper falls the player and the Relay must be when it starts (m).</summary>
    const float Clear = .8f;
    /// <summary>A sign, a poster or a casing on the stretch: anything drawn there this wide or high (m). Outlet plates stay on the bare wall.</summary>
    const float SignSize = .2f;
    /// <summary>A trace's wall is looked for this long at most (s): then that trace breaks none.</summary>
    const float GiveUpAfter = 40f;
    const float LookEvery = .25f, SeenWithin = 20f, LeftBeyond = 18f, LeftFor = 2f, DrawWithin = 45f;
    const float CrackEvery = 2.5f;

    /// <summary>The run's instance (null outside a map run, or switched off).</summary>
    public static FrontRoomsWallDamage Current { get; private set; }
    /// <summary>Tools and tests: -1 the game decides; 0 off, 1 still, 2 full.</summary>
    public static int QualityForTools { get; set; } = -1;

    sealed class Face
    {
        public GridCoord cell, beyond;
        public Vector3 inward;
        public float distance;
    }

    // a trace that still has no wall
    sealed class Wanted
    {
        public FrontRoomsLampCircuits.Key key;
        public float since, notBefore;
        public int next;
        public readonly List<Face> faces = new List<Face>();
        public bool found;
        public FrontRoomsWallFrame frame;
        public Face face;
        public FrontRoomsWallDamageBake fit;         // any recording of that room's height
    }

    sealed class Wall
    {
        public FrontRoomsLampCircuits.Key key;
        public GridCoord cell, beyond;
        public FrontRoomsWallDamagePlayer player;
        public Bounds bounds;
        public bool seen, away, inPicture;
        public float left, look, order;
    }

    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.SubsystemRegistration)]
    static void Boot()
    {
        Current = null;
        QualityForTools = -1;
        FrontRooms3DGame.MapRunStarted -= OnMapRunStarted;
        if (On) FrontRooms3DGame.MapRunStarted += OnMapRunStarted;
    }

    static void OnMapRunStarted(FrontRoomsMapWorld map, FrontRoomsMapHunter relay)
    {
        if (map == null || Tier == 0) return;
        var d = map.GetComponent<FrontRoomsWallDamage>();
        if (d == null) d = map.gameObject.AddComponent<FrontRoomsWallDamage>();
        d.Bind(map);
    }

    /// <summary>0 off, 1 the still end, 2 all of it.</summary>
    static int Tier
    {
        get
        {
            if (!On) return 0;
            if (QualityForTools >= 0) return QualityForTools;
#if UNITY_WEBGL && !UNITY_EDITOR
            return 0;
#else
            return FrontRoomsHandheld.Active || FrontRoomsHandheld.ReduceMotion ? 1 : 2;
#endif
        }
    }

    FrontRoomsMapWorld world;
    FrontRooms3DGame game;
    bool bound, paused, phone;
    float now, lastCrack = float.NegativeInfinity;
    int count;
    Material paper, back, board;
    Transform holder;
    readonly List<FrontRoomsWallDamageBake> bakes = new List<FrontRoomsWallDamageBake>();
    readonly List<FrontRoomsWallDamagePlayer> idle = new List<FrontRoomsWallDamagePlayer>();
    readonly List<Wanted> wanted = new List<Wanted>();
    readonly List<Wall> walls = new List<Wall>();
    readonly List<GridCoord> cells = new List<GridCoord>();
    readonly List<MeshRenderer> drawn = new List<MeshRenderer>();
    readonly Plane[] planes = new Plane[6];
    static readonly int TileId = Shader.PropertyToID("_TileSize"), BaseId = Shader.PropertyToID("_BaseMap"), SheetId = Shader.PropertyToID("_SheetParams");
    FrontRoomsWallDamagePlayer building;
    Coroutine loading;

    /// <summary>Walls broken now; of these, moving.</summary>
    public int Walls => walls.Count;
    public int Moving
    {
        get
        {
            var n = 0;
            foreach (var w in walls) if (!w.player.Still) n++;
            return n;
        }
    }
    /// <summary>Walls broken since the run began; traces that found none.</summary>
    public int Broken { get; private set; }
    public int NotFound { get; private set; }
    /// <summary>The recordings are loaded and a wall of each room height is built ahead.</summary>
    public bool Loaded => bound && loading == null && bakes.Count > 0 && building == null && Next() == null;
    /// <summary>The main thread's time of the last LateUpdate, and the most since <see cref="ResetMeter"/> (ms; tools).</summary>
    public float LastMs { get; private set; }
    public float WorstMs { get; private set; }
    public void ResetMeter() => WorstMs = 0f;
    /// <summary>Tools: a wall's player (0 the oldest).</summary>
    public FrontRoomsWallDamagePlayer PlayerForTools(int i) => i >= 0 && i < walls.Count ? walls[i].player : null;
    public bool SeenForTools(int i) => i >= 0 && i < walls.Count && walls[i].seen;

    // ---------- the run ----------

    public void Bind(FrontRoomsMapWorld map)
    {
        Unbind();
        world = map;
        game = map.GetComponentInParent<FrontRooms3DGame>();
        phone = FrontRoomsHandheld.Active;
        now = 0f;
        bound = true;
        Current = this;
        FrontRoomsRelayTraces.TraceLeft += OnTraceLeft;
        FrontRoomsRelayTraces.TraceRemoved += OnTraceRemoved;
        FrontRooms3DGame.MapRunEnded += Unbind;
        FrontRooms3DGame.Paused += OnPaused;
        world.ChunkShifted += OnChunkShifted;
        loading = StartCoroutine(Load());
    }

    public void Unbind()
    {
        if (!bound) return;
        bound = false;
        if (loading != null) StopCoroutine(loading);
        loading = null;
        FrontRoomsRelayTraces.TraceLeft -= OnTraceLeft;
        FrontRoomsRelayTraces.TraceRemoved -= OnTraceRemoved;
        FrontRooms3DGame.MapRunEnded -= Unbind;
        FrontRooms3DGame.Paused -= OnPaused;
        if (world != null) world.ChunkShifted -= OnChunkShifted;
        wanted.Clear();
        foreach (var w in walls) w.player.Dispose();
        foreach (var p in idle) p.Dispose();
        if (building != null) building.Dispose();
        walls.Clear();
        idle.Clear();
        building = null;
        foreach (var b in bakes) b.Dispose();
        bakes.Clear();
        if (holder != null) Destroy(holder.gameObject);
        holder = null;
        if (Current == this) Current = null;
        world = null;
    }

    void OnDestroy() => Unbind();

    void OnPaused(bool on) => paused = on;

    IEnumerator Load()
    {
        var backAsk = Resources.LoadAsync<Material>("WallDamage/paper_back");
        yield return backAsk;
        var boardAsk = Resources.LoadAsync<Material>("WallDamage/paper_under");
        yield return boardAsk;
        back = backAsk.asset as Material;
        board = boardAsk.asset as Material;
        var paperAsk = Resources.LoadAsync<Material>("Surfaces/L0_Wallpaper");
        yield return paperAsk;
        paper = paperAsk.asset as Material;
        var endOnly = Tier < 2;
        foreach (var name in Recordings)
        {
            if (phone && name == "paper_std_b") continue;         // one of each height is enough for two still walls
            var ask = Resources.LoadAsync<TextAsset>("WallDamage/" + name);
            yield return ask;
            var file = ask.asset as TextAsset;
            if (file == null || paper == null || back == null || board == null)
            {
                Debug.LogWarning("[FrontRoomsWallDamage] Resources/WallDamage is not complete (" + name + "): no wall breaks");
                yield break;
            }
            var bytes = file.bytes;
            Resources.UnloadAsset(file);
            FrontRoomsWallDamageBake bake = null;
#if UNITY_WEBGL && !UNITY_EDITOR
            bake = FrontRoomsWallDamageBake.Parse(bytes, name, endOnly);
#else
            var work = Task.Run(() => FrontRoomsWallDamageBake.Parse(bytes, name, endOnly));
            while (!work.IsCompleted) yield return null;
            if (work.IsFaulted)
            {
                Debug.LogException(work.Exception);
                yield break;
            }
            bake = work.Result;
#endif
            while (!bake.StepUpload()) yield return null;
            bakes.Add(bake);
        }
        holder = new GameObject("Wall damage").transform;
        holder.SetParent(transform, false);
        loading = null;
        Debug.Log("[FrontRoomsWallDamage] on: tier " + Tier + ", " + bakes.Count + " recordings");
    }

    // ---------- traces ----------

    void OnTraceLeft(FrontRoomsRelayTraces.TraceInfo info)
    {
        var traces = FrontRoomsRelayTraces.Current;
        if (!bound || traces == null || Tier == 0) return;
        foreach (var w in walls) if (w.key == info.key) return;       // it broke one here before: that stays
        foreach (var w in wanted) if (w.key == info.key) return;
        traces.TraceCellsOf(info.key, cells);
        Want(info.key, traces.TrailValid ? traces.TrailPosition : info.centre, traces);
    }

    void OnTraceRemoved(FrontRoomsRelayTraces.TraceInfo info)
    {
        for (var i = wanted.Count - 1; i >= 0; i--) if (wanted[i].key == info.key) wanted.RemoveAt(i);
        for (var i = walls.Count - 1; i >= 0; i--) if (walls[i].key == info.key) Release(i);
    }

    void OnChunkShifted(GridCoord chunk)
    {
        for (var i = wanted.Count - 1; i >= 0; i--)
            if (wanted[i].found && (MapGrid.ChunkOf(wanted[i].face.cell) == chunk || MapGrid.ChunkOf(wanted[i].face.beyond) == chunk)) wanted.RemoveAt(i);
        for (var i = walls.Count - 1; i >= 0; i--)
            if (MapGrid.ChunkOf(walls[i].cell) == chunk || MapGrid.ChunkOf(walls[i].beyond) == chunk) Release(i);
    }

    /// <summary>Tools and tests: break a wall of this cell or the ones round it, as a trace there would. False: none of them has a papered wall.</summary>
    public bool DamageForTools(GridCoord cell)
    {
        if (!bound || world == null) return false;
        cells.Clear();
        for (var y = -1; y <= 1; y++) for (var x = -1; x <= 1; x++) cells.Add(new GridCoord(cell.x + x, cell.y + y));
        return Want(default, world.CellCenter(cell), null);
    }

    bool Want(FrontRoomsLampCircuits.Key key, Vector3 from, FrontRoomsRelayTraces traces)
    {
        var w = new Wanted { key = key, since = now };
        foreach (var cell in cells)
        {
            if (!world.IsBuilt(cell) || world.ZoneOf(cell).theme != ZoneTheme.Level0 || (traces != null && traces.NeverTraces(cell))) continue;
            var centre = world.CellCenter(cell);
            for (var k = 0; k < 4; k++)
            {
                var n = new GridCoord(cell.x + (k == 0 ? 1 : k == 1 ? -1 : 0), cell.y + (k == 2 ? 1 : k == 3 ? -1 : 0));
                if (world.EffectiveEdge(cell, n) != EdgeKind.Wall) continue;
                var out_ = centre - world.CellCenter(n);
                out_.y = 0f;
                var face = centre - out_ * .5f;
                var d = face - from;
                d.y = 0f;
                // the nearest, but not the one it stands against: the paper would fall on it
                var far = d.magnitude;
                w.faces.Add(new Face { cell = cell, beyond = n, inward = out_.normalized, distance = far < 1.6f ? far + 4f : far });
            }
        }
        if (w.faces.Count == 0)
        {
            NotFound++;
            return false;
        }
        w.faces.Sort((a, b) => a.distance.CompareTo(b.distance));
        if (w.faces.Count > 24) w.faces.RemoveRange(24, w.faces.Count - 24);
        wanted.Add(w);
        return true;
    }

    // ---------- the frame ----------

    void LateUpdate()
    {
        if (!bound || paused || world == null) return;
        var t0 = Time.realtimeSinceStartupAsDouble;
        var dt = Time.deltaTime;
        now += dt;
        var tier = Tier;
        var cam = game != null && game.BackdropCamera != null ? game.BackdropCamera : Camera.main;
        if (cam != null)
        {
            if (walls.Count > 0 || wanted.Count > 0) GeometryUtility.CalculateFrustumPlanes(cam, planes);
            if (!TickWalls(dt, tier, cam.transform) && loading == null && bakes.Count > 0 && !BuildAhead()) Search(tier, cam.transform);
        }
        LastMs = (float)((Time.realtimeSinceStartupAsDouble - t0) * 1000.0);
        if (LastMs > WorstMs) WorstMs = LastMs;
    }

    // For each room height one wall more than is in use is kept built, a slice a frame. True while it builds.
    bool BuildAhead()
    {
        if (building == null)
        {
            var bake = Next();
            if (bake == null) return false;
            building = FrontRoomsWallDamagePlayer.Create(holder, bake, (count & 1) != 0, paper, back, board);
            building.Broke += OnBroke;
            count++;
            return true;
        }
        if (!building.StepBuild()) return true;
        idle.Add(building);
        building = null;
        return true;
    }

    // The recording to build next: of a height that has no wall waiting, the one built the longest ago.
    FrontRoomsWallDamageBake Next()
    {
        FrontRoomsWallDamageBake next = null;
        if (holder == null || walls.Count + idle.Count >= (phone ? MaxWallsOnPhones : MaxWalls) + 1) return null;
        for (var i = 0; i < bakes.Count; i++)
        {
            var b = bakes[(count + i) % bakes.Count];
            if (Waiting(b.height) < 0 && next == null) next = b;
        }
        return next;
    }

    int Waiting(float height)
    {
        for (var i = 0; i < idle.Count; i++) if (Mathf.Abs(idle[i].Bake.height - height) < .01f) return i;
        return -1;
    }

    // ---------- finding a wall ----------

    static readonly int[] Shifts = { 0, 1, -1, 2, -2 };

    void Search(int tier, Transform eye)
    {
        for (var i = 0; i < wanted.Count; i++)
        {
            var w = wanted[i];
            if (w.notBefore > now) continue;
            if (!w.found)
            {
                // one stretch a frame: a face of a cell, the four rolls centred on it or up to two rolls to a side
                var f = w.next / Shifts.Length;
                if (f >= w.faces.Count || now - w.since > GiveUpAfter)
                {
                    NotFound++;
                    wanted.RemoveAt(i);
                    Debug.Log("[FrontRoomsWallDamage] a trace found no whole stretch of paper (" + w.faces.Count + " faces)");
                    return;
                }
                if (Fits(w.faces[f], Shifts[w.next % Shifts.Length], out w.frame, out w.fit))
                {
                    w.found = true;
                    w.face = w.faces[f];
                }
                w.next++;
                return;
            }
            if (now - w.since > GiveUpAfter)
            {
                NotFound++;
                wanted.RemoveAt(i);
                return;
            }
            w.notBefore = now + .25f;
            if (!Free(w, eye)) continue;
            var still = tier < 2 || w.fit.EndOnly || Moving >= MaxMoving;
            // what is put up already broken must not be seen coming
            if (still && InPicture(BoundsOf(w), eye.position)) continue;
            if ((walls.Count >= (phone ? MaxWallsOnPhones : MaxWalls) || Waiting(w.fit.height) < 0) && !DropOldest(w.fit.height, eye)) continue;
            Break(w, still);
            wanted.RemoveAt(i);
            return;
        }
    }

    void Break(Wanted w, bool still)
    {
        var at = Waiting(w.fit.height);
        var p = idle[at];
        idle.RemoveAt(at);
        p.Place(w.frame, world.WallPaperOf(w.face.cell), still);
        if (still && phone) p.ClearLanded();
        walls.Add(new Wall { key = w.key, cell = w.face.cell, beyond = w.face.beyond, player = p, bounds = p.WorldBounds, look = now, order = now });
        Broken++;
        Debug.Log("[FrontRoomsWallDamage] a wall of cell " + w.face.cell + " breaks" + (still ? " (still)" : "") + ": " + p.name + " at " + w.frame.origin.ToString("0.00"));
    }

    // Makes room for a wall of that height: the oldest one the player cannot see goes (one of that height when none waits).
    bool DropOldest(float height, Transform eye)
    {
        var pick = -1;
        for (var i = 0; i < walls.Count; i++)
            if ((pick < 0 || walls[i].order < walls[pick].order) && (Waiting(height) >= 0 || Mathf.Abs(walls[i].player.Bake.height - height) < .01f) && OutOfSight(walls[i].player.Frame, eye)) pick = i;
        if (pick < 0) return false;
        Release(pick);
        return true;
    }

    void Release(int i)
    {
        var p = walls[i].player;
        walls.RemoveAt(i);
        p.Hide();
        idle.Add(p);
    }

    // Nobody stands where the paper falls, and no arrow on that stretch is turning.
    bool Free(Wanted w, Transform eye)
    {
        var f = w.frame;
        if (Near(w, eye.position)) return false;
        var traces = FrontRoomsRelayTraces.Current;
        if (traces != null && traces.TrailValid && Near(w, traces.TrailPosition)) return false;
        var cue = FrontRoomsWayCueDriver.Current;
        if (cue == null) return true;
        for (var k = -1; k <= 1; k++)
        {
            var cell = world.CellOf(f.origin + f.along * (1.4f * k) + f.normal * .5f);
            if (cue.StateOf(cell) != 0 || cue.SteppingForTools(cell)) return false;
        }
        return true;
    }

    static bool Near(Wanted w, Vector3 p)
    {
        var f = w.frame;
        var d = p - f.origin;
        if (d.y < -.5f || d.y > 3f) return false;
        float x = Vector3.Dot(d, f.along), z = Vector3.Dot(d, f.normal);
        return z > -.2f && z < w.fit.Reach + Clear && Mathf.Abs(x) < 1f + Clear;
    }

    static Bounds BoundsOf(Wanted w)
    {
        var f = w.frame;
        var b = new Bounds(f.origin + f.normal * (.5f * w.fit.Reach), Vector3.zero);
        b.Encapsulate(f.origin + f.along * 1.6f);
        b.Encapsulate(f.origin - f.along * 1.6f + f.normal * w.fit.Reach + Vector3.up * w.fit.Room);
        return b;
    }

    bool InPicture(Bounds b, Vector3 eye) => b.SqrDistance(eye) < DrawWithin * DrawWithin && GeometryUtility.TestPlanesAABB(planes, b);

    static bool Ray(Vector3 from, Vector3 dir, float length, out RaycastHit hit) => Physics.Raycast(from, dir, out hit, length, ~0, QueryTriggerInteraction.Ignore);

    // Four whole rolls of paper round this cell's face, moved by some rolls, in a room as high as a recording's, nothing hanging on them and
    // the floor in front of them free.
    bool Fits(Face face, int shift, out FrontRoomsWallFrame frame, out FrontRoomsWallDamageBake fit)
    {
        frame = default;
        fit = null;
        RaycastHit hit;
        var from = world.CellCenter(face.cell) + Vector3.up * 1.4f;
        if (!Ray(from, -face.inward, MapGrid.CellSize, out hit)) return false;
        var n = Axis(hit.normal);
        if (Vector3.Dot(n, face.inward) < .9f) return false;
        var along = Vector3.Cross(Vector3.up, n);
        var wall = world.WallPaperOf(face.cell);
        if (wall == null || !wall.IsKeywordEnabled("_FR_PRINT")) return false;
        // the seams: FrontRoomsSurface draws one every roll of the wall's planar metres, at _SheetParams.x of the print's tile
        var tile = wall.GetVector(TileId);
        var roll = tile.x / Mathf.Max(.001f, wall.GetTextureScale(BaseId).x);
        float width = bakes[0].width, half = bakes[0].HalfWidth;
        if (Mathf.Abs(roll - width) > .002f) return false;
        var rolls = bakes[0].strips.Length;
        var seam = (wall.GetVector(SheetId).x - wall.GetTextureOffset(BaseId).x) * roll;
        var u = Vector3.Dot(hit.point, along);
        var first = seam + (Mathf.RoundToInt((u - seam) / roll - .5f * rolls) + shift) * roll;
        var origin = hit.point + along * (first + half - u);
        RaycastHit floor, ceiling;
        var mid = origin + n * .06f;
        if (!Ray(mid, Vector3.down, 3f, out floor) || !Ray(mid, Vector3.up, 4f, out ceiling)) return false;
        var room = ceiling.point.y - floor.point.y;
        foreach (var b in bakes) if (Mathf.Abs(room - b.Room) <= HeightPlay) { fit = b; break; }
        if (fit == null) return false;
        origin.y = floor.point.y;
        for (var k = 0; k < rolls; k++)
            if (!Whole(origin + along * ((k - .5f * rolls) * roll) + Vector3.up * fit.foot, along, n, roll, fit.height, true)) return false;
        // casings have no colliders: an opening within 8 cm of the outer rolls means a casing over the paper
        if (!Whole(origin - along * (half + .09f) + Vector3.up * fit.foot, along, n, .02f, fit.height, false)
            || !Whole(origin + along * (half + .07f) + Vector3.up * fit.foot, along, n, .02f, fit.height, false)) return false;
        for (var x = -.9f; x < 1f; x += .45f)
            for (var y = .08f; y < 1.2f; y += .5f)
                if (Ray(origin + along * x + n * .05f + Vector3.up * y, n, fit.Reach + .1f, out hit) && !(hit.collider is CharacterController)) return false;
        foreach (var w in walls)
            if (Vector3.Dot(w.player.Frame.normal, n) > .9f && (w.player.Frame.origin - origin).sqrMagnitude < 4f * half * half) return false;
        if (Hung(floor.collider.transform.parent, wall, origin, along, n, half, fit.Room)) return false;
        frame = new FrontRoomsWallFrame { origin = origin, along = along, normal = n, floorY = floor.point.y, ceilingY = ceiling.point.y };
        return true;
    }

    // Something is drawn on the stretch that paper cannot come off from under: a sign, a poster, a casing (the paper itself does not count, and the shell's other parts are far larger).
    bool Hung(Transform chunk, Material wall, Vector3 origin, Vector3 along, Vector3 n, float half, float room)
    {
        if (chunk == null) return false;
        var box = new Bounds(origin + Vector3.up * (.5f * room) + n * .03f, Abs(along) * (2f * half) + Vector3.up * (room - .1f) + Abs(n) * .05f);
        chunk.GetComponentsInChildren(false, drawn);
        var hung = false;
        foreach (var r in drawn)
        {
            if (!r.enabled || r.sharedMaterial == wall) continue;
            var b = r.bounds;
            if (!b.Intersects(box)) continue;
            var wide = Vector3.Dot(b.size, Abs(along));
            hung |= wide < 2f * half + 1f && Mathf.Max(wide, b.size.y) > SignSize;
        }
        drawn.Clear();
        return hung;
    }

    static Vector3 Abs(Vector3 v) => new Vector3(Mathf.Abs(v.x), Mathf.Abs(v.y), Mathf.Abs(v.z));

    // Flat wall behind all of it, to its edges (12 mm: a casing or a jamb stands prouder), and nothing in front (rays from 0.8 m out).
    static bool Whole(Vector3 o, Vector3 along, Vector3 n, float w, float h, bool middle)
    {
        RaycastHit hit;
        for (var i = 0; i < 2; i++)
            for (var j = 0; j < 5; j++)
            {
                var p = o + along * (w * (i == 0 ? .01f : .99f)) + Vector3.up * (h * (.05f + .225f * j)) + n * .8f;
                if (!Ray(p, -n, 1f, out hit) || Mathf.Abs(hit.distance - .8f) > .012f) return false;
            }
        if (!middle) return true;
        for (var j = 0; j < 3; j++)
            if (!Ray(o + along * (w * .5f) + Vector3.up * (h * (.1f + .4f * j)) + n * .8f, -n, 1f, out hit) || Mathf.Abs(hit.distance - .8f) > .03f) return false;
        return true;
    }

    static Vector3 Axis(Vector3 n) => Mathf.Abs(n.x) > Mathf.Abs(n.z) ? new Vector3(Mathf.Sign(n.x), 0f, 0f) : new Vector3(0f, 0f, Mathf.Sign(n.z));

    // ---------- the walls that are broken ----------

    // True when a wall moved in the picture this frame (then nothing else is done in it).
    bool TickWalls(float dt, int tier, Transform eye)
    {
        var busy = false;
        for (var i = 0; i < walls.Count; i++)
        {
            var w = walls[i];
            var p = w.player;
            if (now >= w.look)
            {
                w.look = now + LookEvery;
                var gone = !world.IsChunkBuiltAt(w.cell);
                if (gone != w.away)
                {
                    w.away = gone;
                    if (p.Shown) p.gameObject.SetActive(!gone);
                }
                if (!gone) Look(w, eye);
            }
            if (tier < 2 && !p.Still) p.JumpToEnd();               // Reduce Motion came on while it moved
            w.inPicture = !w.away && InPicture(w.bounds, eye.position);
            var moving = !p.Still;
            p.Tick(dt, w.inPicture || !p.Shown);
            if (w.away && p.gameObject.activeSelf) p.gameObject.SetActive(false);
            busy |= moving && w.inPicture;
        }
        return busy;
    }

    // Four times a second: has the player seen it, and has he left since.
    void Look(Wall w, Transform eye)
    {
        var f = w.player.Frame;
        if (!w.seen)
        {
            var at = f.origin + f.along * (.75f * (Mathf.RoundToInt(now * 4f) % 3 - 1)) + f.normal * .3f + Vector3.up * .5f;
            var d = at - eye.position;
            w.seen = d.sqrMagnitude < SeenWithin * SeenWithin && Vector3.Dot(d.normalized, eye.forward) > .6f && FrontRoomsSightLine.Clear(eye.position, at);
            return;
        }
        if (w.player.Cleared || !w.player.Still) return;
        w.left = OutOfSight(f, eye) ? w.left + LookEvery : 0f;
        if (w.left >= LeftFor) w.player.ClearLanded();
    }

    static bool OutOfSight(FrontRoomsWallFrame f, Transform eye)
    {
        var e = eye.position;
        var d = f.origin + Vector3.up - e;
        var far = d.magnitude;
        if (far < 5f) return false;
        if (far < 40f && Vector3.Dot(d / far, eye.forward) > .45f) return false;      // never while it may be in the picture, whatever stands between (glass)
        if (far > LeftBeyond) return true;
        for (var k = 0; k < 6; k++)
            if (!Physics.Linecast(e, f.origin + f.along * (1.2f * (k % 3 - 1)) + f.normal * .35f + Vector3.up * (k < 3 ? .15f : 1.5f), ~0, QueryTriggerInteraction.Ignore)) return false;
        return true;
    }

    // ---------- sound ----------

    // As FrontRoomsRelaySound.WallDamage posts it: heard within 3 m, gone by 15; through a wall it is muffled and further off.
    void OnBroke(Vector3 at, int kind)
    {
        if (!FrontRoomsFmod.Ready || (kind == 0 && now - lastCrack < CrackEvery)) return;
        var cam = game != null && game.BackdropCamera != null ? game.BackdropCamera : Camera.main;
        if (cam == null) return;
        var ear = cam.transform.position;
        var open = FrontRoomsSightLine.Clear(ear, at + (ear - at).normalized * .2f);
        var gain = FrontRoomsRelaySound.WallGain(Vector3.Distance(ear, at) + (open ? 0f : 5f));
        if (gain <= .001f) return;
        if (kind == 0) lastCrack = now;
        FrontRoomsFmod.OneShot(SoundIds.RelayWallDamage, at, SoundIds.Param.WallKind, kind == 0 ? (float)SoundIds.WallKind.Crack : (float)SoundIds.WallKind.Settle,
            SoundIds.Param.Occlusion, open ? 0f : .6f, SoundIds.Param.PathGain, gain);
        if (gain >= FrontRoomsRelaySound.WallHeardGain && kind == 0) FrontRoomsFmod.Caption("[WALL TEARS]", at, 1.5f);
    }
}
