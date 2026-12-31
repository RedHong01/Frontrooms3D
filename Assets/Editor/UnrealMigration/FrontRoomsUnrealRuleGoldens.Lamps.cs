using System;
using System.Collections;
using System.Collections.Generic;
using System.Globalization;
using System.Reflection;
using System.Runtime.Serialization;
using FrontRooms.Map;
using UnityEngine;

// The lamps: the kinds a floor is dealt, what each burns at while the Relay is away, what its nearness does to one, and when a
// room warns. Every record comes out of the shipped code: on a built map, or on an empty object where the rule needs no map.
public static partial class FrontRoomsUnrealRuleGoldens
{
    static class Lamps
    {
        const BindingFlags Any = BindingFlags.Instance | BindingFlags.Static | BindingFlags.Public | BindingFlags.NonPublic;
        const float Frame = 1f / 60f;

        delegate float Draw(ref uint state);

        static readonly Type Map = typeof(FrontRoomsMapWorld), Look = typeof(FrontRoomsWarnLook);
        static readonly Draw Rand = (Draw)Delegate.CreateDelegate(typeof(Draw), Map.GetMethod("Rand", Any));

        public static void Export()
        {
            Odds();
            Kinds();
            Bands();
            Near();
            var reduced = FrontRoomsSettings.ReduceFlashing;
            var taken = FrontRoomsWarnLamps.LampsTaken;
            var roots = new List<GameObject>();
            var copies = new List<FrontRoomsLevelProfile>();
            try
            {
                FrontRoomsMapWorld world = null;
                foreach (var seed in new[] { PoseSeed, 20261001, 20268920 })
                {
                    world = Build(seed, roots, copies);
                    CheckBuilt(world, seed);
                }
                Levels(world);
                Bursts(world);
            }
            finally
            {
                Reduce(reduced);
                FrontRoomsWarnLamps.LampsTaken = taken;
                foreach (var root in roots) UnityEngine.Object.DestroyImmediate(root);
                foreach (var copy in copies) UnityEngine.Object.DestroyImmediate(copy);
            }
        }

        // The private setter: the public one also saves the player's settings.
        static void Reduce(bool on) => typeof(FrontRoomsSettings).GetProperty("ReduceFlashing", Any).GetSetMethod(true).Invoke(null, new object[] { on });

        static int Bits(float value) => BitConverter.ToInt32(BitConverter.GetBytes(value), 0);
        static int Thousandths(float value) => (int)Math.Floor(value * 1000.0 + .5);

        // ---------- What a floor is dealt ----------

        /// <summary>One line a tier: the first of the 2^24 rolls that gives each kind after steady.</summary>
        static void Odds()
        {
            var text = Header("lamps-odds", "tier stutterFrom failingFrom deadFrom dimFrom");
            for (var tier = 1; tier <= 5; tier++)
            {
                var row = profile.tiers.At(tier);
                var from = new int[4];
                for (var kind = 1; kind <= 4; kind++)
                {
                    int low = 0, high = 1 << 24;
                    while (low < high)
                    {
                        var middle = (low + high) / 2;
                        if (row.LampMode(middle / 16777216f) >= kind) high = middle;
                        else low = middle + 1;
                    }
                    from[kind - 1] = low;
                }
                text.Append(Line(tier, from[0], from[1], from[2], from[3])).Append('\n');
            }
            Write("lamps-odds.txt", text);
        }

        /// <summary>One floor's dealing, as FrontRoomsMapWorld.BuildFixture does it, with the map's own draws, odds and decay.</summary>
        sealed class Floor
        {
            readonly int seed;
            readonly Func<GridCoord, int, int> single;

            public Floor(int seed)
            {
                this.seed = seed;
                var map = FormatterServices.GetUninitializedObject(Map);
                Map.GetField("decayDead", Any).SetValue(map, new Dictionary<GridCoord, bool>());
                single = (Func<GridCoord, int, int>)Delegate.CreateDelegate(typeof(Func<GridCoord, int, int>), map, Map.GetMethod("SingleDecay", Any));
            }

