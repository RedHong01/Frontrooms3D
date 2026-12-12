using System;
using System.Collections.Generic;
using System.Globalization;
using FrontRooms.Map;
using UnityEngine;

/// <summary>
/// C in play (20_design.md section 8; design.txt section 2; MAP_GENERATION.md "Lost-player help"): one live evacuation sheet for a
/// lost player, hung by 游戏视觉's FrontRoomsEgressSheet.Hang on a wall the map chose (FrontRoomsLostSheet) and parented to the root
/// of the chunk that builds that wall. The game feeds a Frame every frame (FrontRooms3DGame.LostSheet.cs); tests drive it directly.
/// - Hang: at the lost watch's stage 2 (and NextSheetWalked lost metres after each seen sheet), never while something holds the
///   player (the Relay's warning, chase or door break, a close-up, a shot, the seal), in the room the player heads into, only where
///   every one of the frame's 9 points is behind architecture from the eye (glass and furniture hide nothing): nobody sees it appear.
/// - Move: while unseen, to the room the player now heads into, at most every MoveEvery and MaxMoves times, only when the old one may
///   go unseen (MayRemove) and the new spot is out of sight.
/// - Seen: Ready, in view and within SeenMetres for SeenFrames frames; then it stays (a snapshot: hung again under the chunk's new
///   root when that chunk is built again at the same revision with the wall still standing; a shift forgets it).
/// - Withdraw: the leg ends (the goal near, the key, a re-plan, a floor) and the sheet was never seen: it goes once it may go unseen.
/// - v2 (20_design.md section 10 item 3; Red 2026-12-09, all as recommended): every hang and move takes the lost sheet's own input,
///   whose route ends at a key door when the goal is not reached inside the window (FrontRoomsMapWorld.LostSheetInput), and a seen
///   sheet keeps it for its re-hangs; the latch tells the game (SheetSeen), which stores the sheet into the phone's records on sight.
/// The same on desktop, iPhone, iPad and WebGL (their own cameras). Since 游戏视觉's egress_webgl_slice (11-12 23:58), WebGL draws the print
/// over several frames after the hang (about 4 ms a frame, Ready about 5 frames later), like the other platforms' worker draw; moves stay throttled.
/// </summary>
public sealed class FrontRoomsLostSheetDirector
{
    /// <summary>What the game hands each frame.</summary>
    public struct Frame
    {
        /// <summary>Seconds (the game's clock).</summary>
        public float now;
        /// <summary>The lost watch's stage and walk without a new best.</summary>
        public int stage;
        public float walked;
        /// <summary>What holds the sheet back now (no hang, no move; the seen test still runs), or null.</summary>
        public string hold;
        /// <summary>The eye (BaseEye), the flat heading (velocity when walking, else the look), the player's cell.</summary>
        public Vector3 eye, heading;
        public GridCoord player;
        /// <summary>World to viewport (the player camera); null: nothing is in view.</summary>
        public Func<Vector3, Vector3> viewport;
    }

    /// <summary>One hung sheet.</summary>
    public sealed class Sheet
    {
        public GameObject root;
        /// <summary>The chunk root it was hung under (a rebuild makes a new one while the old dies at the frame's end).</summary>
        public GameObject parentRoot;
        public FrontRoomsEgressSheet.Input input;
        public FrontRoomsLostSheet.Spot spot;
        public GridCoord owner;
        public int revision, number, moves;
        public float hungAt, lastMoveAt, hangMs;
        public bool withdrawing;
        public readonly FrontRoomsLostSheet.Latch latch = new FrontRoomsLostSheet.Latch();
        public readonly HashSet<GridCoord> room = new HashSet<GridCoord>();
    }

    readonly FrontRoomsMapWorld map;
    readonly Func<FrontRoomsWayfinding> way;
    readonly Func<int> floor;

