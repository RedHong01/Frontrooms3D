using System;
using System.Collections.Generic;
using System.IO;
using System.Reflection;
using FrontRooms.Map;
using UnityEngine;
using Family = FrontRoomsRoomStream.TitleFamily;
using Programme = FrontRoomsRoomStream.TitleProgramme;

public static class FrontRoomsUnrealTitleProgrammeOracle
{
    const BindingFlags Hidden = BindingFlags.Instance | BindingFlags.NonPublic;
    const int ProgrammeRows = 14, Sequences = 1038;
    static readonly Type Stream = typeof(FrontRoomsRoomStream);
    static readonly Type Slot = Stream.GetNestedType("RoomSlot", BindingFlags.NonPublic);
    static readonly MethodInfo Wanted = Stream.GetMethod("WantedFamilies", Hidden);
    static readonly MethodInfo Desired = Stream.GetMethod("FamilyForSequence", Hidden);
    static readonly MethodInfo Wake = Stream.GetMethod("WakeAt", Hidden);
    static readonly MethodInfo Door = Stream.GetMethod("DoorZoneFor", Hidden);
    static readonly MethodInfo BuildDrift = Stream.GetMethod("BuildDrift", Hidden);
    static readonly MethodInfo BuildDescent = Stream.GetMethod("BuildDescentCycle", Hidden);
    static readonly FieldInfo Vignettes = Stream.GetField("vignettes", Hidden);
    static readonly FieldInfo CurrentProgramme = Stream.GetField("programme", Hidden);
    static readonly FieldInfo Drift = Stream.GetField("driftFamilies", Hidden);
    static readonly FieldInfo Descent = Stream.GetField("descentCycle", Hidden);
    static readonly FieldInfo LobbyOnly = Stream.GetField("lobbyOnlyTitle", Hidden);
    static readonly FieldInfo FirstPlayable = Stream.GetField("firstPlayableSequence", Hidden);
    static readonly FieldInfo Slots = Stream.GetField("pool", Hidden);
    static readonly FieldInfo SlotSequence = Slot.GetField("sequence"), SlotFamily = Slot.GetField("family");

