#if FRONTROOMS_RELAY_V2
using System;
using System.Collections.Generic;
using System.IO;
using System.Reflection;
using FrontRooms.Map;
using UnityEngine;

public static class FrontRoomsUnrealRelayPerceptionOracle
{
    const BindingFlags Private = BindingFlags.Instance | BindingFlags.NonPublic;
    const int Cases = 7, Frames = 12, Extent = 38;
    static readonly Type Hunter = typeof(FrontRoomsMapHunter);
    static readonly MethodInfo SetMotion = Hunter.GetMethod("SetState", Private);
    static readonly MethodInfo Root = Hunter.GetMethod("RouteCell", Private);
    static readonly MethodInfo FindOpening = Hunter.GetMethod("TrySourceEdge", Private);
    static readonly MethodInfo ClearSight = Hunter.GetMethod("SightClearsSenseV2", Private);
    static readonly MethodInfo Flush = Hunter.GetMethod("FlushSenseV2", Private);
    static readonly MethodInfo CurrentSight = Hunter.GetMethod("SightNowV2", Private);
    static readonly FieldInfo Clock = Hunter.GetField("clock", Private), Rng = Hunter.GetField("rng", Private);
    static readonly FieldInfo Fading = Hunter.GetField("fadingV2", Private), Spent = Hunter.GetField("cautiousUsedV2", Private);
    static readonly FieldInfo SeenHeard = Hunter.GetField("lastKnownHeardV2", Private);
    static readonly FieldInfo Lock = Hunter.GetField("lockHoldV2", Private), SightEye = Hunter.GetField("sightEye", Private);
    static readonly PropertyInfo Sees = Hunter.GetProperty("SeesPlayer");
    static readonly GridCoord[] Steps = { new GridCoord(1, 0), new GridCoord(-1, 0), new GridCoord(0, 1), new GridCoord(0, -1) };
    static readonly string[] Motions = { "Dormant", "Away", "Arrive", "Listen", "Hunt", "Search", "Wander", "Chase", "BreakDoor", "Withdraw" };

    public static void Export()
    {
        var args = Environment.GetCommandLineArgs();
        var index = Array.IndexOf(args, "-frontroomsRelayPerceptionOut");
        if (index < 0 || index + 1 >= args.Length)
            throw new ArgumentException("Pass -frontroomsRelayPerceptionOut <directory>.");
        var output = Path.GetFullPath(args[index + 1]);
        Directory.CreateDirectory(output);
        var roots = new List<GameObject>();
        try
        {
            var factory = typeof(FrontRoomsMapInteractionTests).GetMethod("World", BindingFlags.Static | BindingFlags.NonPublic);
            var world = (FrontRoomsMapWorld)factory.Invoke(null, new object[] { roots, FrontRoomsLevelProfiles.Resolve(), -91f, "Relay perception differential" });
            world.BuildForCapture();
            var spawn = world.CellOf(world.SpawnWorldPosition);
            var anchor = FindAnchor(world, spawn);
            var ear = new FrontRoomsMapPathField(90f);
            ear.Build(world, anchor);
            var far = FindCell(world, anchor, c => CellsApart(c, anchor) > 3 && ear.DistanceTo(c) < 33f);
            var other = FindCell(world, anchor, c => CellsApart(c, anchor) > 3 && CellsApart(c, far) > 3 && ear.DistanceTo(c) < 40f);
            var opening = FindDoor(world, anchor, ear);
            var fixture = Path.Combine(output, "relay-perception.bin");
            using var writer = new BinaryWriter(File.Create(fixture));
            writer.Write(0x46525331u);
            WriteMap(writer, world, anchor);
            writer.Write(Cases);
            writer.Write(Frames);
            for (var row = 0; row < Cases; row++) Drive(writer, world, anchor, far, other, opening, row);
            Debug.Log("[RelayPerceptionOracle] wrote " + Cases * Frames + " source hunter operations to " + fixture);
        }
        finally
        {
            foreach (var root in roots)
                if (root != null) UnityEngine.Object.DestroyImmediate(root);
        }
    }

    static int CellsApart(GridCoord a, GridCoord b) => Mathf.Max(Mathf.Abs(a.x - b.x), Mathf.Abs(a.y - b.y));