    /// <summary>The hang (游戏视觉's Hang by default; tests put a stand-in here), Ready, colliders never counted, logs.</summary>
    public Func<FrontRoomsEgressSheet.Input, Transform, GameObject> Hang;
    public Func<GameObject, bool> Ready;
    public Func<Collider, bool> Ignore;
    public Action<string> Log, Event;
    /// <summary>
    /// A sheet latched seen (once a sheet: the live one in SeenStep, or MarkSeenForTools), told after it became a snapshot. The game
    /// stores it into the phone's records then (20_design.md section 10 item 3; FrontRooms3DGame.Phone.cs, PhoneStoreSeenSheet). A
    /// listener that throws is logged and stops nothing.
    /// </summary>
    public Action<Sheet> SheetSeen;

    readonly FrontRoomsLostSheet.Cadence cadence = new FrontRoomsLostSheet.Cadence();
    readonly FrontRoomsLostSheet.Predictor predictor = new FrontRoomsLostSheet.Predictor();
    readonly List<FrontRoomsLostSheet.Opening> openings = new List<FrontRoomsLostSheet.Opening>();
    readonly List<FrontRoomsLostSheet.Spot> spots = new List<FrontRoomsLostSheet.Spot>();
    readonly Dictionary<string, int> refusals = new Dictionary<string, int>();
    readonly List<Sheet> snapshots = new List<Sheet>();
    // Snapshots past MaxSnapshots: never hung again, but each frame stays on its wall until its chunk goes, so SheetOf still finds it
    // (its close-up keys as its store on sight did). Pruned once a frame is gone; cleared with the snapshots.
    readonly List<Sheet> retired = new List<Sheet>();
    readonly List<GridCoord> roomScratch = new List<GridCoord>();
    readonly List<FrontRoomsWallFixtureSet> sets = new List<FrontRoomsWallFixtureSet>();
    readonly RaycastHit[] hits = new RaycastHit[24];
    readonly Collider[] overlaps = new Collider[24];
    readonly Vector3[] points = new Vector3[9];
    Sheet live;
    int lastStage, sheetNumber;
    float nextTick, lastNoneLog = -100f;

    public FrontRoomsLostSheetDirector(FrontRoomsMapWorld map, Func<FrontRoomsWayfinding> way, Func<int> floor, FrontRoomsMapHunter relay)
    {
        this.map = map;
        this.way = way;
        this.floor = floor;
        Hang = (input, parent) => FrontRoomsEgressSheet.Hang(map, relay, input, parent);
        Ready = root => { var s = FrontRoomsEgressSheet.Of(root); return s != null && s.Ready; };
        if (map != null) map.ChunkBuiltAt += OnChunkBuilt;
    }

    // ---------- read-outs (logs, tools, tests) ----------

    public Sheet Live => live;

    /// <summary>
    /// The sheet (the live one, a snapshot, or a seen one past MaxSnapshots still on its wall) whose hung object holds
    /// <paramref name="o"/>, or null: the player phone stores what a read sheet shows (FrontRooms3DGame.Phone.cs,
    /// research/outlets/10_spec.md sec. 10).
    /// </summary>
    public Sheet SheetOf(GameObject o)
    {
        if (o == null) return null;
        var t = o.transform;
        if (live != null && live.root != null && t.IsChildOf(live.root.transform)) return live;
        for (var i = 0; i < snapshots.Count; i++)
        {
            var s = snapshots[i];
            if (s != null && s.root != null && t.IsChildOf(s.root.transform)) return s;
        }
        for (var i = 0; i < retired.Count; i++)
        {
            var s = retired[i];
            if (s != null && s.root != null && t.IsChildOf(s.root.transform)) return s;
        }
        return null;
    }
    public int SnapshotCount => snapshots.Count;
    public int Hung { get; private set; }
    public int Moved { get; private set; }
    public int SeenCount { get; private set; }
    public int Withdrawn { get; private set; }
    public int Rehung { get; private set; }
    public float LastHangMs { get; private set; }
    public FrontRoomsLostSheet.Cadence CadenceForTools => cadence;
    /// <summary>The refusals of the last search, "reason x count; ...".</summary>
    public string LastRefusals { get; private set; } = "";

    /// <summary>The snapshots' roots (tools and tests).</summary>
    public void SnapshotRoots(List<GameObject> into)
    {
        into.Clear();
        foreach (var s in snapshots) into.Add(s.root);
    }

    // ---------- lifetime ----------