            public ModuleLamp Deal(GridCoord cell, int tier, ModuleLamp authored, out uint rng, out float phase)
            {
                rng = MapHash.Hash(seed, cell.x, cell.y, 211) | 1u;
                var mode = profile.tiers.At(tier).LampMode(Rand(ref rng));
                mode = authored == ModuleLamp.Auto ? single(cell, mode) : (int)authored - 1;
                phase = Rand(ref rng) * 50f;
                Rand(ref rng);  // The first event's time.
                return (ModuleLamp)(mode + 1);
            }

            public void Deal(MapChunk chunk, Digest digest, int[] count)
            {
                for (var y = 0; y < MapGrid.ChunkCells; y++)
                for (var x = 0; x < MapGrid.ChunkCells; x++)
                {
                    var authored = chunk.lamp[MapGrid.LocalIndex(x, y)];
                    var kind = ModuleLamp.Off;
                    uint rng = 0;
                    var phase = 0f;
                    if (authored != ModuleLamp.Off)
                        kind = Deal(new GridCoord(chunk.Origin.x + x, chunk.Origin.y + y), chunk.tier, authored, out rng, out phase);
                    digest.Add((int)kind, unchecked((int)rng), Bits(phase));
                    if (count != null) count[(int)kind]++;
                }
            }
        }

        /// <summary>
        /// One line a seed and tier: how many lamps of each kind 5 x 5 chunks are dealt, and the digest of them all, chunks and
        /// cells by y and then x; then the digest of the middle 3 x 3, back at the next tier while the floor remembers its decay.
        /// </summary>
        static void Kinds()
        {
            var text = Header("lamps-kinds", "seed tier steady stutter failing dead dim off digest again");
            var modules = profile.ModuleData();
            foreach (var seed in OfficialSeeds(100))
            for (var tier = 1; tier <= 5; tier++)
            {
                var settings = profile.Generation(seed);
                settings.doorRooms = true;
                var generator = new FrontRoomsMapGenerator(settings, modules);
                var floor = new Floor(seed);
                var count = new int[7];
                Digest dealt = new Digest(), again = new Digest();
                for (var y = -2; y <= 2; y++)
                for (var x = -2; x <= 2; x++)
                    floor.Deal(generator.Generate(new GridCoord(x, y), 0, tier), dealt, count);
                for (var y = -1; y <= 1; y++)
                for (var x = -1; x <= 1; x++)
                    floor.Deal(generator.Generate(new GridCoord(x, y), 1, tier % 5 + 1), again, null);
                text.Append(Line(seed, tier, count[1], count[2], count[3], count[4], count[5], count[6]))
                    .Append(' ').Append(dealt).Append(' ').Append(again).Append('\n');
            }
            Write("lamps-kinds.txt", text);
        }

        /// <summary>One line a seed: the lamps a pressure band burns dim and puts out at each strength, of 33 x 33, and the digest of every band at every strength.</summary>
        static void Bands()
        {
            var text = Header("lamps-bands", "seed dimLight offLight dimMedium offMedium dimStrong offStrong digest");
            foreach (var seed in OfficialSeeds(100))
            {
                var digest = new Digest();
                var count = new int[4, 7];
                foreach (FloorBand band in Enum.GetValues(typeof(FloorBand)))
                foreach (FloorBandStrength strength in Enum.GetValues(typeof(FloorBandStrength)))
                for (var y = -16; y <= 16; y++)
                for (var x = -16; x <= 16; x++)
                {
                    var mode = FrontRoomsMapWorld.BandLampMode(seed, new GridCoord(x, y), band, strength);
                    digest.Add((int)mode);
                    if (band == FloorBand.Pressure) count[(int)strength, (int)mode]++;
                }
                text.Append(Line(seed, count[1, 5], count[1, 6], count[2, 5], count[2, 6], count[3, 5], count[3, 6])).Append(' ').Append(digest).Append('\n');
            }
            Write("lamps-bands.txt", text);
        }

        // ---------- What the Relay's nearness does ----------

        const int NearLenses = 20, NearScripts = 6, NearFrames = 2400;
        static readonly int[] Stands = { 500, 5000, 7500, 7501, 9000, 9001, 11000, 14999, 15000, 16500, 16501, 19000, 21000, 24000, 26999, 27000, 28500, 28501, 35000, -1 };

