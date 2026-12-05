using System;
using System.Collections;
using System.Collections.Generic;
using System.IO;
using System.Reflection;
using FrontRooms.Map;
using UnityEngine;

public static class FrontRoomsUnrealWarningLampOracle
{
    const int Seed = 2554, Cases = 4, Frames = 1200, Extent = 37;
    const float Dt = 1f / 60f;
    const BindingFlags Private = BindingFlags.Instance | BindingFlags.NonPublic;
    static readonly Type World = typeof(FrontRoomsMapWorld);
    static readonly MethodInfo AdvanceOverrides = World.GetMethod("TickLampOverrides", Private);
    static readonly MethodInfo AdvanceHolds = World.GetMethod("TickLampHolds", Private);
    static readonly FieldInfo Overrides = World.GetField("lampOverrides", Private);
    static readonly FieldInfo NextId = World.GetField("nextLampOverride", Private);
    static readonly MethodInfo Reduced = typeof(FrontRoomsSettings).GetMethod("SetReduceFlashing", BindingFlags.Public | BindingFlags.Static);
    static readonly GridCoord[] Steps = { new GridCoord(1, 0), new GridCoord(-1, 0), new GridCoord(0, 1), new GridCoord(0, -1) };

    public static void Export()
    {
        var args = Environment.GetCommandLineArgs();
        var index = Array.IndexOf(args, "-frontroomsWarningLampOut");
        if (index < 0 || index + 1 >= args.Length)
            throw new ArgumentException("Pass -frontroomsWarningLampOut <directory>.");
        var output = Path.GetFullPath(args[index + 1]);
        Directory.CreateDirectory(output);
        var roots = new List<GameObject>();
        var reduceBefore = FrontRoomsSettings.ReduceFlashing;
        try
        {
            var factory = typeof(FrontRoomsMapInteractionTests).GetMethod("World", BindingFlags.Static | BindingFlags.NonPublic);
            var world = (FrontRoomsMapWorld)factory.Invoke(null, new object[] { roots, FrontRoomsLevelProfiles.Resolve(), -91f, "Relay warning lamp differential" });
            world.BuildForCapture();
            var players = FindRooms(world);
            var player = players[0];
            var alternate = players[1];
            var room = new List<GridCoord>();
            FrontRoomsWayfinding.RoomSet(world, player, room);
            var modes = new[] { ModuleLamp.Stutter, ModuleLamp.Failing, ModuleLamp.Dead };
            var assigned = 0;
            foreach (var cell in room)
            {
                if (world.LampLevel(cell) == FrontRoomsMapWorld.NoLamp) continue;
                world.SetLampMode(cell, modes[assigned++]);
                if (assigned == modes.Length) break;
            }
            if (assigned != modes.Length) throw new InvalidOperationException("The fixture needs built hold and ambient lamps.");

            var file = Path.Combine(output, "warn-lamps.bin");
            using var writer = new BinaryWriter(File.Create(file));
            writer.Write(0x46525731u);
            writer.Write(Seed);
            writer.Write(world.Profile != null ? world.Profile.lightRadius : 16f);
            WriteMap(writer, world, player);
            writer.Write(Cases);
            writer.Write(Frames);
            for (var row = 0; row < Cases; row++)
                Drive(writer, world, row, player, alternate);
            Debug.Log("[WarningLampOracle] wrote " + Cases * Frames + " source lamp frames to " + file);
        }
        finally
        {
            Reduced.Invoke(null, new object[] { reduceBefore });
            foreach (var root in roots)
                if (root != null) UnityEngine.Object.DestroyImmediate(root);
        }
    }