    public static void Export()
    {
        var args = Environment.GetCommandLineArgs();
        var index = Array.IndexOf(args, "-frontroomsTitleProgrammeOut");
        if (index < 0 || index + 1 >= args.Length)
            throw new ArgumentException("Pass -frontroomsTitleProgrammeOut <directory>.");
        var output = Path.GetFullPath(args[index + 1]);
        Directory.CreateDirectory(output);
        var initialProgramme = FrontRoomsRoomStream.Programme;
        var initialPool = FrontRoomsRoomStream.PoolStopsReady;
        var initialSeed = FrontRoomsRoomStream.DriftSeed;
        var initialToday = FrontRoomsDoubleDoorKit.Today;
        var initialPoolDoors = FrontRoomsDoubleDoorKit.PoolDoorsLive;
        var owner = new GameObject("Title oracle") { hideFlags = HideFlags.DontSave };
        try
        {
            var available = 0;
            foreach (Family family in Enum.GetValues(typeof(Family)))
                if (FrontRoomsTitleVignettes.Available(family)) available |= Bit(family);
            var shell = owner.AddComponent<FrontRoomsRoomStream>();
            using var writer = new BinaryWriter(File.Create(Path.Combine(output, "title-programme.bin")));
            writer.Write(0x46525431u);
            writer.Write((int)initialProgramme);
            writer.Write(initialPool);
            writer.Write(initialSeed);
            writer.Write(initialToday);
            writer.Write(initialPoolDoors);
            writer.Write(available);
            writer.Write(FrontRoomsRoomStream.RoomWidth);
            writer.Write(FrontRoomsRoomStream.RoomHeight);
            writer.Write(FrontRoomsRoomStream.RoomLength);
            writer.Write(ModuleUnits.PlayerEye);
            writer.Write(ProgrammeRows);
            writer.Write(Sequences);
            WriteProgramme(writer, shell, available, Programme.Today, true, false, true, 0, 0);
            WriteProgramme(writer, shell, available, Programme.Tour, true, false, true, 0, 0);
            WriteProgramme(writer, shell, available, Programme.Tour, false, false, true, 0, 0);
            WriteProgramme(writer, shell, available, Programme.Tour, true, false, true, 0, Bit(Family.Pool) | Bit(Family.Computer));
            WriteProgramme(writer, shell, available, Programme.Tour, true, true, true, 0, 0);
            WriteProgramme(writer, shell, available, Programme.Tour, true, false, false, 0, 0);
            WriteProgramme(writer, shell, available, Programme.Descent, true, false, true, 0, 0);
            WriteProgramme(writer, shell, available, Programme.Descent, false, false, true, 0, 0);
            WriteProgramme(writer, shell, available, Programme.Descent, true, false, true, 0, ~Bit(Family.Office));
            WriteProgramme(writer, shell, available, Programme.Drift, true, false, true, 2554, 0);
            WriteProgramme(writer, shell, available, Programme.Drift, true, false, true, -20388, 0);
            WriteProgramme(writer, shell, available, Programme.Drift, false, false, true, 20261001, Bit(Family.RunTail));
            WriteProgramme(writer, shell, available, Programme.Drift, true, false, true, int.MinValue, 0);
            WriteProgramme(writer, shell, available, Programme.Drift, true, false, true, int.MaxValue, 0);

            writer.Write(4);
            foreach (Programme programme in Enum.GetValues(typeof(Programme))) WritePhysical(writer, programme);
            Debug.Log("[TitleProgrammeOracle] exported pinned programme schedules and physical handoffs to " + output);
        }
        finally
        {
            FrontRoomsRoomStream.Programme = initialProgramme;
            FrontRoomsRoomStream.PoolStopsReady = initialPool;
            FrontRoomsRoomStream.DriftSeed = initialSeed;
            FrontRoomsDoubleDoorKit.Today = initialToday;
            FrontRoomsDoubleDoorKit.PoolDoorsLive = initialPoolDoors;
            UnityEngine.Object.DestroyImmediate(owner);
        }
    }

    static int Bit(Family family) => 1 << (int)family;

    static void WriteProgramme(BinaryWriter writer, FrontRoomsRoomStream stream, int available, Programme programme, bool pool,
        bool todayDoors, bool poolDoors, int seed, int remove)
    {
        CurrentProgramme.SetValue(stream, programme);
        FrontRoomsRoomStream.PoolStopsReady = pool;
        FrontRoomsRoomStream.DriftSeed = seed;
        FrontRoomsDoubleDoorKit.Today = todayDoors;
        FrontRoomsDoubleDoorKit.PoolDoorsLive = poolDoors;
        var wanted = (Family[])Wanted.Invoke(stream, new object[] { false });
        var built = Bit(Family.Level0);
        var bank = new FrontRoomsTitleVignette[Enum.GetValues(typeof(Family)).Length];
        if (programme != Programme.Today)
            foreach (var family in wanted)
            {
                if ((remove & Bit(family)) != 0 || (available & Bit(family)) == 0) continue;
                bank[(int)family] = new FrontRoomsTitleVignette { family = family };
                built |= Bit(family);
            }
        Vignettes.SetValue(stream, bank);
        if (programme == Programme.Drift) Drift.SetValue(stream, BuildDrift.Invoke(stream, null));
        if (programme == Programme.Descent) Descent.SetValue(stream, BuildDescent.Invoke(stream, null));

        writer.Write((int)programme);
        writer.Write(pool);
        writer.Write(todayDoors);
        writer.Write(poolDoors);
        writer.Write(seed);
        writer.Write(stream.ActiveDriftSeed);
        writer.Write(built);
        writer.Write(wanted.Length);
        foreach (var family in wanted) writer.Write((int)family);
        var slot = Activator.CreateInstance(Slot, true);
        for (var sequence = 0; sequence < Sequences; sequence++)
        {
            var desired = (Family)Desired.Invoke(stream, new object[] { sequence });
            SlotSequence.SetValue(slot, sequence);
            SlotFamily.SetValue(slot, desired);
            object[] args = { slot, 0 };
            var door = (FrontRoomsDoubleDoorKit.Zone)Door.Invoke(stream, args);
            writer.Write((int)desired);
            writer.Write((bool)Wake.Invoke(stream, new object[] { sequence }));
            writer.Write((int)door);
            writer.Write((int)args[1]);
        }
        LobbyOnly.SetValue(stream, false);
        FirstPlayable.SetValue(stream, 0);
        writer.Write((int)(Family)Desired.Invoke(stream, new object[] { 6 }));
        writer.Write((bool)Wake.Invoke(stream, new object[] { 6 }));
        LobbyOnly.SetValue(stream, true);
        FirstPlayable.SetValue(stream, -1);
    }