    /// <summary>A new floor or run: the live sheet and the snapshots forgotten (their chunks go with the floor), a new leg.</summary>
    public void Forget()
    {
        if (live != null && live.root != null) Kill(live.root);
        live = null;
        snapshots.Clear();
        retired.Clear();
        cadence.NewLeg();
        predictor.Reset();
        lastStage = 0;
        nextTick = 0f;
    }

    /// <summary>The game goes: unsubscribe; the live sheet goes too.</summary>
    public void Dispose()
    {
        if (map != null) map.ChunkBuiltAt -= OnChunkBuilt;
        if (live != null && live.root != null) Kill(live.root);
        live = null;
        snapshots.Clear();
        retired.Clear();
    }

    static void Kill(GameObject go)
    {
        if (go == null) return;
        if (Application.isPlaying) UnityEngine.Object.Destroy(go); else UnityEngine.Object.DestroyImmediate(go);
    }

    // ---------- each frame ----------

    public void Tick(Frame f)
    {
        if (map == null || map.Cache == null) return;
        if (live != null && live.root == null)
        {
            // Its chunk dropped or was rebuilt: an unseen sheet is simply hung again when one fits.
            Say("sheet", "#" + live.number + " went with its chunk " + live.owner + " (unseen); hung again when a wall fits");
            live = null;
        }
        if (live != null) SeenStep(f);
        if (f.now < nextTick) return;
        nextTick = f.now + FrontRoomsLostSheet.TickSeconds;
        if (f.stage == 0 && lastStage > 0) LegEnded();
        lastStage = f.stage;
        cadence.Walk(f.walked);
        if (live != null && live.withdrawing)
        {
            if (Removable(f, live))
            {
                Say("sheet", "withdrawn #" + live.number + " (the leg ended unseen)");
                Kill(live.root);
                live = null;
                Withdrawn++;
            }
            return;
        }
        if (f.hold != null) return;
        if (live == null)
        {
            if (cadence.Due(f.stage, false)) TryHang(f, null);
            return;
        }
        TryMove(f);
    }

    void LegEnded()
    {
        cadence.NewLeg();
        predictor.Reset();
        if (live != null && !live.latch.Seen) live.withdrawing = true;
    }

    // The seen test, every frame (cheap pre-tests first).
    void SeenStep(Frame f)
    {
        var s = live;
        if (s.latch.Seen) return;
        var ready = Ready != null && Ready(s.root);
        var centre = s.input.position;
        var metres = Vector3.Distance(f.eye, centre);
        var inView = ready && metres <= FrontRoomsLostSheet.SeenPreTestMetres && InView(f, s.input.position, s.input.rotation, s.root);
        if (!s.latch.Step(ready, inView, metres)) return;
        SeenCount++;
        cadence.Seen();
        Say("sheet", "seen #" + s.number + " at " + metres.ToString("0.0", CultureInfo.InvariantCulture) + " m, " + (f.now - s.hungAt).ToString("0", CultureInfo.InvariantCulture)
            + " s after the hang, " + s.moves + " moves; the next one " + FrontRoomsLostSheet.NextSheetWalked.ToString("0", CultureInfo.InvariantCulture) + " lost metres on");
        KeepSnapshot(s);
        live = null;
        RaiseSeen(s);
    }

    // A seen sheet becomes a snapshot; past MaxSnapshots the oldest is no longer hung again (as before) and goes to retired, where
    // SheetOf still finds it while its frame stands.
    void KeepSnapshot(Sheet s)
    {
        snapshots.Add(s);
        while (snapshots.Count > FrontRoomsLostSheet.MaxSnapshots)
        {
            retired.Add(snapshots[0]);
            snapshots.RemoveAt(0);
        }
        for (var i = retired.Count - 1; i >= 0; i--)
            if (retired[i] == null || retired[i].root == null) retired.RemoveAt(i);
    }

    // SheetSeen's listeners, each on its own: one that throws is logged and never stops the director or the others.
    void RaiseSeen(Sheet s)
    {
        if (SheetSeen == null) return;
        foreach (Action<Sheet> listener in SheetSeen.GetInvocationList())
        {
            try { listener(s); }
            catch (Exception e) { Debug.LogException(e); }
        }
    }