    public static void ExportHold()
    {
        var args = Environment.GetCommandLineArgs();
        var index = Array.IndexOf(args, "-frontroomsWarningHoldOut");
        if (index < 0 || index + 1 >= args.Length)
            throw new ArgumentException("Pass -frontroomsWarningHoldOut <directory>.");
        var output = Path.GetFullPath(args[index + 1]);
        Directory.CreateDirectory(output);
        var roots = new List<GameObject>();
        var reduceBefore = FrontRoomsSettings.ReduceFlashing;
        try
        {
            var factory = typeof(FrontRoomsMapInteractionTests).GetMethod("World", BindingFlags.Static | BindingFlags.NonPublic);
            var world = (FrontRoomsMapWorld)factory.Invoke(null, new object[] { roots, FrontRoomsLevelProfiles.Resolve(), -91f, "Relay held lamp differential" });
            world.BuildForCapture();
            var room = new List<GridCoord>();
            FrontRoomsWayfinding.RoomSet(world, FindRooms(world)[0], room);
            var cell = room.Find(c => world.LampLevel(c) != FrontRoomsMapWorld.NoLamp);
            var fixtures = (IDictionary)World.GetField("fixtureByCell", Private).GetValue(world);
            var fixture = fixtures[cell] ?? throw new InvalidOperationException("A built lamp fixture is required.");
            var holds = (IDictionary)World.GetField("lampHolds", Private).GetValue(world);
            var tick = World.GetMethod("LampTick", Private);
            var type = fixture.GetType();
            void Set(string field, object value) => type.GetField(field).SetValue(fixture, value);

            var file = Path.Combine(output, "warn-hold.bin");
            using var writer = new BinaryWriter(File.Create(file));
            writer.Write(0x46524831u);
            writer.Write(4);
            writer.Write(600);
            for (var row = 0; row < 4; row++)
            {
                var reduced = (row & 1) != 0;
                var mode = row < 2 ? ModuleLamp.Stutter : ModuleLamp.Failing;
                var look = row < 2 ? ModuleLamp.Steady : ModuleLamp.Dim;
                var phase = row < 2 ? 1.27f : 5.2f;
                var seed = 31415u + (uint)row;
                var initial = row < 2 ? .91f : .45f;
                Reduced.Invoke(null, new object[] { reduced });
                holds.Remove(cell);
                world.SetLampMode(cell, mode);
                Set("hold", null);
                Set("flash", null);
                Set("rng", seed);
                Set("phase", phase);
                Set("nextEvent", .75f);
                Set("eventEnd", 0f);
                Set("clock", 0f);
                Set("baseLevel", initial);
                Set("level", initial);
                Set("gain", 1f);
                Set("episodeDips", (byte)0);
                Set("dropping", false);
                Set("dropStart", float.NegativeInfinity);
                Set("dropEnd", float.NegativeInfinity);

                writer.Write(reduced);
                writer.Write((int)mode);
                writer.Write((int)look);
                writer.Write(phase);
                writer.Write(seed);
                writer.Write(initial);
                for (var frame = 0; frame < 600; frame++)
                {
                    var action = frame == 5 || frame == 206 ? 1 : frame == 132 || frame == 333 ? 2 : 0;
                    var fromLevel = world.LampBaseLevel(cell);
                    var wait = frame == 132 ? 2.5f : 0f;
                    var seconds = action == 1 ? reduced ? .5f : .3f : 1.2f;
                    if (action == 1) world.SetLampHold(cell, look, seconds);
                    if (action == 2) world.ReleaseLampHold(cell, wait, seconds);
                    AdvanceHolds.Invoke(world, new object[] { Dt });
                    var active = world.LampHoldForTools(cell, out var weight, out var source, out var releasing, out var delay);
                    Set("clock", Field<float>(fixture, "clock") + Dt);
                    tick.Invoke(world, new[] { fixture });
                    writer.Write(action);
                    writer.Write(fromLevel);
                    writer.Write(wait);
                    writer.Write(seconds);
                    writer.Write(active);
                    writer.Write(weight);
                    writer.Write(source);
                    writer.Write(releasing);
                    writer.Write(delay);
                    writer.Write(world.LampBaseLevel(cell));
                    writer.Write(Field<uint>(fixture, "rng"));
                    writer.Write(Field<float>(fixture, "gain"));
                }
            }
            Debug.Log("[WarningLampOracle] wrote 2400 actual held-fixture frames to " + file);
        }
        finally
        {
            Reduced.Invoke(null, new object[] { reduceBefore });
            foreach (var root in roots)
                if (root != null) UnityEngine.Object.DestroyImmediate(root);
        }
    }

    static GridCoord[] FindRooms(FrontRoomsMapWorld world)
    {
        var anchor = world.CellOf(world.SpawnWorldPosition);
        var nearby = new List<GridCoord>();
        var seen = new HashSet<GridCoord>();
        var room = new List<GridCoord>();
        for (var y = anchor.y - 10; y <= anchor.y + 10; y++)
        for (var x = anchor.x - 10; x <= anchor.x + 10; x++)
        {
            var cell = new GridCoord(x, y);
            if (!world.IsBuilt(cell) || seen.Contains(cell)) continue;
            FrontRoomsWayfinding.RoomSet(world, cell, room);
            var lamps = 0;
            foreach (var c in room)
            {
                seen.Add(c);
                if (world.LampLevel(c) != FrontRoomsMapWorld.NoLamp && world.LampModeOf(c) != ModuleLamp.Off) lamps++;
            }
            if (lamps >= 4) nearby.Add(cell);
            if (nearby.Count == 2) return nearby.ToArray();
        }
        throw new InvalidOperationException("Two different rooms with at least four built lamps are required.");
    }

    static void WritePoint(BinaryWriter w, Vector3 p) { w.Write(p.x); w.Write(p.y); w.Write(p.z); }
    static void WriteCell(BinaryWriter w, GridCoord c) { w.Write(c.x); w.Write(c.y); }
    static void WriteCells(BinaryWriter w, IReadOnlyList<GridCoord> cells)
    {
        w.Write(cells.Count);
        foreach (var cell in cells) WriteCell(w, cell);
    }

