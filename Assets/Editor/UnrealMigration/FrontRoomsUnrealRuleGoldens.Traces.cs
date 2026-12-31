#if FRONTROOMS_RELAY_V2
using System;
using System.Collections;
using System.Collections.Generic;
using System.Text;
using FrontRooms.Map;
using UnityEngine;
using Object = UnityEngine.Object;

// What the Relay leaves behind it: the areas a floor falls into, the traces on their walls, the squares round it with the
// arrows that point at it, and what a player keeps from run to run. The game's own classes, driven by the same small scripts
// in both languages. The floors are LEVEL 0's with their station, strip and EXIT, no mesh built.
public static partial class FrontRoomsUnrealRuleGoldens
{
    sealed class Ground
    {
        public FrontRoomsMapWorld world;
        public GridCoord low, high;   // The chunks that count as built.
        public IDictionary built;
        public int passages;

        public void Touch() => SetProperty(world, "PassageRevision", ++passages);
    }

    static void SetField(object on, string name, object value) => on.GetType().GetField(name, Private).SetValue(on, value);
    static void SetProperty(object on, string name, object value) => on.GetType().GetProperty(name).GetSetMethod(true).Invoke(on, new[] { value });

    /// <summary>A floor 1 as its data stands once the station is on the map: no art, the chunks round the start marked as built.</summary>
    static Ground Level0(List<GameObject> roots, int seed, bool gallery, int radius)
    {
        var level = Object.Instantiate(profile);
        level.hideFlags = HideFlags.DontSave;
        level.runRooms = false;
        var root = new GameObject("golden floor " + seed) { hideFlags = HideFlags.DontSave };
        roots.Add(root);
        var world = root.AddComponent<FrontRoomsMapWorld>();
        world.Profile = level;
        Call(world, "TakeProfile", level, seed);
        Call(world, "CreateCache");
        world.Cache.Tier = 1;
        var station = StartGroupTemplate.From(profile.StationData(), FrontRoomsMapWorld.KitFootprint, out var why);
        if (station == null) throw new InvalidOperationException("Missing the station template: " + why);
        var keep = FrontRoomsStartGroup.GalleryOn;
        FrontRoomsStartGroup.GalleryOn = gallery;
        var plan = FrontRoomsStartGroup.Plan(world.Cache, station, new GridCoord(Mathf.FloorToInt(FrontRooms3DGame.TitleCenterX / MapGrid.CellSize), 2));
        FrontRoomsStartGroup.GalleryOn = keep;
        if (!plan.Ready) return null;
        var strip = plan.layout.strip;
        var exit = FrontRoomsExitPlanner.StairFromStartGroup(world.Cache, strip, plan.exit, out _);
        world.SetStartArea(new RectInt(strip.x, strip.y, strip.w, strip.h), plan.layout.door);
        world.SetExitArea(exit.exitCell, exit.stair);
        SetField(world, "hasStation", true);
        SetField(world, "station", plan.layout);
        SetProperty(world, "StationRevision", 1);
        var ground = new Ground { world = world, built = (IDictionary)Field<object>(world, "built") };
        var centre = MapGrid.ChunkOf(plan.layout.door);
        ground.low = new GridCoord(centre.x - radius, centre.y - radius);
        ground.high = new GridCoord(centre.x + radius, centre.y + radius);
        for (var y = ground.low.y; y <= ground.high.y; y++)
        for (var x = ground.low.x; x <= ground.high.x; x++) Show(ground, new GridCoord(x, y), true);
        ground.Touch();
        return ground;
    }

    static readonly Type BuiltChunk = typeof(FrontRoomsMapWorld).GetNestedType("BuiltChunk", System.Reflection.BindingFlags.NonPublic);

    static void Show(Ground ground, GridCoord chunk, bool on)
    {
        if (!on) ground.built.Remove(chunk);
        else ground.built[chunk] = Activator.CreateInstance(BuiltChunk, true);
    }

    static GridCoord Within(Ground ground, GridCoord cell) => new GridCoord(
        Mathf.Clamp(cell.x, ground.low.x * MapGrid.ChunkCells, (ground.high.x + 1) * MapGrid.ChunkCells - 1),
        Mathf.Clamp(cell.y, ground.low.y * MapGrid.ChunkCells, (ground.high.y + 1) * MapGrid.ChunkCells - 1));