    // ---------- sight ----------

    void Samples(Vector3 position, Quaternion rotation)
    {
        var size = FrontRoomsLostSheet.FrameSize;
        var right = rotation * Vector3.right;
        var up = rotation * Vector3.up;
        var outward = rotation * Vector3.forward * FrontRoomsLostSheet.SampleOffFace;
        var i = 0;
        for (var y = -1; y <= 1; y++)
        for (var x = -1; x <= 1; x++)
            points[i++] = position + outward + right * (x * size.x * .5f) + up * (y * size.y * .5f);
    }

    // Something stands between the eye and the point: architecture only (walls, door leaves; never glass), or anything but glass.
    bool Blocked(Vector3 eye, Vector3 p, bool architectureOnly, GameObject own)
    {
        var d = p - eye;
        var dist = d.magnitude;
        if (dist < .02f) return false;
        var n = Physics.RaycastNonAlloc(eye, d / dist, hits, dist - .005f, Physics.DefaultRaycastLayers, QueryTriggerInteraction.Ignore);
        for (var i = 0; i < n; i++)
        {
            var c = hits[i].collider;
            if (c == null || map.IsWindowCollider(c)) continue;
            if (Ignore != null && Ignore(c)) continue;
            if (own != null && c.transform.IsChildOf(own.transform)) continue;
            if (architectureOnly && !map.IsArchitecture(c)) continue;
            return true;
        }
        return false;
    }

    /// <summary>Every one of the frame's 9 points is behind the map's architecture from the eye (whatever the camera looks at).</summary>
    public bool OutOfSight(Vector3 eye, Vector3 position, Quaternion rotation, GameObject own = null)
    {
        Samples(position, rotation);
        for (var i = 0; i < points.Length; i++)
            if (!Blocked(eye, points[i], true, own)) return false;
        return true;
    }

    /// <summary>Seen-test view: the centre well inside the viewport and at least two points visible (any collider but glass hides).</summary>
    public bool InView(Frame f, Vector3 position, Quaternion rotation, GameObject own)
    {
        if (f.viewport == null) return false;
        var c = f.viewport(position);
        if (c.z < .1f || c.x < .02f || c.x > .98f || c.y < .02f || c.y > .98f) return false;
        Samples(position, rotation);
        var visible = 0;
        for (var i = 0; i < points.Length && visible < 2; i++)
            if (!Blocked(f.eye, points[i], false, own)) visible++;
        return visible >= 2;
    }

    /// <summary>Any of the 9 points is in the viewport (with a margin) and not hidden: the sheet may not go now.</summary>
    public bool AnyVisible(Frame f, Vector3 position, Quaternion rotation, GameObject own)
    {
        if (f.viewport == null) return false;
        Samples(position, rotation);
        for (var i = 0; i < points.Length; i++)
        {
            var v = f.viewport(points[i]);
            if (v.z < .01f || v.x < -.05f || v.x > 1.05f || v.y < -.05f || v.y > 1.05f) continue;
            if (!Blocked(f.eye, points[i], false, own)) return true;
        }
        return false;
    }

    bool Removable(Frame f, Sheet s)
    {
        if (s.root == null) return true;
        var visible = AnyVisible(f, s.input.position, s.input.rotation, s.root);
        if (visible) return false;
        return FrontRoomsLostSheet.MayRemove(false, s.latch.Glimpsed, !s.latch.Glimpsed || OutOfSight(f.eye, s.input.position, s.input.rotation, s.root));
    }

    // ---------- the physical checks (design 2.4: furniture, columns, door leaves, fixtures, the room dressed) ----------

