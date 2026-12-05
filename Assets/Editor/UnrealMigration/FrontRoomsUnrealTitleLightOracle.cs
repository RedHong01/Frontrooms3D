using System;
using System.IO;
using System.Reflection;
using FrontRooms.Map;
using UnityEngine;
using UnityEngine.Rendering.Universal;
using Family = FrontRoomsRoomStream.TitleFamily;
using Programme = FrontRoomsRoomStream.TitleProgramme;

public static class FrontRoomsUnrealTitleLightOracle
{
    const BindingFlags Hidden = BindingFlags.Instance | BindingFlags.NonPublic;
    const BindingFlags HiddenStatic = BindingFlags.Static | BindingFlags.NonPublic;
    static readonly Type Stream = typeof(FrontRoomsRoomStream);
    static readonly Type Slot = Stream.GetNestedType("RoomSlot", BindingFlags.NonPublic);
    static readonly MethodInfo Compute = Stream.GetMethod("LightGateCompute", Hidden);
    static readonly MethodInfo ReadDoor = Stream.GetMethod("LightGateDoorState", HiddenStatic);

    static T Get<T>(object stream, string name) => (T)Stream.GetField(name, Hidden).GetValue(stream);
    static T GetSlot<T>(object room, string name) => (T)Slot.GetField(name).GetValue(room);

    public static void Export()
    {
        var args = Environment.GetCommandLineArgs();
        int option = Array.IndexOf(args, "-frontroomsTitleLightOut");
        if (option < 0 || option + 1 >= args.Length)
            throw new ArgumentException("Pass -frontroomsTitleLightOut <directory>.");
        var output = Path.GetFullPath(args[option + 1]);
        Directory.CreateDirectory(output);
        var initialProgramme = FrontRoomsRoomStream.Programme;
        var initialPool = FrontRoomsRoomStream.PoolStopsReady;
        var initialDrift = FrontRoomsRoomStream.DriftSeed;
        var initialDoor = FrontRoomsDoubleDoorKit.Today;
        var initialPoolDoor = FrontRoomsDoubleDoorKit.PoolDoorsLive;
        try
        {
            using var writer = new BinaryWriter(File.Create(Path.Combine(output, "title-light.bin")));
            writer.Write(0x46524C31u);
            var game = typeof(FrontRooms3DGame);
            writer.Write((float)game.GetField("StartupCurtainSeconds", HiddenStatic).GetRawConstantValue());
            writer.Write(FrontRooms3DGame.WarmPassCapSeconds);
            writer.Write(((Vector3)game.GetField("SlotOffset", HiddenStatic).GetValue(null)).x);
            writer.Write(FrontRoomsRoomStream.RoomLength * ((int)game.GetField("SlotDoorK", HiddenStatic).GetRawConstantValue() + .5f));
            var programmes = new[] { Programme.Today, Programme.Tour, Programme.Drift, Programme.Descent };
            writer.Write(programmes.Length);
            foreach (var programme in programmes) WriteProgramme(writer, programme);
        }
        finally
        {
            FrontRoomsRoomStream.Programme = initialProgramme;
            FrontRoomsRoomStream.PoolStopsReady = initialPool;
            FrontRoomsRoomStream.DriftSeed = initialDrift;
            FrontRoomsDoubleDoorKit.Today = initialDoor;
            FrontRoomsDoubleDoorKit.PoolDoorsLive = initialPoolDoor;
        }
        Debug.Log("FrontRooms title light oracle wrote " + Path.Combine(output, "title-light.bin"));
    }