    // ---------- Areas and traces ----------

    /// <summary>
    /// circuits.txt: every chunk round 41 starts, at its first revision and after a shift, with the area each cell counts to.
    /// traces.txt: 24 floors on which a Relay walks, stands and goes away for ten minutes near a player who jumps about, while
    /// chunks come back rearranged, the EXIT moves and in the end the station goes. One line an event (0 left, 1 aged, 2 removed,
    /// 3 live, 4 not live, 5 a wall near it changes, 6 a trace asked for), and one every 256 ticks (-2) with every area's count.
    /// </summary>
    static void ExportTraces()
    {
        const int Starts = 41, Floors = 24, Ticks = 38400, Radius = 3, Sample = 256;
        var roots = new List<GameObject>();
        var circuits = Header("circuits", "seed gallery x y revision circuits digest");
        var text = Header("traces", "seed tick kind chunkX chunkY area index cells x z clock");
        try
        {
            var seeds = new List<int> { PoseSeed };
            seeds.AddRange(OfficialSeeds(Starts - 1));
            for (var r = 0; r < Starts; r++)
            {
                var ground = Level0(roots, seeds[r], r % 2 == 1, Radius);
                if (ground == null) { circuits.Append(Line(seeds[r], r % 2, 0, 0, -1)).Append('\n'); continue; }
                var areas = new FrontRoomsLampCircuits(ground.world);
                for (var revision = 0; revision < 2; revision++)
                for (var y = ground.low.y; y <= ground.high.y; y++)
                for (var x = ground.low.x; x <= ground.high.x; x++)
                {
                    var c = new GridCoord(x, y);
                    if (revision > 0)
                    {
                        if (ground.world.Cache.IsPinned(c)) continue;
                        ground.world.Cache.Shift(c);
                    }
                    var origin = MapGrid.ChunkOrigin(c);
                    var digest = new Digest();
                    for (var j = 0; j < MapGrid.ChunkCells; j++)
                    for (var i = 0; i < MapGrid.ChunkCells; i++) digest.Add(areas.CircuitOf(new GridCoord(origin.x + i, origin.y + j)).Code);
                    circuits.Append(Line(seeds[r], r % 2, x, y, revision, areas.CircuitsIn(c))).Append(' ').Append(digest).Append('\n');
                }
            }
            Write("circuits.txt", circuits);

            for (var r = 0; r < Floors; r++)
            {
                var ground = Level0(roots, seeds[r + 1], r % 2 == 1, Radius);
                if (ground == null) { text.Append(Line(seeds[r + 1], -1)).Append('\n'); continue; }
                PlayTraces(text, ground, seeds[r + 1], r % 3 == 2 ? 1f / 60f : 1f / 64f, Ticks, Sample);
            }
            Write("traces.txt", text);
        }
        finally
        {
            foreach (var root in roots) if (root != null) Object.DestroyImmediate(root);
        }
    }

    // Walks along the axes in whole 1/1024 m, so that both languages stand it on the same place to the last bit.
    sealed class Wanderer
    {
        static readonly int[] Paces = { 16, 24, 34, 36, 64 };
        readonly Ground ground;
        readonly Rolls roll;
        int goalX, goalZ, pace, left;
        bool walking;
        public int x, z, playerX, playerZ;
        public bool there = true;

        public Wanderer(Ground ground, Rolls roll)
        {
            this.ground = ground;
            this.roll = roll;
            Land();
        }

        public GridCoord Cell => new GridCoord(Mathf.FloorToInt(x / 3072f), Mathf.FloorToInt(z / 3072f));

        void Land()
        {
            var c = Somewhere(roll, ground.low, ground.high);
            x = c.x * 3072 + 1536;
            z = c.y * 3072 + 1536;
        }