    static object ReadSlot(object room, string field) => Slot.GetField(field).GetValue(room);

    static void WritePhysical(BinaryWriter writer, Programme programme)
    {
        var owner = new GameObject("Title programme physical " + programme) { hideFlags = HideFlags.DontSave };
        var eye = new GameObject("Title oracle eye");
        eye.transform.SetParent(owner.transform, false);
        eye.transform.position = new Vector3(FrontRooms3DGame.TitleCenterX, ModuleUnits.PlayerEye, 0f);
        var camera = eye.AddComponent<Camera>();
        var roomStream = owner.AddComponent<FrontRoomsRoomStream>();
        FrontRoomsRoomStream.Programme = programme;
        FrontRoomsRoomStream.PoolStopsReady = true;
        FrontRoomsRoomStream.DriftSeed = 2554;
        FrontRoomsDoubleDoorKit.Today = false;
        FrontRoomsDoubleDoorKit.PoolDoorsLive = true;
        try
        {
            roomStream.Initialize(camera, FrontRoomsSurfaces.Room(RoomRule.Lobby, FrontRoomsSurfaces.Slot.Wall),
                FrontRoomsSurfaces.Room(RoomRule.Lobby, FrontRoomsSurfaces.Slot.Floor),
                FrontRoomsSurfaces.Room(RoomRule.Lobby, FrontRoomsSurfaces.Slot.Ceiling),
                FrontRoomsSurfaces.CoveBase, FrontRoomsSurfaces.TrofferLens, FrontRoomsSurfaces.CoveBase);
            var snapshots = new[] { 0, 180, 240, 460, 870, 1020, 1440, 1840, 2450, 3120, 3720 };
            writer.Write((int)programme);
            writer.Write(roomStream.VignetteCount);
            writer.Write(snapshots.Length);
            var frame = 0;
            foreach (var target in snapshots)
            {
                while (frame < target) { roomStream.Tick(1f / 60f); frame++; }
                writer.Write(frame);
                writer.Write(roomStream.CurrentRoomNumber);
                writer.Write(roomStream.FirstClosedDoorSequence());
                writer.Write(eye.transform.position.y);
                var slots = (Array)Slots.GetValue(roomStream);
                writer.Write(slots.Length);
                foreach (var room in slots)
                {
                    writer.Write((int)ReadSlot(room, "sequence"));
                    writer.Write((int)(Family)ReadSlot(room, "family"));
                    writer.Write((int)(FrontRoomsDoubleDoorKit.Zone)ReadSlot(room, "doorZone"));
                    writer.Write((bool)ReadSlot(room, "connected"));
                    writer.Write((bool)ReadSlot(room, "doorOpening"));
                    writer.Write((bool)ReadSlot(room, "doorOpen"));
                    writer.Write((bool)ReadSlot(room, "doorBroken"));
                    writer.Write((float)ReadSlot(room, "doorProgress"));
                    writer.Write(((GameObject)ReadSlot(room, "root")).transform.position.y);
                }
            }
            var terminal = roomStream.FirstClosedDoorSequence();
            if (terminal < 0) throw new InvalidOperationException("No title terminal at physical handoff.");
            roomStream.EndStreamAt(terminal, 8f);
            writer.Write(roomStream.TerminalSequence);
            writer.Write((int)roomStream.FamilyAt(terminal));
            writer.Write(eye.transform.position.y);
        }
        finally { UnityEngine.Object.DestroyImmediate(owner); }
    }
}