    /// <summary>Why the spot's keep-clear box or frame rect is taken, or null: the room still being furnished, any collider but glass
    /// (furniture, a column, a door leaf, a body) in the 1.2 x 1.0 m box from 0.1 to 2.1 m high, a wall unit, an outlet or switch
    /// within FixtureMargin of the frame.</summary>
    public string Physical(FrontRoomsLostSheet.Spot spot)
    {
        var chunk = MapGrid.ChunkOf(spot.cell);
        if (map.RoomDressPending(chunk)) return "its room is being furnished";
        FrontRoomsLostSheet.Pose(map.transform, spot.cell, spot.dir, spot.along, out var pos, out var rot);
        var outward = rot * Vector3.forward;
        var up = map.transform.up;
        var r2 = FrontRoomsLostSheet.Right(spot.dir);
        var right = map.transform.TransformDirection(new Vector3(r2.x, 0f, r2.y));
        var near = FrontRoomsLostSheet.ClearOffFace;
        var deep = FrontRoomsLostSheet.ClearDeep;
        var bottom = FrontRoomsLostSheet.ClearBottom;
        var top = FrontRoomsLostSheet.ClearTop;
        var centre = pos + outward * ((near + deep) * .5f) + up * ((bottom + top) * .5f - FrontRoomsLostSheet.CentreHeight);
        var half = new Vector3(FrontRoomsLostSheet.ClearAlong * .5f, (top - bottom) * .5f, (deep - near) * .5f);
        var n = Physics.OverlapBoxNonAlloc(centre, half, overlaps, rot, Physics.DefaultRaycastLayers, QueryTriggerInteraction.Ignore);
        for (var i = 0; i < n; i++)
        {
            var c = overlaps[i];
            if (c == null || map.IsWindowCollider(c)) continue;
            if (Ignore != null && Ignore(c)) continue;
            if (live != null && live.root != null && c.transform.IsChildOf(live.root.transform)) continue;
            return map.IsArchitecture(c) ? "a column or door leaf in front" : "furniture in front";
        }
        var owner = FrontRoomsMapWorld.WallOwnerChunk(spot.cell, FrontRoomsLostSheet.Step(spot.cell, spot.dir));
        for (var pass = 0; pass < 2; pass++)
        {
            var coord = pass == 0 ? chunk : owner;
            if (pass == 1 && owner == chunk) break;
            var root = map.ChunkRoot(coord);
            if (root == null) continue;
            root.GetComponentsInChildren(true, sets);
            foreach (var set in sets)
            {
                var t = set.transform;
                foreach (var fx in set.fixtures)
                {
                    if (fx.face < 0) continue;
                    var d = t.TransformPoint(fx.position) - pos;
                    if (Mathf.Abs(Vector3.Dot(d, outward)) > .1f) continue;
                    if (Mathf.Abs(Vector3.Dot(d, right)) <= FrontRoomsLostSheet.FrameSize.x * .5f + FrontRoomsLostSheet.FixtureMargin + .06f
                        && Mathf.Abs(Vector3.Dot(d, up)) <= FrontRoomsLostSheet.FrameSize.y * .5f + FrontRoomsLostSheet.FixtureMargin + .08f)
                        return "an outlet or switch";
                }
                if (set.occluders.Count == 0) continue;
                var box = new Bounds(t.InverseTransformPoint(centre), Vector3.zero);
                for (var q = 0; q < 8; q++)
                {
                    var corner = centre + right * ((q & 1) == 0 ? -half.x : half.x) + up * ((q & 2) == 0 ? -half.y : half.y) + outward * ((q & 4) == 0 ? -half.z : half.z);
                    box.Encapsulate(t.InverseTransformPoint(corner));
                }
                foreach (var b in set.occluders)
                    if (b.Intersects(box)) return "a wall unit";
            }
        }
        return null;
    }

    // ---------- the search ----------

    FrontRoomsMapWorld.SheetCells Cells() => new FrontRoomsMapWorld.SheetCells(map, way != null ? way() : null);

    Vector2 Local2(Vector3 world)
    {
        var p = map.transform.InverseTransformPoint(world);
        return new Vector2(p.x, p.z);
    }

    Vector2 LocalDir2(Vector3 world)
    {
        var p = map.transform.InverseTransformDirection(world);
        return new Vector2(p.x, p.z);
    }

    /// <summary>The predicted opening now (index into the openings, -1 none), with its hysteresis.</summary>
    int Predict(Frame f, FrontRoomsMapWorld.SheetCells cells)
    {
        FrontRoomsLostSheet.Openings(cells, f.player, Local2(f.eye), LocalDir2(f.heading), openings);
        return predictor.Update(openings, f.now);
    }