        public void Step(int tick)
        {
            if (!walking && left == 0)
            {
                var what = roll.Roll(10);
                if (!there) Land();
                there = what < 9;
                if (what < 5)
                {
                    walking = true;
                    var dx = roll.Roll(13) - 6;
                    var dy = roll.Roll(13) - 6;
                    var to = Within(ground, new GridCoord(Cell.x + dx, Cell.y + dy));
                    goalX = to.x * 3072 + 512 * (1 + roll.Roll(5));
                    goalZ = to.y * 3072 + 512 * (1 + roll.Roll(5));
                    pace = Paces[roll.Roll(Paces.Length)];
                }
                else left = what < 9 ? 32 + roll.Roll(640) : 64 + roll.Roll(1200);
            }
            if (walking)
            {
                if (x != goalX) x += Mathf.Clamp(goalX - x, -pace, pace);
                else z += Mathf.Clamp(goalZ - z, -pace, pace);
                walking = x != goalX || z != goalZ;
            }
            else left--;
            if (tick % 320 != 0) return;
            var reach = roll.Roll(3) == 0 ? 3 : 9;
            var px = roll.Roll(2 * reach + 1) - reach;
            var pz = roll.Roll(2 * reach + 1) - reach;
            playerX = (Cell.x + px) * 3072 + 256 * roll.Roll(12);
            playerZ = (Cell.y + pz) * 3072 + 256 * roll.Roll(12);
        }

        public static Vector3 Metres(int x, int z) => new Vector3(x / 1024f, 0f, z / 1024f);
    }

    struct Raised
    {
        public int kind;
        public FrontRoomsRelayTraces.TraceInfo info;
        public Vector3 at;
    }

    static void PlayTraces(StringBuilder text, Ground ground, int seed, float dt, int ticks, int sample)
    {
        var world = ground.world;
        var traces = world.gameObject.AddComponent<FrontRoomsRelayTraces>();
        traces.BindForTools(world);
        var events = new List<Raised>();
        Action<FrontRoomsRelayTraces.TraceInfo> left = i => events.Add(new Raised { kind = 0, info = i, at = i.centre });
        Action<FrontRoomsRelayTraces.TraceInfo> aged = i => events.Add(new Raised { kind = 1, info = i, at = i.centre });
        Action<FrontRoomsRelayTraces.TraceInfo> removed = i => events.Add(new Raised { kind = 2, info = i, at = i.centre });
        Action<bool> near = on => events.Add(new Raised { kind = on ? 3 : 4 });
        Action<Vector3, int> wall = (at, kind) => { if (kind == FrontRoomsRelayTraces.MarkLive) events.Add(new Raised { kind = 5, at = at }); };
        FrontRoomsRelayTraces.TraceLeft += left;
        FrontRoomsRelayTraces.TraceAged += aged;
        FrontRoomsRelayTraces.TraceRemoved += removed;
        FrontRoomsRelayTraces.LiveChanged += near;
        FrontRoomsRelayTraces.WallMarked += wall;
        var order = Comparer<Raised>.Create((a, b) => ByKey(a.info.key, b.info.key));
        try
        {
            var roll = new Rolls(seed);
            var script = new Wanderer(ground, roll);
            var states = (IDictionary)Field<object>(traces, "areas");
            for (var tick = 0; tick <= ticks; tick++)
            {
                if (tick % 2048 == 2047)
                {
                    var what = roll.Roll(4);
                    var dx = roll.Roll(17) - 8;
                    var dy = roll.Roll(17) - 8;
                    var cell = new GridCoord(script.Cell.x + dx, script.Cell.y + dy);
                    var chunk = MapGrid.ChunkOf(cell);
                    if (what == 0 && !world.Cache.IsPinned(chunk))
                    {
                        world.Cache.Shift(chunk);
                        Call(traces, "OnChunkShifted", chunk);
                    }
                    if (what == 1)
                    {
                        var answer = traces.LeaveTraceAt(cell) ? 1f : 0f;
                        events.Add(new Raised { kind = 6, at = new Vector3(answer, 0f, 0f) });
                    }
                }
                if (tick == ticks * 2 / 3)
                {
                    var dx = roll.Roll(9) - 4;
                    var dy = roll.Roll(9) - 4;
                    world.SetExitArea(new GridCoord(script.Cell.x + dx, script.Cell.y + dy), true);
                }
                if (tick == ticks * 5 / 6)
                {
                    world.Cache.ClearCarve();
                    SetField(world, "hasStation", false);
                    SetProperty(world, "StationRevision", 2);
                }
                if (tick == ticks) traces.Reset();
                else
                {
                    script.Step(tick);
                    traces.TickForTools(dt, script.there, Wanderer.Metres(script.x, script.z), Wanderer.Metres(script.playerX, script.playerZ));
                }

                // What goes at once goes in no order of its own.
                for (var i = 0; i < events.Count; i++)
                {
                    var j = i;
                    while (j < events.Count && events[j].kind == 2) j++;
                    if (j <= i) continue;
                    events.Sort(i, j - i, order);
                    i = j - 1;
                }
                foreach (var e in events)
                    text.Append(Line(seed, tick, e.kind, e.info.key.chunk.x, e.info.key.chunk.y, (int)e.info.key.kind, e.info.key.index, e.info.cells,
                        Millimetres(e.at.x), Millimetres(e.at.z), Millimetres(e.kind < 3 ? e.info.at : traces.Clock))).Append('\n');
                events.Clear();
                if (tick % sample != sample - 1) continue;
                var sorted = new List<KeyValuePair<FrontRoomsLampCircuits.Key, object>>();
                foreach (DictionaryEntry pair in states) sorted.Add(new KeyValuePair<FrontRoomsLampCircuits.Key, object>((FrontRoomsLampCircuits.Key)pair.Key, pair.Value));
                sorted.Sort((a, b) => ByKey(a.Key, b.Key));
                var digest = new Digest();
                foreach (var pair in sorted)
                {
                    var type = pair.Value.GetType();
                    digest.Add(pair.Key.chunk.x, pair.Key.chunk.y, pair.Key.Code, Convert.ToInt32(type.GetField("mark").GetValue(pair.Value)),
                        (int)type.GetField("traces").GetValue(pair.Value), Millimetres((float)type.GetField("p").GetValue(pair.Value)));
                }
                text.Append(Line(seed, tick, -2, sorted.Count, traces.FreshCount, traces.TraceCount, traces.Live ? 1 : 0, Millimetres(traces.LiveNear), Millimetres(traces.RelaySpeed)))
                    .Append(' ').Append(digest).Append('\n');
            }
        }
        finally
        {
            FrontRoomsRelayTraces.TraceLeft -= left;
            FrontRoomsRelayTraces.TraceAged -= aged;
            FrontRoomsRelayTraces.TraceRemoved -= removed;
            FrontRoomsRelayTraces.LiveChanged -= near;
            FrontRoomsRelayTraces.WallMarked -= wall;
            traces.Unbind();
        }
    }