        /// <summary>The metres of its way to a lens, in millimetres, at a frame of a script; -1 while it is away.</summary>
        static int Way(int script, int lens, int frame)
        {
            switch (script)
            {
                case 0: return Stands[lens];                                              // it stands
                case 1: return Math.Abs(40000 - frame * 100 / 3) + 500 * lens;            // it walks by
                case 2:                                                                   // it comes running, stays and leaves
                    return 1000 * lens + (frame < 480 ? 40000 - frame * 250 / 3 : frame < 720 ? 0 : (frame - 720) * 250 / 3);
                case 3:                                                                   // it paces over a ring's edge
                {
                    int period = 240 + 30 * lens, reach = 900 + 100 * lens, edge = lens % 3 == 0 ? 7500 : lens % 3 == 1 ? 15000 : 27000;
                    return edge - reach + Math.Abs(2 * (frame % period) - period) * 2 * reach / period;
                }
                case 4:                                                                   // it goes and comes back at once
                {
                    var part = frame / (300 + 20 * lens);
                    if (part % 2 == 1) return -1;
                    var near = (part / 2 + lens) % 4;
                    return near == 0 ? 12000 : near == 1 ? 5000 : near == 2 ? 20000 : 9500;
                }
                default:                                                                  // it is anywhere
                {
                    var draw = MapHash.Hash(lens, frame / (45 + 5 * lens), 0, 17);
                    return draw % 5u == 0u ? -1 : (int)(draw >> 8) % 36000;
                }
            }
        }

        /// <summary>
        /// One line a script, flashing normal or reduced, lens and ten seconds: the ring it holds and the event it plays at the end
        /// (-1: none), its own and its light's share then, its lowest, the events begun, and the digest of every frame's ring,
        /// event, shares to the bit, and whether nothing of the Relay is left in it. Every lens starts on a clock of its own.
        /// </summary>
        static void Near()
        {
            var text = Header("lamps-near", "script reduced lens second ring event share light lowest begun digest");
            var look = FormatterServices.GetUninitializedObject(Look);
            var clock = Look.GetField("clock", Any);
            var type = Look.GetNestedType("Bulb", Any);
            MethodInfo fresh = Look.GetMethod("Fresh", Any), tick = Look.GetMethod("BulbTick", Any), rested = Look.GetMethod("Rested", Any);
            FieldInfo held = type.GetField("held"), start = type.GetField("start"), kind = type.GetField("kind"), share = type.GetField("lens"), light = type.GetField("light");
            for (var script = 0; script < NearScripts; script++)
            for (var reduced = 0; reduced < 2; reduced++)
            for (var lens = 0; lens < NearLenses; lens++)
            {
                var cell = new GridCoord(37 * lens - 350, 211 - 53 * lens);
                var bulb = Activator.CreateInstance(type, true);
                fresh.Invoke(null, new[] { bulb, cell, new Vector3((3000 * cell.x + 1500) * .001f, 0f, (3000 * cell.y + 1500 + (lens % 3 - 1) * 600) * .001f) });
                clock.SetValue(look, 10f * lens);
                var digest = new Digest();
                int lowest = 1000, begun = 0, playing = -1;
                for (var frame = 0; frame < NearFrames; frame++)
                {
                    var way = Way(script, lens, frame);
                    clock.SetValue(look, (float)clock.GetValue(look) + Frame);
                    tick.Invoke(look, new[] { bulb, way < 0 ? float.PositiveInfinity : way * .001f, Frame, reduced == 1 });
                    var before = playing;
                    playing = (float)start.GetValue(bulb) < 0f ? -1 : (int)kind.GetValue(bulb);
                    if (before < 0 && playing >= 0) begun++;
                    var ring = (int)held.GetValue(bulb);
                    float own = (float)share.GetValue(bulb), thrown = (float)light.GetValue(bulb);
                    lowest = Math.Min(lowest, Thousandths(own));
                    digest.Add(ring, playing, Bits(own), Bits(thrown), (bool)rested.Invoke(look, new[] { bulb }) ? 1 : 0);
                    if (frame % 600 != 599) continue;
                    text.Append(Line(script, reduced, lens, (frame + 1) / 60, ring, playing, Thousandths(own), Thousandths(thrown), lowest, begun)).Append(' ').Append(digest).Append('\n');
                    lowest = 1000;
                    begun = 0;
                }
            }
            Write("lamps-near.txt", text);
        }

