using System;
using System.IO;
using System.Reflection;
using UnityEngine;
using Family = FrontRoomsRoomStream.TitleFamily;
using Zone = FrontRoomsDoubleDoorKit.Zone;

public static class FrontRoomsUnrealTitleLampTimingOracle
{
    const BindingFlags Hidden = BindingFlags.NonPublic | BindingFlags.Instance;
    static readonly Type Stream = typeof(FrontRoomsRoomStream);
    static readonly Type Slot = Stream.GetNestedType("RoomSlot", BindingFlags.NonPublic);
    static readonly MethodInfo Configure = Stream.GetMethod("ResetRoomLights", Hidden);
    static readonly MethodInfo Schedule = Stream.GetMethod("ScheduleRoomLight", Hidden);
    static readonly MethodInfo Activate = Stream.GetMethod("ActivateRoomLightImmediately", Hidden);
    static readonly MethodInfo TickLamp = Stream.GetMethod("TickLamp", Hidden);
    static readonly MethodInfo ApplyLights = Stream.GetMethod("ApplyLampLights", Hidden);
    static readonly MethodInfo ApplyPortal = Stream.GetMethod("ApplyPortal", Hidden);
    static readonly MethodInfo ReadSlotColor = Stream.GetMethod("RoomLightColor", BindingFlags.NonPublic | BindingFlags.Static);
    static readonly int EmissionColor = Shader.PropertyToID("_EmissionColor");

    sealed class Case
    {
        public Case(string name, int seq, RoomRule rule = RoomRule.Lobby, Family? family = null,
            float dead = 0f, float unstable = 0f, int ownCount = 0, bool ownLamps = false, bool chase = false,
            int niche = -1, bool poolDoor = false, bool immediate = false)
        {
            Name = name; Seq = seq; Rule = rule; Family = family; Dead = dead; Unstable = unstable;
            OwnCount = ownCount; OwnLamps = ownLamps; Chase = chase; Niche = niche;
            PoolDoor = poolDoor; Immediate = immediate;
        }
        public string Name;
        public int Seq, OwnCount, Niche;
        public RoomRule Rule;
        public Family? Family;
        public float Dead, Unstable;
        public bool OwnLamps, Chase, PoolDoor, Immediate;
    }

    static T Get<T>(object room, string name) => (T)Slot.GetField(name).GetValue(room);
    static void Put(object room, string name, object value) => Slot.GetField(name).SetValue(room, value);
    static void Call(MethodInfo method, object stream, params object[] args) => method.Invoke(stream, args);

    public static void Export()
    {
        var args = Environment.GetCommandLineArgs();
        int option = Array.IndexOf(args, "-frontroomsTitleLampTimingOut");
        if (option < 0 || option + 1 >= args.Length)
            throw new ArgumentException("Pass -frontroomsTitleLampTimingOut <directory>.");
        var path = Path.Combine(Path.GetFullPath(args[option + 1]), "UnityTitleLamps.bin");
        var entries = new[]
        {
            new Case("lobby-negative-sequence", -3),
            new Case("ordinary-recycled", 89),
            new Case("shift", 9, RoomRule.Shift),
            new Case("office", 3, RoomRule.Office),
            new Case("classic-run", 7, RoomRule.Run),
            new Case("exit-wake", 19, RoomRule.Exit, immediate:true),
            new Case("run-chase", 6, RoomRule.Lobby, Family.Run, ownCount:8, ownLamps:true, chase:true),
            new Case("waiting-authored", 8, family:Family.Waiting, ownCount:10, ownLamps:true),
            new Case("waiting-fallback", 11, family:Family.Waiting, dead:.04f, unstable:.10f),
            new Case("pool-boxes-and-niche", 5, family:Family.Pool, dead:.10f, ownCount:9, ownLamps:true, niche:4),
            new Case("pool-niche-forbids-dead", 14, family:Family.Pool, dead:1f, unstable:1f, ownCount:6, ownLamps:true, niche:3),
            new Case("dark-pool-fallback", 10, family:Family.DarkPool, dead:.10f, unstable:.10f),
            new Case("pool-door-reveal", 13, poolDoor:true),
            new Case("dock", 15, family:Family.Dock, dead:.05f, unstable:.10f, ownCount:12, ownLamps:true),
            new Case("wide-sequence-key", int.MaxValue - 3, RoomRule.Shift),
        };
        var origPool = FrontRoomsDoubleDoorKit.PoolDoorsLive;
        var origToday = FrontRoomsDoubleDoorKit.Today;
        try
        {
            FrontRoomsDoubleDoorKit.Today = false;
            FrontRoomsDoubleDoorKit.PoolDoorsLive = true;
            Directory.CreateDirectory(Path.GetDirectoryName(path));
            using var writer = new BinaryWriter(File.Create(path));
            writer.Write(0x544c5432u);
            writer.Write(entries.Length);
            foreach (var input in entries) WriteCase(writer, input);
        }
        finally
        {
            FrontRoomsDoubleDoorKit.Today = origToday;
            FrontRoomsDoubleDoorKit.PoolDoorsLive = origPool;
        }
        Debug.Log("Unity title lamp oracle wrote " + entries.Length + " real timing traces to " + path);
    }