    static int ByKey(FrontRoomsLampCircuits.Key a, FrontRoomsLampCircuits.Key b) =>
        a.chunk.x != b.chunk.x ? a.chunk.x.CompareTo(b.chunk.x) : a.chunk.y != b.chunk.y ? a.chunk.y.CompareTo(b.chunk.y)
        : a.kind != b.kind ? ((int)a.kind).CompareTo((int)b.kind) : a.index.CompareTo(b.index);

    // ---------- Arrows ----------

    /// <summary>
    /// arrows.txt: 24 floors on which a Relay walks from cell to cell a quarter of a metre a line, doors open, shut and break and
    /// chunks come and go. The squares round it, the arrows it turns with their directions, and the arrows' turn itself over a
    /// wall some of whose arrows already point the way out; every fourth floor with Reduce Motion. The squares are taken at rest:
    /// how they change colour is a picture.
    /// </summary>
    static void ExportArrows()
    {
        const int Floors = 24, Steps = 400, Radius = 2, Frames = 8;
        var roots = new List<GameObject>();
        var textures = new List<Object>();
        var text = Header("arrows", "seed step x z moving squares squareDigest arrows arrowDigest turning turnDigest");
        var tune = FrontRoomsWarnTuning.Active;
        text.Append("# reach ").Append(Millimetres(tune.reach)).Append(" step ").Append(Millimetres(tune.roomStep)).Append(" hold ").Append(Millimetres(tune.holdSeconds)).Append('\n');
        var current = typeof(FrontRoomsWayCueDriver).GetProperty("Current").GetSetMethod(true);
        var plain = FrontRoomsWayCueDriver.ReduceMotionForTools;
        try
        {
            var floor = 0;
            foreach (var seed in OfficialSeeds(Floors))
            {
                var ground = Level0(roots, seed, floor % 2 == 1, Radius);
                FrontRoomsWayCueDriver.ReduceMotionForTools = floor % 4 == 3;
                floor++;
                if (ground == null) { text.Append(Line(seed, -1)).Append('\n'); continue; }
                var world = ground.world;
                var look = world.gameObject.AddComponent<FrontRoomsWarnLook>();
                SetField(look, "map", world);
                var cue = world.gameObject.AddComponent<FrontRoomsWayCueDriver>();
                Texture2D states = new Texture2D(64, 64, TextureFormat.RGBA32, false, true), turns = new Texture2D(64, 64, TextureFormat.RHalf, false, true);
                textures.Add(states);
                textures.Add(turns);
                var px = states.GetPixelData<Color32>(0);
                var tpx = turns.GetPixelData<ushort>(0);
                for (var s = 0; s < px.Length; s++)
                {
                    // One wall in five already points somewhere, wholly turned.
                    var on = s % 5 == 0;
                    px[s] = on ? new Color32(3, 3, 255, (byte)(s / 5 % 4 + 4 * (1 + s % 2))) : new Color32(0, 0, 0, 0);
                    tpx[s] = Mathf.FloatToHalf(on ? 1f : 0f);
                }
                SetField(cue, "world", world);
                SetField(cue, "bound", true);
                SetField(cue, "tex", states);
                SetField(cue, "px", px);
                SetField(cue, "turnTex", turns);
                SetField(cue, "tpx", tpx);
                current.Invoke(null, new object[] { cue });
                PlayArrows(text, ground, look, cue, seed, Steps, Frames);
                current.Invoke(null, new object[] { null });
                // Nothing of its own to let go: the textures here are this exporter's.
                SetField(cue, "bound", false);
                SetField(cue, "tex", null);
                SetField(cue, "turnTex", null);
            }
            Write("arrows.txt", text);
        }
        finally
        {
            FrontRoomsWayCueDriver.ReduceMotionForTools = plain;
            current.Invoke(null, new object[] { null });
            foreach (var root in roots) if (root != null) Object.DestroyImmediate(root);
            foreach (var texture in textures) Object.DestroyImmediate(texture);
        }
    }