        // ---------- On a built map ----------

        static FrontRoomsMapWorld Build(int seed, List<GameObject> roots, List<FrontRoomsLevelProfile> copies)
        {
            var copy = UnityEngine.Object.Instantiate(profile);
            copy.hideFlags = HideFlags.DontSave;
            copy.generation = copy.Generation(seed);
            copies.Add(copy);
            var world = (FrontRoomsMapWorld)typeof(FrontRoomsMapInteractionTests).GetMethod("World", Any)
                .Invoke(null, new object[] { roots, copy, 0f, "Rule goldens / lamps " + seed.ToString(CultureInfo.InvariantCulture) });
            world.transform.position = Vector3.zero;
            world.BuildForCapture();
            return world;
        }

        static T Hidden<T>(object item, string name) => (T)item.GetType().GetField(name, Any).GetValue(item);

        /// <summary>Every lamp a real map hung must be the one dealt here in the same order; a square-lamp cell's Dead burns Dim there.</summary>
        static void CheckBuilt(FrontRoomsMapWorld world, int seed)
        {
            var fixtures = Hidden<IDictionary>(world, "fixtureByCell");
            var floor = new Floor(seed);
            int lamps = 0, square = 0;
            foreach (GridCoord at in Hidden<IDictionary>(world, "built").Keys)
            {
                if (!world.Cache.TryGetGenerated(at, out var chunk)) throw new InvalidOperationException("A built chunk has no map.");
                for (var y = 0; y < MapGrid.ChunkCells; y++)
                for (var x = 0; x < MapGrid.ChunkCells; x++)
                {
                    var cell = new GridCoord(chunk.Origin.x + x, chunk.Origin.y + y);
                    var authored = chunk.lamp[MapGrid.LocalIndex(x, y)];
                    var fixture = fixtures[cell];
                    if (fixture == null && authored == ModuleLamp.Off) continue;
                    if (fixture == null || authored == ModuleLamp.Off) throw new InvalidOperationException("Not the lamps the map asks for at " + cell);
                    var kind = floor.Deal(cell, chunk.tier, authored, out var rng, out var phase);
                    if (kind == ModuleLamp.Dead && Hidden<bool>(fixture, "square"))
                    {
                        kind = ModuleLamp.Dim;
                        square++;
                    }
                    if (Hidden<int>(fixture, "mode") != (int)kind - 1 || Hidden<uint>(fixture, "rng") != rng || Hidden<float>(fixture, "phase") != phase)
                        throw new InvalidOperationException("The map dealt another lamp at " + cell);
                    lamps++;
                }
            }
            Debug.Log("[FrontRoomsMigration] Seed " + seed + ": " + lamps + " built lamps are the ones dealt, " + square + " dead square ones burn dim.");
        }