    /// <summary>
    /// The best spot from the eye now: candidates in rank order (FrontRoomsLostSheet), the first whose keep-clear box is empty and
    /// whose frame is out of sight. Invalid when none fits (LastRefusals says why).
    /// </summary>
    public FrontRoomsLostSheet.Spot Best(Frame f)
    {
        var cells = Cells();
        refusals.Clear();
        var predicted = Predict(f, cells);
        if (predicted < 0) { LastRefusals = "no way out of the player's room"; return default; }
        FrontRoomsLostSheet.Candidates(cells, openings, predicted, spots, refusals);
        var tested = 0;
        foreach (var s in spots)
        {
            if (++tested > 48) break;
            var why = Physical(s);
            if (why == null)
            {
                FrontRoomsLostSheet.Pose(map.transform, s.cell, s.dir, s.along, out var pos, out var rot);
                if (!OutOfSight(f.eye, pos, rot, live != null ? live.root : null)) why = "in sight of the eye";
            }
            if (why == null) return s;
            refusals.TryGetValue(why, out var n);
            refusals[why] = n + 1;
        }
        var text = new System.Text.StringBuilder();
        foreach (var pair in refusals)
        {
            if (text.Length > 0) text.Append("; ");
            text.Append(pair.Key).Append(" x").Append(pair.Value);
        }
        LastRefusals = spots.Count == 0 && refusals.Count == 0 ? "no room beyond an opening" : text.ToString();
        return default;
    }

    // Hang at the best spot (replacing `old` once the new one stands). True when hung.
    bool TryHang(Frame f, Sheet old)
    {
        var watch = System.Diagnostics.Stopwatch.StartNew();
        var spot = Best(f);
        if (!spot.valid)
        {
            if (old == null && f.now - lastNoneLog >= 10f)
            {
                lastNoneLog = f.now;
                Say("sheet", "none fits yet near " + f.player + ": " + LastRefusals);
            }
            return false;
        }
        if (old != null && spot.SameWall(old.spot)) return false;
        var s = HangAt(spot, f.now, old != null ? old.number : 0);
        if (s == null) return false;
        s.hangMs = (float)watch.Elapsed.TotalMilliseconds;
        LastHangMs = s.hangMs;
        if (old != null)
        {
            s.moves = old.moves + 1;
            Kill(old.root);
            Moved++;
            Say("sheet", "moved #" + s.number + " (move " + s.moves + ") to " + Describe(s) + " · " + s.hangMs.ToString("0.0", CultureInfo.InvariantCulture) + " ms");
        }
        else
        {
            Hung++;
            Say("sheet", "hung #" + s.number + " at " + Describe(s) + " · lost " + cadence.Lost.ToString("0", CultureInfo.InvariantCulture) + " m · " + s.hangMs.ToString("0.0", CultureInfo.InvariantCulture) + " ms");
        }
        live = s;
        return true;
    }

    string Describe(Sheet s)
    {
        var p = s.spot;
        var goal = s.input.goal == FrontRoomsEgressSheet.GoalKind.Station ? "the station" : s.input.goal == FrontRoomsEgressSheet.GoalKind.Exit ? "the EXIT" : "no goal";
        var last = s.input.routeCount > 0 ? s.input.route[s.input.routeCount - 1] : p.cell;
        var ends = s.input.endsAtKeyDoor ? "the key door into " + last : last == s.input.goalCell ? goal : "the match line";
        return p.ToString() + " via " + p.from + "->" + p.into + ", " + p.metres.ToString("0.0", CultureInfo.InvariantCulture) + " m " + p.degrees.ToString("0", CultureInfo.InvariantCulture)
            + " deg from the opening (room rank " + p.rank + "), route " + s.input.routeCount + " cells to " + ends + ", chunk " + s.owner;
    }