    static void WriteCase(BinaryWriter writer, Case input)
    {
        const int channels = 12, frames = 500;
        var root = new GameObject("Temporary title lamp oracle") { hideFlags = HideFlags.DontSave };
        try
        {
            object stream = root.AddComponent<FrontRoomsRoomStream>();
            var room = Activator.CreateInstance(Slot, true);
            Put(room, "sequence", input.Seq);
            Put(room, "rule", input.Rule);
            Put(room, "family", input.Family ?? Family.Level0);
            var pool = (Array)Stream.GetField("pool", Hidden).GetValue(stream);
            pool.SetValue(room, 1);
            if (input.PoolDoor)
            {
                Stream.GetField("programme", Hidden).SetValue(stream, FrontRoomsRoomStream.TitleProgramme.Tour);
                var entrance = Activator.CreateInstance(Slot, true);
                Put(entrance, "sequence", input.Seq - 1);
                Put(entrance, "doorZone", Zone.Pool);
                pool.SetValue(entrance, 0);
            }

            var lights = new Light[channels];
            var diffusers = new Renderer[channels];
            var bases = new float[channels];
            var authoredEnabled = new bool[channels];
            for (int i = 0; i < channels; i++)
            {
                var node = new GameObject("Channel " + i);
                node.transform.SetParent(root.transform, false);
                var light = node.AddComponent<Light>();
                light.type = LightType.Spot;
                light.intensity = 0f;
                light.enabled = false;
                lights[i] = light;
                diffusers[i] = node.AddComponent<MeshRenderer>();
                bases[i] = 3.75f + i * .125f;
                authoredEnabled[i] = i != 7;
            }
            Put(room, "roomLights", lights);
            Put(room, "lightDiffusers", diffusers);
            Put(room, "lightDiffuserBlocks", new MaterialPropertyBlock[channels]);
            Put(room, "lightBaseIntensity", bases);
            Put(room, "lightWasEnabled", authoredEnabled);
            Put(room, "lightOutputLevel", new float[channels]);
            Put(room, "lightOutputEnabled", new bool[channels]);
            Put(room, "portalDrawn", true);
            Put(room, "portalSeen", true);
            FrontRoomsTitleVignette vignette = null;
            if (input.Family.HasValue)
            {
                vignette = new FrontRoomsTitleVignette
                {
                    family = input.Family.Value,
                    lights = new Light[input.OwnCount],
                    deadChance = input.Dead,
                    unstableChance = input.Unstable,
                    ownLamps = input.OwnLamps,
                    chase = input.Chase
                };
                Array.Copy(lights, vignette.lights, input.OwnCount);
                if (input.Niche >= 0) vignette.niches = new[] {lights[input.Niche]};
                Put(room, "vignette", vignette);
            }
            Call(Configure, stream, room);
            writer.Write(input.Name);
            writer.Write(input.Seq);
            writer.Write((int)input.Rule);
            writer.Write(input.Family.HasValue ? (int)input.Family.Value : -1);
            writer.Write(input.Dead);
            writer.Write(input.Unstable);
            writer.Write(input.OwnCount);
            writer.Write(input.OwnLamps);
            writer.Write(input.Chase);
            writer.Write(input.Niche);
            writer.Write(input.PoolDoor);
            writer.Write(input.Immediate);
            writer.Write(channels);
            writer.Write(frames);
            for (int i = 0; i < channels; i++)
            {
                writer.Write(bases[i]);
                writer.Write(authoredEnabled[i]);
                writer.Write(Get<int[]>(room, "lampFlickerCount")[i]);
                foreach (string field in new[] { "lampDelay", "lampFlickerPeriod", "lampFlickerOnFraction",
                    "lampFlickerPhase", "lampRevealSeconds", "lampNoisePhase" })
                    writer.Write(Get<float[]>(room, field)[i]);
                writer.Write(Get<bool[]>(room, "lampDead")[i]);
                writer.Write(Get<bool[]>(room, "lampUnstable")[i]);
            }
            var color = input.OwnLamps ? vignette.lensColor : (Color)ReadSlotColor.Invoke(null, new[] {room});
            float peak = input.OwnLamps ? vignette.lensPeak : 2.6f;
            var block = new MaterialPropertyBlock();
            var state = Get<Array>(room, "lampState");
            var storedLevel = Get<float[]>(room, "lightOutputLevel");
            var storedEnabled = Get<bool[]>(room, "lightOutputEnabled");
            for (int frame = 0; frame < frames; frame++)
            {
                float dt = frame % 8 == 0 ? .047f : 1f / 60f;
                bool seen = frame < 120 || (frame >= 200 && frame < 370);
                bool dimmed = frame >= 100 && frame < 180;
                // Suppress presentation-only culling on these synthetic slots.
                Put(room, "portalSeen", seen);
                Put(room, "portalDrawn", seen);
                Put(room, "lightsDimmed", dimmed);
                if (frame == 1 && input.Immediate) Call(Activate, stream, room);
                if (frame == 5 || frame == 56) Call(Schedule, stream, room);
                Call(ApplyPortal, stream, room, dt);
                for (int i = 0; i < channels; i++) Call(TickLamp, stream, room, i, dt);
                Call(ApplyLights, stream, room);
                writer.Write(Get<float>(room, "portalGain"));
                for (int i = 0; i < channels; i++)
                {
                    writer.Write(Convert.ToByte(state.GetValue(i)));
                    writer.Write(storedEnabled[i] ? storedLevel[i] : 0f);
                    writer.Write(storedEnabled[i]);
                    diffusers[i].GetPropertyBlock(block);
                    float emission = block.GetColor(EmissionColor).r;
                    writer.Write(authoredEnabled[i] ? (emission / color.r - .02f) / (peak - .02f) : emission);
                    writer.Write(lights[i].intensity);
                    writer.Write(lights[i].enabled);
                }
            }
        }
        finally { UnityEngine.Object.DestroyImmediate(root); }
    }
}