        /// <summary>One line a kind, held or not, flashing normal or reduced, and ten seconds: the range of a built lamp's level while the lamps keep steady, and whether it drew.</summary>
        static void Levels(FrontRoomsMapWorld world)
        {
            var text = Header("lamps-level", "kind held reduced second lowest highest drew");
            var tick = Map.GetMethod("LampTick", Any);
            var holds = Hidden<IDictionary>(world, "lampHolds");
            object fixture = null;
            foreach (var any in Hidden<IDictionary>(world, "fixtureByCell").Values)
                if (!Hidden<bool>(any, "hid")) { fixture = any; break; }
            var cell = Hidden<GridCoord>(fixture, "cell");
            FieldInfo clock = fixture.GetType().GetField("clock"), hold = fixture.GetType().GetField("hold");
            world.LampsSteady = true;
            for (var kind = ModuleLamp.Steady; kind <= ModuleLamp.Off; kind++)
            for (var held = 0; held < 2; held++)
            for (var reduced = 0; reduced < 2; reduced++)
            {
                Reduce(reduced == 1);
                holds.Remove(cell);
                hold.SetValue(fixture, null);
                world.SetLampMode(cell, kind);
                if (held == 1) world.SetLampHold(cell, ModuleLamp.Steady, .3f);
                var rng = Hidden<uint>(fixture, "rng");
                float lowest = 1f, highest = 0f;
                for (var frame = 0; frame < 3600; frame++)
                {
                    clock.SetValue(fixture, (float)clock.GetValue(fixture) + Frame);
                    var level = (float)tick.Invoke(world, new[] { fixture });
                    lowest = Math.Min(lowest, level);
                    highest = Math.Max(highest, level);
                    if (frame % 600 != 599) continue;
                    text.Append(Line((int)kind, held, reduced, (frame + 1) / 60, Thousandths(lowest), Thousandths(highest), Hidden<uint>(fixture, "rng") != rng ? 1 : 0)).Append('\n');
                    lowest = 1f;
                    highest = 0f;
                }
            }
            holds.Remove(cell);
            hold.SetValue(fixture, null);
            world.SetLampMode(cell, ModuleLamp.Auto);
            world.LampsSteady = false;
            Write("lamps-level.txt", text);
        }

        /// <summary>
        /// The room's warnings while each lamp answers the Relay by itself: one line a row and second with the digest of its frames
        /// (whether a burst goes on, how many there were, and of one that begins its live lamps, its place in millimetres and the
        /// lamps themselves). The '#' lines carry the map: each cell's zone, lamp, carved room and edges (+x, -x, +y, -y), and each
        /// row's cells: the player's, the one it stands in from the fifth second to the tenth, and the Relay's.
        /// </summary>
        static void Bursts(FrontRoomsMapWorld world)
        {
            var text = Header("lamps-bursts", "row second stage bursts bursting live digest");
            FrontRoomsWarnLamps.LampsTaken = true;
            var steps = new[] { new GridCoord(1, 0), new GridCoord(-1, 0), new GridCoord(0, 1), new GridCoord(0, -1) };
            var players = Rooms(world, out var lonely);
            var probe = new FrontRoomsWarnLamps(world, PoseSeed);
            var far = players[0] + new GridCoord(22, 22);
            probe.RoomForTools(world.CellCenter(players[0]), world.CellCenter(far));
            var inside = probe.RoomSet[probe.RoomSet.Count - 1];
            var room = new HashSet<GridCoord>(probe.RoomSet);
            var beside = inside;
            foreach (var c in probe.RoomSet)
                foreach (var step in steps)
                    if (world.IsBuilt(c + step) && !room.Contains(c + step)) beside = c + step;
            probe.RoomForTools(world.CellCenter(lonely), world.CellCenter(far));
            room = new HashSet<GridCoord>(probe.RoomSet);
            var widened = lonely;
            foreach (var c in probe.LiveLamps)
                if (!room.Contains(c)) widened = c;
            if (beside == inside || widened == lonely) throw new InvalidOperationException("The map lacks a room the warnings need.");

            var listed = new HashSet<GridCoord>();
            foreach (var centre in new[] { players[0], players[1], lonely })
                for (var y = centre.y - 10; y <= centre.y + 10; y++)
                for (var x = centre.x - 10; x <= centre.x + 10; x++)
                {
                    var c = new GridCoord(x, y);
                    if (!world.IsBuilt(c) || !listed.Add(c)) continue;
                    var zone = world.ZoneOf(c).id;
                    var origin = MapGrid.ChunkOrigin(MapGrid.ChunkOf(c));
                    var carved = new CellRect();
                    if (world.Cache.TryGetGenerated(MapGrid.ChunkOf(c), out var chunk))
                        for (var r = chunk.rooms.Length - 1; r >= 0 && carved.w == 0; r--)
                            if (chunk.rooms[r].Contains(c.x - origin.x, c.y - origin.y))
                                carved = new CellRect(origin.x + chunk.rooms[r].x, origin.y + chunk.rooms[r].y, chunk.rooms[r].w, chunk.rooms[r].h);
                    text.Append("# cell ").Append(Line(c.x, c.y, zone.x, zone.y, world.LampLevel(c) == FrontRoomsMapWorld.NoLamp ? -1 : (int)world.LampModeOf(c),
                        carved.x, carved.y, carved.w, carved.h, (int)world.Cache.Edge(c, c + steps[0]), (int)world.Cache.Edge(c, c + steps[1]),
                        (int)world.Cache.Edge(c, c + steps[2]), (int)world.Cache.Edge(c, c + steps[3]))).Append('\n');
                }

            // Far away; far, flashing reduced; in the room; beside it; far, the player walks and flashing is reduced later; a room of
            // one lamp, so the set is widened; the same with the Relay in the widened set.
            var rows = new[]
            {
                (players[0], players[0], far), (players[0], players[0], far), (players[0], players[0], inside), (players[0], players[0], beside),
                (players[0], players[1], far), (lonely, lonely, far), (lonely, lonely, widened),
            };
            for (var row = 0; row < rows.Length; row++)
            {
                var (player, other, relay) = rows[row];
                text.Append("# row ").Append(Line(row, player.x, player.y, other.x, other.y, relay.x, relay.y)).Append('\n');
                var warning = new FrontRoomsWarnLamps(world, PoseSeed + row);
                var digest = new Digest();
                warning.WarnBurst += (centre, count) =>
                {
                    digest.Add(-1, count, Thousandths(centre.x), Thousandths(centre.y), Thousandths(centre.z));
                    foreach (var c in warning.LiveLamps) digest.Add(c.x, c.y);
                };
                for (var frame = 0; frame < 1500; frame++)
                {
                    var stage = frame < 15 || (frame >= 720 && frame < 815) ? 0 : frame < 270 || frame >= 815 ? 1 : 2;
                    Reduce(row == 1 || (row == 4 && frame >= 620));
                    warning.Tick(Frame, stage, frame >= 400 && frame < 540, world.CellCenter(frame >= 300 && frame < 600 ? other : player), world.CellCenter(relay));
                    digest.Add(warning.Bursting ? 1 : 0, warning.BurstCount, warning.HeldCells.Count + warning.HeldFlickering.Count + world.LampOverrideCount);
                    if (frame % 60 == 59)
                        text.Append(Line(row, (frame + 1) / 60, stage, warning.BurstCount, warning.Bursting ? 1 : 0, warning.LiveLamps.Count)).Append(' ').Append(digest).Append('\n');
                }
                warning.Reset();
            }
            Write("lamps-bursts.txt", text);
        }