    /// <summary>Hang at a spot now (no cadence, no sight test: tools and tests; the search's own last step). Null when Hang refused.</summary>
    public Sheet HangAt(FrontRoomsLostSheet.Spot spot, float now, int number = 0)
    {
        var w = way != null ? way() : null;
        // 20_design.md section 10 item 3: the lost sheet's own input (its route ends at a key door when it does not reach the goal
        // inside the window); a snapshot re-hangs with this same input (OnChunkBuilt)
        var input = map.LostSheetInput(spot.cell, spot.dir, spot.along, w, floor != null ? floor() : 1);
        if (input.goal == FrontRoomsEgressSheet.GoalKind.None) { LastRefusals = "no goal"; return null; }
        var owner = FrontRoomsMapWorld.WallOwnerChunk(spot.cell, FrontRoomsLostSheet.Step(spot.cell, spot.dir));
        var parent = map.ChunkRoot(owner);
        if (parent == null) { LastRefusals = "the wall's chunk is not built"; return null; }
        GameObject root = null;
        try { root = Hang != null ? Hang(input, parent.transform) : null; }
        catch (Exception e) { Debug.LogException(e); }
        if (root == null) { LastRefusals = "Hang refused the input"; return null; }
        var s = new Sheet { root = root, parentRoot = parent, input = input, spot = spot, owner = owner, revision = map.ChunkRevisionOf(owner), number = number > 0 ? number : ++sheetNumber, hungAt = now, lastMoveAt = now };
        FrontRoomsWayfinding.RoomSet(map, spot.cell, roomScratch);
        foreach (var c in roomScratch) s.room.Add(c);
        live = s;
        return s;
    }

    /// <summary>Tools and tests: forget the predicted opening (each search from a new spot starts fresh).</summary>
    public void ResetPrediction() => predictor.Reset();

    /// <summary>Tests: the live sheet counts as seen now (a snapshot; SheetSeen is told, as by the latch).</summary>
    public void MarkSeenForTools(float now)
    {
        if (live == null) return;
        var s = live;
        for (var i = 0; i < FrontRoomsLostSheet.SeenFrames; i++) s.latch.Step(true, true, 0f);
        SeenCount++;
        cadence.Seen();
        KeepSnapshot(s);
        live = null;
        RaiseSeen(s);
    }

    void TryMove(Frame f)
    {
        var s = live;
        var cells = Cells();
        var predicted = Predict(f, cells);
        var predictionIsSheets = predicted < 0 || s.room.Contains(openings[predicted].b);
        if (!FrontRoomsLostSheet.MoveDue(s.latch.Seen, s.withdrawing, s.moves, f.now - s.lastMoveAt, s.room.Contains(f.player), predictionIsSheets)) return;
        if (!Removable(f, s)) return;
        var moved = TryHang(f, s);
        if (moved && live != null) live.lastMoveAt = f.now;
        else s.lastMoveAt = f.now;   // tried: the next try MoveEvery later
    }

    // ---------- snapshots ----------

    void OnChunkBuilt(GridCoord coord)
    {
        for (var i = snapshots.Count - 1; i >= 0; i--)
        {
            var s = snapshots[i];
            var parent = map.ChunkRoot(coord);
            // Still under this build's root: nothing to do (a rebuild's old root dies at the frame's end, its sheet with it).
            if (s.owner != coord || parent == null || (s.root != null && s.parentRoot == parent)) continue;
            var next = FrontRoomsLostSheet.Step(s.spot.cell, s.spot.dir);
            if (map.ChunkRevisionOf(coord) != s.revision || map.SheetEdge(s.spot.cell, next) != EdgeKind.Wall)
            {
                // A shift: the wall it hung on is gone (20_design 8.5); forget it.
                if (s.root != null) Kill(s.root);
                snapshots.RemoveAt(i);
                continue;
            }
            if (s.root != null) Kill(s.root);
            GameObject root = null;
            try { root = Hang != null ? Hang(s.input, parent.transform) : null; }
            catch (Exception e) { Debug.LogException(e); }
            if (root == null) { snapshots.RemoveAt(i); continue; }
            s.root = root;
            s.parentRoot = parent;
            Rehung++;
            Say("sheet", "re-hung #" + s.number + " (seen) on chunk " + coord + " built again at revision " + s.revision);
        }
    }

    void Say(string kind, string what)
    {
        Log?.Invoke(what);
        Event?.Invoke(what);
    }
}