    static void WriteProgramme(BinaryWriter writer, Programme programme)
    {
        var owner = new GameObject("Title light oracle " + programme) { hideFlags = HideFlags.DontSave };
        var eye = new GameObject("Title light oracle eye");
        eye.transform.SetParent(owner.transform, false);
        eye.transform.position = new Vector3(FrontRooms3DGame.TitleCenterX, ModuleUnits.PlayerEye, 0f);
        var camera = eye.AddComponent<Camera>();
        var rooms = owner.AddComponent<FrontRoomsRoomStream>();
        FrontRoomsRoomStream.Programme = programme;
        FrontRoomsRoomStream.PoolStopsReady = true;
        FrontRoomsRoomStream.DriftSeed = 2554;
        FrontRoomsDoubleDoorKit.Today = false;
        FrontRoomsDoubleDoorKit.PoolDoorsLive = true;
        try
        {
            rooms.Initialize(camera, FrontRoomsSurfaces.Room(RoomRule.Lobby, FrontRoomsSurfaces.Slot.Wall),
                FrontRoomsSurfaces.Room(RoomRule.Lobby, FrontRoomsSurfaces.Slot.Floor),
                FrontRoomsSurfaces.Room(RoomRule.Lobby, FrontRoomsSurfaces.Slot.Ceiling),
                FrontRoomsSurfaces.CoveBase, FrontRoomsSurfaces.TrofferLens, FrontRoomsSurfaces.CoveBase);
            writer.Write((int)programme);
            var targets = new[] { 0, 123, 180, 240, 460, 870, 1020, 1440, 1840, 2450, 3120, 3720, 5400, 7200, 10800 };
            writer.Write(targets.Length + 2);
            int frame = 0;
            foreach (int target in targets)
            {
                while (frame < target) { rooms.Tick(1f / 60f); ++frame; }
                WriteFrame(writer, rooms, frame);
            }
            rooms.EndStreamAt(rooms.FirstClosedDoorSequence(), 8f);
            WriteFrame(writer, rooms, frame + 1);
            foreach (var room in Get<Array>(rooms, "pool"))
                foreach (Light lamp in GetSlot<Light[]>(room, "roomLights") ?? Array.Empty<Light>())
                {
                    if (!lamp) continue;
                    var urp = lamp.GetComponent<UniversalAdditionalLightData>();
                    if (urp) UnityEngine.Object.DestroyImmediate(urp);
                    UnityEngine.Object.DestroyImmediate(lamp);
                }
            rooms.CloseTerminalDoor();
            WriteFrame(writer, rooms, frame + 2);
        }
        finally { UnityEngine.Object.DestroyImmediate(owner); }
    }

    static void WriteFrame(BinaryWriter writer, FrontRoomsRoomStream stream, int frame)
    {
        writer.Write(frame);
        float center = Get<float>(stream, "centerX");
        writer.Write(center);
        writer.Write(Get<int>(stream, "terminalSequence"));
        writer.Write(Get<bool>(stream, "frozen"));
        writer.Write(Get<bool>(stream, "terminalLocked"));
        var pool = Get<Array>(stream, "pool");
        writer.Write(pool.Length);
        float diffuser = Mathf.Lerp(.45f, 1f, Mathf.Clamp01(Get<float>(stream, "diffuseCoefficient")));
        foreach (var room in pool)
        {
            writer.Write(GetSlot<int>(room, "sequence"));
            writer.Write(GetSlot<float>(room, "startZ"));
            writer.Write(GetSlot<float>(room, "endZ"));
            writer.Write((byte)GetSlot<Family>(room, "family"));
            writer.Write((byte)(float)ReadDoor.Invoke(null, new[] { room }));
            float live = 0f, steady = 0f;
            int alive = 0;
            var lamps = GetSlot<Light[]>(room, "roomLights");
            var bases = GetSlot<float[]>(room, "lightBaseIntensity");
            var enabled = GetSlot<bool[]>(room, "lightWasEnabled");
            if (lamps != null && bases != null)
                for (int i = 0; i < lamps.Length; ++i)
                {
                    var lamp = lamps[i];
                    if (!lamp) continue;
                    ++alive;
                    if (i >= bases.Length || bases[i] <= 0f || (enabled != null && (i >= enabled.Length || !enabled[i])) ||
                        Mathf.Abs(lamp.transform.position.x - center) > FrontRoomsRoomStream.RoomWidth * .5f) continue;
                    steady += bases[i] * diffuser;
                    if (lamp.isActiveAndEnabled) live += Mathf.Max(0f, lamp.intensity);
                }
            writer.Write(live);
            writer.Write(steady);
            writer.Write(alive);
            var root = GetSlot<GameObject>(room, "root");
            writer.Write(root != null && root.activeInHierarchy);
            writer.Write(GetSlot<object>(room, "vignette") != null);
        }

        Compute.Invoke(stream, null);
        writer.Write(Get<int>(stream, "lgRoomCount"));
        writer.Write(Get<int>(stream, "lgAlive"));
        writer.Write(Get<int>(stream, "lgBreakAfter"));
        writer.Write(Get<bool>(stream, "lgLightsGone"));
        writer.Write(Get<float>(stream, "lgOutside"));
        writer.Write(Get<float>(stream, "lgFloor"));
        Write(writer, Get<Vector4>(stream, "lgGate"));
        Write(writer, Get<Vector4>(stream, "lgGateY"));
        Write(writer, Get<Vector4>(stream, "lgGateX"));
        foreach (var door in Get<Vector4[]>(stream, "lgDoors")) Write(writer, door);
        foreach (var gap in Get<Vector4[]>(stream, "lgGaps")) Write(writer, gap);
        foreach (var tone in Get<Vector4[]>(stream, "lgTones")) Write(writer, tone);
    }

    static void Write(BinaryWriter writer, Vector4 value)
    {
        writer.Write(value.x);
        writer.Write(value.y);
        writer.Write(value.z);
        writer.Write(value.w);
    }
}