    static void WriteMap(BinaryWriter w, FrontRoomsMapWorld world, GridCoord anchor)
    {
        var cells = new List<GridCoord>();
        for (var y = anchor.y - Extent; y <= anchor.y + Extent; y++)
        for (var x = anchor.x - Extent; x <= anchor.x + Extent; x++)
            if (world.IsBuilt(new GridCoord(x, y))) cells.Add(new GridCoord(x, y));
        w.Write(cells.Count);
        foreach (var c in cells)
        {
            WriteCell(w, c);
            WritePoint(w, world.CellCenter(c));
            WriteCell(w, world.ZoneOf(c).id);
            w.Write(world.LampLevel(c) == FrontRoomsMapWorld.NoLamp ? -1 : (int)world.LampModeOf(c));
            var chunk = MapGrid.ChunkOf(c);
            var origin = MapGrid.ChunkOrigin(chunk);
            var match = new CellRect();
            if (world.Cache.TryGetGenerated(chunk, out var data))
                for (var r = data.rooms.Length - 1; r >= 0; r--)
                {
                    var rect = data.rooms[r];
                    if (!rect.Contains(c.x - origin.x, c.y - origin.y)) continue;
                    match = new CellRect(origin.x + rect.x, origin.y + rect.y, rect.w, rect.h);
                    break;
                }
            w.Write(match.x);
            w.Write(match.y);
            w.Write(match.w);
            w.Write(match.h);
            foreach (var d in Steps) w.Write((int)world.Cache.Edge(c, c + d));
        }
    }

    static T Field<T>(object item, string name) => (T)item.GetType().GetField(name).GetValue(item);

    static void Drive(BinaryWriter w, FrontRoomsMapWorld world, int row, GridCoord player, GridCoord alternate)
    {
        var warning = new FrontRoomsWarnLamps(world, Seed);
        var seenBurst = false;
        var lampsInBurst = 0;
        var burstAt = Vector3.zero;
        warning.WarnBurst += (center, count) => { seenBurst = true; burstAt = center; lampsInBurst = count; };
        var previousReduced = FrontRoomsSettings.ReduceFlashing;
        var sampleRoom = new List<GridCoord>();
        var weights = new List<(GridCoord cell, float weight)>();
        for (var frame = 0; frame < Frames; frame++)
        {
            var stage = frame < 15 || (frame >= 720 && frame < 815) ? 0 : frame < 270 || frame >= 815 ? 1 : 2;
            var locked = frame >= 400 && frame < 540;
            var reduced = row == 1 || (row == 3 && frame >= 620);
            if (reduced != previousReduced) Reduced.Invoke(null, new object[] { reduced });
            previousReduced = reduced;
            var at = row == 3 && frame >= 300 && frame < 650 ? alternate : player;
            var relay = row == 2 ? at : player + new GridCoord(22, 22);
            var from = (int)NextId.GetValue(world);
            seenBurst = false;

            weights.Clear();
            if (frame == 0 || frame == 15 || frame == 300 || frame == 650 || frame == 815)
            {
                FrontRoomsWayfinding.RoomSet(world, at, sampleRoom);
                foreach (var cell in sampleRoom) weights.Add((cell, world.LampHoldWeight(cell)));
            }
            warning.Tick(Dt, stage, locked, world.CellCenter(at), world.CellCenter(relay));

            w.Write(stage);
            w.Write(locked);
            w.Write(reduced);
            WriteCell(w, at);
            WriteCell(w, relay);
            w.Write(weights.Count);
            foreach (var pair in weights) { WriteCell(w, pair.cell); w.Write(pair.weight); }
            w.Write(seenBurst);
            if (seenBurst) { WritePoint(w, burstAt); w.Write(lampsInBurst); }
            w.Write(warning.Bursting);
            w.Write(warning.BurstCount);
            WriteCells(w, warning.RoomSet);
            WriteCells(w, warning.LiveLamps);
            WriteCells(w, warning.HeldCells);
            WriteCells(w, warning.HeldFlickering);

            var active = (IList)Overrides.GetValue(world);
            var newDips = new List<object>();
            foreach (var item in active)
                if (Field<int>(item, "id") > from) newDips.Add(item);
            w.Write(newDips.Count);
            foreach (var item in newDips)
            {
                WriteCell(w, Field<GridCoord>(item, "cell"));
                w.Write(Field<float>(item, "multiplier"));
                w.Write(Field<float>(item, "hold"));
                w.Write(Field<float>(item, "attack"));
                w.Write(Field<float>(item, "release"));
                w.Write(Field<float>(item, "tail"));
            }

            AdvanceHolds.Invoke(world, new object[] { Dt });
            AdvanceOverrides.Invoke(world, new object[] { Dt });
            var applied = new Dictionary<GridCoord, float>();
            foreach (var item in (IList)Overrides.GetValue(world))
            {
                var c = Field<GridCoord>(item, "cell");
                var gain = 1f + (Field<float>(item, "multiplier") - 1f) * Field<float>(item, "weight");
                applied[c] = applied.TryGetValue(c, out var old) ? Mathf.Min(old, gain) : gain;
            }
            w.Write(world.LampOverrideCount);
            w.Write(applied.Count);
            foreach (var pair in applied) { WriteCell(w, pair.Key); w.Write(pair.Value); }
        }
        warning.Reset();
        AdvanceOverrides.Invoke(world, new object[] { 2f });
        AdvanceHolds.Invoke(world, new object[] { 2f });
        AdvanceHolds.Invoke(world, new object[] { 2f });
    }
}