        /// <summary>Two different rooms with four lamps or more, and a cell whose own room has fewer than two while the cells round it have more.</summary>
        static GridCoord[] Rooms(FrontRoomsMapWorld world, out GridCoord lonely)
        {
            var middle = world.CellOf(world.SpawnWorldPosition);
            var found = new List<GridCoord>();
            var seen = new HashSet<GridCoord>();
            var room = new List<GridCoord>();
            var probe = new FrontRoomsWarnLamps(world, PoseSeed);
            GridCoord? alone = null;
            for (var y = middle.y - 14; y <= middle.y + 14; y++)
            for (var x = middle.x - 14; x <= middle.x + 14; x++)
            {
                var cell = new GridCoord(x, y);
                if (!world.IsBuilt(cell) || seen.Contains(cell)) continue;
                FrontRoomsWayfinding.RoomSet(world, cell, room);
                var lamps = 0;
                foreach (var c in room)
                {
                    seen.Add(c);
                    var mode = world.LampModeOf(c);
                    if (world.LampLevel(c) != FrontRoomsMapWorld.NoLamp && mode != ModuleLamp.Off && mode != ModuleLamp.Dead) lamps++;
                }
                if (lamps >= 4 && found.Count < 2) found.Add(cell);
                if (lamps >= 2 || alone.HasValue) continue;
                probe.RoomForTools(world.CellCenter(cell), world.CellCenter(cell + new GridCoord(40, 40)));
                if (probe.LiveLamps.Count >= 3) alone = cell;
            }
            if (found.Count < 2 || !alone.HasValue) throw new InvalidOperationException("The map lacks a room the warnings need.");
            lonely = alone.Value;
            return found.ToArray();
        }
    }
}