    static readonly int[] StepX = { 1, 0, -1, 0 }, StepY = { 0, 1, 0, -1 };

    static void PlayArrows(StringBuilder text, Ground ground, FrontRoomsWarnLook look, FrontRoomsWayCueDriver cue, int seed, int steps, int frames)
    {
        var world = ground.world;
        var roll = new Rolls(seed);
        GridCoord cell;
        do cell = Somewhere(roll, ground.low, ground.high); while (!world.IsBuilt(cell));
        HashSet<long> open = Field<HashSet<long>>(world, "openDoors"), broken = Field<HashSet<long>>(world, "brokenDoors");
        var cells = Field<GridCoord[]>(look, "cells");
        var number = Field<float[]>(look, "number");
        var list = Field<int[]>(look, "list");
        var squares = Field<HashSet<GridCoord>>(look, "panelSet");
        var layList = Field<int[]>(cue, "layList");
        var layCell = Field<GridCoord[]>(cue, "layCell");
        var layDir = Field<sbyte[]>(cue, "towardDir");
        var layCode = Field<byte[]>(cue, "showCode");
        var layTurn = Field<float[]>(cue, "showTurn");
        int dir = 0, phase = 0, stand = 0, builtFor = -1;
        var wasMoving = false;
        var builtAt = new Vector3(1e9f, 0f, 0f);
        var player = cell;
        for (var step = 0; step < steps; step++)
        {
            var changed = false;
            if (step % 16 == 15)
            {
                var what = roll.Roll(4);
                var dx = roll.Roll(9) - 4;
                var dy = roll.Roll(9) - 4;
                var side = roll.Roll(4);
                var state = roll.Roll(3);
                var at = new GridCoord(cell.x + dx, cell.y + dy);
                var next = new GridCoord(at.x + StepX[side], at.y + StepY[side]);
                if (what < 3)
                {
                    if (world.IsBuilt(at) && world.IsBuilt(next) && world.Cache.Edge(at, next) == EdgeKind.Door)
                    {
                        var id = MapGrid.EdgeId(at, next);
                        open.Remove(id);
                        broken.Remove(id);
                        if (state == 1) open.Add(id);
                        if (state == 2) broken.Add(id);
                        changed = true;
                    }
                }
                else
                {
                    var chunk = MapGrid.ChunkOf(new GridCoord(cell.x + 3 * dx, cell.y + 3 * dy));
                    var own = chunk == MapGrid.ChunkOf(cell) || chunk == MapGrid.ChunkOf(new GridCoord(cell.x + StepX[dir], cell.y + StepY[dir]));
                    if (!own && chunk.x >= ground.low.x && chunk.x <= ground.high.x && chunk.y >= ground.low.y && chunk.y <= ground.high.y)
                    {
                        Show(ground, chunk, !ground.built.Contains(chunk));
                        changed = true;
                    }
                }
                if (changed) ground.Touch();
            }
            if (step % 100 == 0)
            {
                var dx = roll.Roll(41) - 20;
                var dy = roll.Roll(41) - 20;
                player = new GridCoord(cell.x + dx, cell.y + dy);
            }

            // From one cell's middle to the next in twelve lines; now and then it stands.
            var moving = false;
            if (phase > 0) moving = true;
            else if (stand > 0) stand--;
            else
            {
                if (roll.Roll(3) == 0) dir = roll.Roll(4);
                var next = new GridCoord(cell.x + StepX[dir], cell.y + StepY[dir]);
                if (roll.Roll(8) == 0) stand = 1 + roll.Roll(24);
                else if ((bool)Call(look, "Passable", cell, next)) moving = true;
                else dir = (dir + 1) % 4;
            }
            if (moving && ++phase == 12)
            {
                phase = 0;
                cell = new GridCoord(cell.x + StepX[dir], cell.y + StepY[dir]);
            }
            int x = cell.x * 12 + 6 + StepX[dir] * phase, z = cell.y * 12 + 6 + StepY[dir] * phase;
            var rp = new Vector3(x * .25f, 0f, z * .25f);
            var way = new Vector3(StepX[dir], 0f, StepY[dir]);

            // LateUpdate's order, with the tables' slow reading of the map left out.
            SetField(look, "clock", (step + 1) * .125f);
            if (builtFor != world.PassageRevision || (rp - builtAt).magnitude > .25f || moving != wasMoving)
            {
                Call(look, "BuildFields", rp, moving, way);
                builtAt = rp;
                wasMoving = moving;
                builtFor = world.PassageRevision;
            }
            Call(look, "PanelsTick", true, rp, changed);
            var live = 0;
            const int Window = 31;
            for (var dy = -Window; dy <= Window; dy++)
            for (var dx = -Window; dx <= Window; dx++)
            {
                var c = new GridCoord(player.x + dx, player.y + dy);
                if (!world.IsBuilt(c)) continue;
                var s = FrontRoomsWayfinding.Slot(c);
                cells[s] = c;
                number[s] = squares.Contains(c) ? 0f : 40f;
                list[live++] = s;
            }
            SetField(look, "live", live);
            Call(look, "ArrowsTick", true, rp);
            for (var i = 0; i < frames; i++) Call(cue, "TowardStep", 1f / 64f);

            var set = new List<GridCoord>(squares);
            set.Sort(ByCell);
            Digest squareDigest = new Digest(), arrowDigest = new Digest(), turnDigest = new Digest();
            foreach (var c in set) squareDigest.Add(c.x, c.y);
            var turning = new List<KeyValuePair<GridCoord, int>>();
            for (var i = 0; i < cue.TowardCells; i++) turning.Add(new KeyValuePair<GridCoord, int>(layCell[layList[i]], layList[i]));
            turning.Sort((a, b) => ByCell(a.Key, b.Key));
            var arrows = 0;
            foreach (var pair in turning)
            {
                turnDigest.Add(pair.Key.x, pair.Key.y, layCode[pair.Value], Millimetres(layTurn[pair.Value]));
                if (layDir[pair.Value] < 0) continue;
                arrows++;
                arrowDigest.Add(pair.Key.x, pair.Key.y, layDir[pair.Value]);
            }
            text.Append(Line(seed, step, x, z, moving ? 1 : 0, set.Count)).Append(' ').Append(squareDigest).Append(' ').Append(arrows).Append(' ').Append(arrowDigest)
                .Append(' ').Append(turning.Count).Append(' ').Append(turnDigest).Append('\n');
        }
    }