    static bool Allowed(FrontRoomsMapWorld world, GridCoord c) => world.IsBuilt(c) && !world.InStartArea(c) && !world.InStairwell(c);

    static GridCoord FindCell(FrontRoomsMapWorld world, GridCoord anchor, Func<GridCoord, bool> matches)
    {
        for (var radius = 0; radius <= 19; radius++)
        for (var y = anchor.y - radius; y <= anchor.y + radius; y++)
        for (var x = anchor.x - radius; x <= anchor.x + radius; x++)
        {
            var c = new GridCoord(x, y);
            if (CellsApart(c, anchor) == radius && Allowed(world, c) && matches(c)) return c;
        }
        throw new InvalidOperationException("Could not find distinct loaded Relay hearing cells.");
    }

    static GridCoord FindAnchor(FrontRoomsMapWorld world, GridCoord centre) =>
        FindCell(world, centre, c => world.PassageBetween(c, c + new GridCoord(0, 1)) == FrontRoomsMapWorld.Passage.Open);

    static Vector3 FindDoor(FrontRoomsMapWorld world, GridCoord anchor, FrontRoomsMapPathField ear)
    {
        foreach (var d in Steps)
        {
            var near = FindCell(world, anchor, c => Allowed(world, c + d) && ear.DistanceTo(c) < 55f
                && world.PassageBetween(c, c + d) == FrontRoomsMapWorld.Passage.ClosedDoor);
            return world.CrossingPoint(near, near + d);
        }
        throw new InvalidOperationException("Could not find a real shut door.");
    }

    static void WritePoint(BinaryWriter writer, Vector3 p)
    {
        writer.Write(p.x);
        writer.Write(p.y);
        writer.Write(p.z);
    }

    static void WriteCell(BinaryWriter writer, GridCoord c)
    {
        writer.Write(c.x);
        writer.Write(c.y);
    }

    static void WriteMap(BinaryWriter writer, FrontRoomsMapWorld world, GridCoord anchor)
    {
        var cells = new List<GridCoord>();
        for (var y = anchor.y - Extent; y <= anchor.y + Extent; y++)
        for (var x = anchor.x - Extent; x <= anchor.x + Extent; x++)
            if (world.IsBuilt(new GridCoord(x, y))) cells.Add(new GridCoord(x, y));
        writer.Write(cells.Count);
        foreach (var c in cells)
        {
            WriteCell(writer, c);
            writer.Write(Allowed(world, c));
            WritePoint(writer, world.CellCenter(c));
            foreach (var d in Steps)
            {
                var n = c + d;
                var kind = world.PassageBetween(c, n) switch
                {
                    FrontRoomsMapWorld.Passage.Open => 1,
                    FrontRoomsMapWorld.Passage.ClosedDoor => 2,
                    FrontRoomsMapWorld.Passage.Ajar => 2,
                    FrontRoomsMapWorld.Passage.Glass => 3,
                    _ => 0
                };
                writer.Write(kind);
                writer.Write(world.OpeningCostBetween(c, n));
            }
        }
    }

