using System;
using System.Collections;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Reflection;
using System.Text;
using UnityEditor;
using UnityEngine;
using Pile = FrontRoomsFurniturePile;

public static class FrontRoomsUnrealPileOracle
{
    const BindingFlags HiddenStatic = BindingFlags.Static | BindingFlags.NonPublic;
    const BindingFlags AllInstance = BindingFlags.Instance | BindingFlags.Public | BindingFlags.NonPublic;

    [Serializable] sealed class Catalog
    {
        public string schema = "frontrooms.unreal.furniture-pile", sourceCommit, unityVersion;
        public int version = 1;
        public List<Asset> pieces = new List<Asset>();
    }

    [Serializable] sealed class Asset
    {
        public string kit, modelSource, className, palette;
        public Vector3 min, max;
        public int mass;
        public int[] states;
        public float tolerance;
        public bool topper, walkthrough, officeOnly, blocks;
        public string[] slots;
        public FrontRoomsKitLibrary.Support[] supports;
        public FrontRoomsKitLibrary.BoxDef[] colliders;
    }

    static string Argument(string name)
    {
        var args = Environment.GetCommandLineArgs();
        int at = Array.IndexOf(args, name);
        if (at < 0 || at + 1 >= args.Length) throw new ArgumentException("Missing command-line argument " + name);
        return args[at + 1];
    }

    static object Read(object input, string field) => input.GetType().GetField(field, AllInstance).GetValue(input);
    static object ReadProperty(object input, string field) => input.GetType().GetProperty(field, AllInstance).GetValue(input);

    public static void Export()
    {
        var output = Path.GetFullPath(Argument("-frontroomsPileOut"));
        var source = Argument("-frontroomsPileSource");
        if (source.Length != 40 || source.Any(c => !"0123456789abcdef".Contains(c)))
            throw new ArgumentException("Pass the full source Git SHA.");
        Directory.CreateDirectory(output);

        var catalog = new Catalog { sourceCommit = source, unityVersion = Application.unityVersion };
        var library = typeof(Pile).GetMethod("Library", HiddenStatic).Invoke(null, null);
        foreach (var item in (IEnumerable)library)
        {
            string name = (string)Read(item, "asset");
            var info = (FrontRoomsKitLibrary.Info)Read(item, "info");
            var model = FrontRoomsKitLibrary.Model(name);
            if (model == null) throw new InvalidOperationException("Missing authored pile asset " + name);
            catalog.pieces.Add(new Asset
            {
                kit = name,
                modelSource = AssetDatabase.GetAssetPath(model),
                className = (string)Read(item, "cls"),
                min = info.Min, max = info.Max,
                mass = (int)Read(item, "mass"),
                states = ((Pile.Rest[])Read(item, "states")).Select(state => (int)state).ToArray(),
                tolerance = (float)Read(item, "tolerance"),
                palette = (string)Read(item, "palette"),
                topper = (bool)Read(item, "topper"),
                walkthrough = info.HasTag("pile_walkthrough"),
                officeOnly = info.HasTag("office_cluster_only"),
                blocks = info.pile.cls != "Small" && info.Size.magnitude > .5f && !info.HasTag("pile_walkthrough"),
                supports = info.supports ?? Array.Empty<FrontRoomsKitLibrary.Support>(),
                colliders = info.colliders ?? Array.Empty<FrontRoomsKitLibrary.BoxDef>(),
                slots = info.slots ?? Array.Empty<string>()
            });
        }
        if (catalog.pieces.Count == 0) throw new InvalidOperationException("No authored pile assets found.");

        File.WriteAllText(Path.Combine(output, "furniture-pile-catalog.json"), JsonUtility.ToJson(catalog) + "\n", new UTF8Encoding(false));
        var placements = new List<(int seed, float radius, float ceiling, Pile.Tableau? force)>();
        foreach (int seed in new[] { int.MinValue, -355295360, -1, 0, 1, 10, 2554, 20388, 20261001, int.MaxValue })
            foreach (float radius in new[] { 1.2f, 2.64f, 3.2f })
                foreach (float ceiling in new[] { 2.4f, 2.9f, 5.4f })
                    placements.Add((seed, radius, ceiling, null));
        foreach (Pile.Tableau tableau in Enum.GetValues(typeof(Pile.Tableau)))
            foreach (int seed in new[] { -355295360, 1, 2554, 20388, 20261001 })
                foreach (float ceiling in new[] { 2.9f, 5.4f })
                    placements.Add((seed, 3.2f, ceiling, tableau));

        using var writer = new BinaryWriter(File.Create(Path.Combine(output, "furniture-pile.bin")));
        writer.Write(0x46525031u);
        writer.Write(catalog.pieces.Count);
        var indices = new Dictionary<string, int>(StringComparer.Ordinal);
        for (int i = 0; i < catalog.pieces.Count; ++i)
        {
            var asset = catalog.pieces[i];
            indices.Add(asset.kit, i);
            WriteString(writer, asset.kit);
            WriteString(writer, asset.modelSource);
            WriteString(writer, asset.className);
            WriteString(writer, asset.palette);
            Write(writer, asset.min);
            Write(writer, asset.max);
            writer.Write(asset.mass);
            writer.Write(asset.tolerance);
            writer.Write(asset.topper);
            writer.Write(asset.walkthrough);
            writer.Write(asset.officeOnly);
            writer.Write(asset.blocks);
            writer.Write(asset.states.Length);
            foreach (var state in asset.states) writer.Write(state);
            var usable = asset.supports.Where(s => s?.centre != null && s.centre.Length >= 3 && s.size != null && s.size.Length >= 2).ToArray();
            writer.Write(usable.Length);
            foreach (var support in usable)
            {
                Write(writer, new Vector3(support.centre[0], support.centre[1], support.centre[2]));
                writer.Write(support.size[0]);
                writer.Write(support.size[1]);
            }
        }

        var solve = typeof(Pile).GetMethod("Solve", HiddenStatic);
        writer.Write(placements.Count);
        int pieces = 0, spawned = 0;
        for (int i = 0; i < placements.Count; ++i)
        {
            var input = placements[i];
            var job = new Pile.PileJob();
            foreach (var step in (IEnumerable<bool>)solve.Invoke(null, new object[] { job, library, input.radius, input.ceiling, input.seed, input.force })) { }
            var plan = Read(job, "plan");
            var rows = (IList)Read(plan, "placed");
            Pile.Tableau actual = (Pile.Tableau)Read(job, "tableau");
            writer.Write(input.seed);
            writer.Write(input.radius);
            writer.Write(input.ceiling);
            writer.Write(input.force.HasValue ? (int)input.force.Value : -1);
            writer.Write((int)actual);
            writer.Write((float)Read(plan, "hMax"));
            writer.Write(rows.Count);
            foreach (var row in rows)
            {
                writer.Write(indices[(string)Read(Read(row, "piece"), "asset")]);
                writer.Write((int)(Pile.Rest)Read(row, "rest"));
                writer.Write((int)Read(row, "copyGroup"));
                Write(writer, (Vector3)ReadProperty(row, "position"));
                var q = (Quaternion)ReadProperty(row, "rotation");
                writer.Write(q.x); writer.Write(q.y); writer.Write(q.z); writer.Write(q.w);
                ++pieces;
            }
            if (i % 19 == 0 || (input.force.HasValue && input.seed == 2554 && input.ceiling == 2.9f))
                spawned += VerifySpawn(rows, actual, input.seed, input.radius, input.ceiling, input.force);
        }
        Debug.Log($"[FrontRoomsMigration] Native pile oracle captured {catalog.pieces.Count} authored kits, {placements.Count} solver cases, {pieces} planned pieces and {spawned} physical Unity placements from {source} / {Application.unityVersion}.");
    }