    static int ByCell(GridCoord a, GridCoord b) => a.y != b.y ? a.y.CompareTo(b.y) : a.x.CompareTo(b.x);

    // ---------- What a player keeps ----------

    /// <summary>
    /// records.txt: forty players over many runs, in memory only: nothing saved on this computer is read or written. Each line is
    /// one thing that happened (0 a run starts, 1 the next floor, 2 a rule, 3 the next landing line, 4 the page read, 5 a catch),
    /// what it answered and what is kept after it. The lines of player -1 say which causes of a catch were a noise.
    /// </summary>
    static void ExportRecords()
    {
        const int Players = 40, Steps = 240;
        var causes = Enum.GetValues(typeof(FrontRoomsCaughtWhy)).Length;
        var text = Header("records", "player step what with answer lineFloor lineRecord lineRule lineMs deepest runStart shown held unreadShown queued digest");
        try
        {
            for (var why = 0; why < causes; why++) text.Append(Line(-1, why, FrontRoomsCodexLines.SoundWhy((FrontRoomsCaughtWhy)why) ? 1 : 0)).Append('\n');
            for (var player = 0; player < Players; player++)
            {
                var roll = new Rolls(PoseSeed + player);
                FrontRoomsCodex.UseMemoryForTests();
                FrontRoomsRecord.UseMemoryForTests(roll.Roll(5));
                FrontRoomsCodexLines.RunStarted();
                var floor = 1;
                for (var step = 0; step < Steps; step++)
                {
                    int what = step == 0 ? 0 : roll.Roll(16), with = 0, answer = 0, lineFloor = 0, lineRecord = 0, lineRule = -1, lineMs = 0;
                    if (what == 0)
                    {
                        // FrontRoomsPhoneHost and FrontRoomsCodexLines at a run's start.
                        FrontRoomsRecord.BeginRun();
                        answer = FrontRoomsRecord.Reach(1) ? 1 : 0;
                        FrontRoomsCodexLines.RunStarted();
                        floor = 1;
                    }
                    else if (what < 4)
                    {
                        what = 1;
                        with = ++floor;
                        answer = FrontRoomsRecord.Reach(floor) ? 1 : 0;
                        FrontRoomsCodexLines.Landing(floor);
                    }
                    else if (what < 8)
                    {
                        what = 2;
                        with = roll.Roll(FrontRoomsCodex.RuleCount);
                        answer = FrontRoomsCodex.Learn((FrontRoomsRule)with) ? 1 : 0;
                    }
                    else if (what < 13)
                    {
                        what = 3;
                        if (FrontRoomsCodexLines.Next(out var line, out var seconds))
                        {
                            lineMs = Millimetres(seconds);
                            lineFloor = floor;
                            for (var i = 0; i < FrontRoomsCodex.RuleCount; i++)
                                if (line == FrontRoomsCodexLines.RuleLine((FrontRoomsRule)i)) lineRule = i;
                            if (lineRule < 0)
                            {
                                if (line != FrontRoomsRecord.LandingLine(floor)) throw new InvalidOperationException("An unknown landing line: " + line);
                                lineRecord = FrontRoomsRecord.AtRunStart;
                            }
                            answer = lineRule >= 0 ? 3 : floor > lineRecord ? 2 : 1;
                        }
                    }
                    else if (what < 15)
                    {
                        what = 4;
                        FrontRoomsCodex.MarkRead();
                    }
                    else
                    {
                        what = 5;
                        with = roll.Roll(causes);
                        var cause = new FrontRoomsCaughtCause();
                        SetProperty(cause, "Caught", true);
                        SetProperty(cause, "Why", (FrontRoomsCaughtWhy)with);
                        FrontRoomsCodexLines.Caught(cause);
                        answer = FrontRoomsCodexLines.CaughtRule(cause, out var rule) ? 1 + (int)rule : 0;
                    }
                    var digest = new Digest();
                    for (var i = 0; i < FrontRoomsCodex.KnownCount; i++) digest.Add((int)FrontRoomsCodex.LearnedAt(i));
                    digest.Add(FrontRoomsCodex.Unread ? 1 : 0, FrontRoomsRecord.Shown ? 1 : 0);
                    text.Append(Line(player, step, what, with, answer, lineFloor, lineRecord, lineRule, lineMs, FrontRoomsRecord.Deepest, FrontRoomsRecord.AtRunStart,
                        FrontRoomsCodex.ShownCount, FrontRoomsCodex.HeldCount, FrontRoomsCodex.UnreadShown ? 1 : 0, FrontRoomsCodexLines.Queued)).Append(' ').Append(digest).Append('\n');
                }
            }
            Write("records.txt", text);
        }
        finally
        {
            FrontRoomsCodex.UseMemoryForTests();
            FrontRoomsRecord.UseMemoryForTests();
        }
    }
}
#endif