    static void Drive(BinaryWriter writer, FrontRoomsMapWorld world, GridCoord anchor, GridCoord far, GridCoord other, Vector3 opening, int row)
    {
        var feet = world.CellCenter(anchor);
        var farPoint = world.CellCenter(far);
        var otherPoint = world.CellCenter(other);
        var h = new FrontRoomsMapHunter(world, null, null, null, 159 + row * 2);
        h.DebugPlace(feet, Vector3.forward);
        for (var frame = 0; frame < Frames; frame++)
        {
            var time = frame switch
            {
                0 => 0f, 1 => .2f, 2 => 1.6f, 3 => 4f, 4 => 4.1f, 5 => 4.2f, 6 => 4.4f,
                7 => 4.6f, 8 => 6.2f, 9 => 6.3f, 10 => 6.4f, _ => 12.5f
            };
            var motion = row switch
            {
                0 => frame == 1 ? 5 : 4,
                3 => frame < 4 ? 8 : frame == 5 ? 7 : 4,
                4 => frame < 2 ? 9 : 4,
                5 => frame < 7 ? 7 : 4,
                6 => frame == 2 ? 1 : 4,
                _ => 4
            };
            var operation = row == 3 && (frame == 3 || frame == 4 || frame == 6) ? 1
                : row == 5 && (frame == 4 || frame == 8) ? 2 : 0;
            var source = row switch
            {
                0 => frame < 3 || frame == 5 ? feet : frame == 6 ? otherPoint : farPoint,
                1 => frame < 10 ? farPoint : otherPoint,
                2 => frame < 8 ? opening : farPoint,
                3 => frame == 1 ? feet : frame < 2 ? farPoint : otherPoint,
                4 => frame < 5 ? farPoint : otherPoint,
                5 => frame % 2 == 0 ? farPoint : otherPoint,
                _ => frame % 2 == 0 ? feet : otherPoint
            };
            var loudness = row == 0 && frame == 5 ? 1f : row == 0 && frame == 6 ? 0f
                : row == 1 ? 45f
                : row == 2 ? frame == 0 ? 1000f : 70f
                : row == 3 && frame == 1 ? 20f
                : row == 4 ? 76f : row == 6 && frame == 10 ? 1f : 1000f;
            Clock.SetValue(h, time);
            SetMotion.Invoke(h, new[] { Enum.Parse(h.State.GetType(), Motions[motion]) });
            Fading.SetValue(h, row == 4);
            Lock.SetValue(h, row == 6 && (frame == 1 || frame == 3) ? .7f : 0f);
            SightEye.SetValue(h, feet + new Vector3(0f, 1.6f, 1f));
            Sees.SetValue(h, row == 5 && (frame == 2 || frame == 3));
            var seesNow = (bool)CurrentSight.Invoke(h, null);
            var routeCell = (GridCoord)Root.Invoke(h, new object[] { world.CellOf(h.Position) });
            var rngBefore = (uint)Rng.GetValue(h);
            var preReleased = h.Released;
            var preFade = (bool)Fading.GetValue(h);
            var preSpent = (bool)Spent.GetValue(h);
            var preLock = h.LockingOn;
            var cell = world.CellOf(source);
            object[] edgeArgs = { source, cell, null };
            FindOpening.Invoke(h, edgeArgs);
            var opposite = (GridCoord?)edgeArgs[2];
            if (opposite.HasValue)
            {
                var offset = world.CrossingPoint(cell, opposite.Value) - source;
                offset.y = 0f;
                if (offset.magnitude > .20f) opposite = null;
            }
            if (operation == 0) h.Noise(source, loudness);
            else if (operation == 1) Flush.Invoke(h, null);
            else ClearSight.Invoke(h, null);

            var flags = (preReleased ? 1 : 0) | (preLock ? 2 : 0) | (seesNow ? 4 : 0) | (preFade ? 8 : 0) | (preSpent ? 16 : 0);
            var response = (int)h.LastHeard;
            var heard = response > 2 ? 2 : response == 2 ? 1 : 0;
            writer.Write(operation);
            writer.Write(time);
            writer.Write(motion);
            writer.Write(flags);
            WriteCell(writer, routeCell);
            writer.Write(rngBefore);
            WritePoint(writer, source);
            writer.Write(heard);
            WriteCell(writer, cell);
            writer.Write(opposite.HasValue);
            WriteCell(writer, opposite ?? cell);
            writer.Write(h.LastHeardMetres);
            writer.Write(h.LastHeardRange);
            writer.Write(h.LastHeardMargin);
            writer.Write(h.LastHeardK);
            writer.Write(response);
            var link = h.SenseLink;
            writer.Write(link.Active);
            writer.Write(h.SenseQueued);
            WriteCell(writer, link.Cell);
            WritePoint(writer, link.Point);
            writer.Write(link.K);
            writer.Write(link.Margin);
            writer.Write(link.MarginNow);
            writer.Write(link.Age);
            writer.Write(link.Repeats);
            writer.Write(link.Cautious);
            writer.Write(h.HeardLinks);
            writer.Write(h.HeardRetargets);
            writer.Write(h.HeardRetargetsTotal);
            writer.Write((bool)SeenHeard.GetValue(h));
            WritePoint(writer, h.LastKnownPoint);
        }
    }
}
#endif