    static int VerifySpawn(IList rows, Pile.Tableau tableau, int seed, float radius, float ceiling, Pile.Tableau? force)
    {
        var owner = new GameObject("Unreal furniture pile oracle") { hideFlags = HideFlags.DontSave };
        try
        {
            var center = new Vector3(3f, .17f, 4f);
            var placed = Pile.BuildPile(owner.transform, center, radius, ceiling, seed, force);
            if (rows.Count == 0 && placed == null) return 0;
            if (placed == null || placed.name != "furniture pile (" + tableau + ")" || placed.transform.childCount != rows.Count ||
                placed.transform.localPosition != center)
                throw new InvalidOperationException("Portable pile trace disagrees with the actual source spawning path.");
            for (int i = 0; i < rows.Count; ++i)
            {
                var child = placed.transform.GetChild(i);
                var row = rows[i];
                if (Vector3.Distance(child.localPosition, (Vector3)ReadProperty(row, "position")) > .00001f ||
                    Mathf.Abs(Quaternion.Dot(child.localRotation, (Quaternion)ReadProperty(row, "rotation"))) < .99999f)
                    throw new InvalidOperationException("Source spawning changed a solved transform.");
            }
            return rows.Count;
        }
        finally { UnityEngine.Object.DestroyImmediate(owner); }
    }

    static void Write(BinaryWriter writer, Vector3 value)
    {
        writer.Write(value.x); writer.Write(value.y); writer.Write(value.z);
    }

    static void WriteString(BinaryWriter writer, string value)
    {
        var bytes = Encoding.UTF8.GetBytes(value ?? "");
        writer.Write(bytes.Length);
        writer.Write(bytes);
    }
}
