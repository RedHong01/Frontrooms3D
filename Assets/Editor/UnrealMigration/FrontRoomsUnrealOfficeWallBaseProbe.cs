using System;
using System.IO;
using System.Reflection;
using System.Text;
using FrontRooms.Map;
using UnityEditor;
using UnityEditor.SceneManagement;
using UnityEngine;
using Frame = FrontRoomsTransitionKit.FrameKit;

public static class FrontRoomsUnrealOfficeWallBaseProbe
{
    static readonly GridCoord Origin = new GridCoord(-16, 24);
    static readonly GridCoord Point = new GridCoord(-14, 26);
    static readonly int[,] Quadrants = { { 0, 2 }, { 1, 3 }, { 0, 1 }, { 2, 3 } };
    static readonly FieldInfo Reduced = typeof(Frame).GetField("R", BindingFlags.Static | BindingFlags.NonPublic);

    public static void ExportCommandLine()
    {
        var exit = 1;
        var oldReduced = (bool)Reduced.GetValue(null);
        try
        {
            var output = Path.GetFullPath(Argument("-frontRoomsOfficeWallBaseOut"));
            var source = Argument("-frontRoomsExportSourceCommit");
            if (source.Length != 40 || !Array.TrueForAll(source.ToCharArray(), Uri.IsHexDigit))
                throw new ArgumentException("Pass the full inspected Unity source revision.");
            var material = AssetDatabase.LoadAssetAtPath<Material>("Assets/Resources/Surfaces/Cove_Base.mat");
            if (material == null || !material.HasProperty("_MeshUV"))
                throw new InvalidOperationException("The actual cove surface profile is missing.");
            var desktop = new[] {
                Edge("wall", EdgeKind.Wall), Edge("window", EdgeKind.Window, north: true, perpendicular: true),
                Edge("door", EdgeKind.Door), Edge("arch-one", EdgeKind.Arch, oneOffice: true),
                Edge("arch-two", EdgeKind.Arch, north: true), Edge("arch-renovated", EdgeKind.Arch, true, true),
                Edge("wall-special", EdgeKind.Wall, special: true), Corner("end-cap"), Corner("free-post", true)
            };
            Reduced.SetValue(null, true);
            var reduced = Edge("reduced-door", EdgeKind.Door);
            Reduced.SetValue(null, oldReduced);
            var snapshot = new Snapshot {
                sourceCommit = source.ToLowerInvariant(), unityVersion = Application.unityVersion,
                material = material.name, shader = material.shader.name, meshUv = material.GetFloat("_MeshUV"),
                baseColor = material.GetColor("_BaseColor"), smoothness = material.GetFloat("_Smoothness"),
                detailTexture = Name(material.GetTexture("_DetailMap")), macroTexture = Name(material.GetTexture("_MacroMap")),
                wearTexture = Name(material.GetTexture("_WearMap")),
                cases = desktop, reduced = reduced, live = CaptureLive()
            };
            Directory.CreateDirectory(Path.GetDirectoryName(output));
            File.WriteAllText(output, JsonUtility.ToJson(snapshot, true) + "\n", new UTF8Encoding(false));
            Debug.Log($"[FrontRoomsMigration] Office wall base oracle {output}, {snapshot.cases.Length} desktop cases, "
                + $"{snapshot.reduced.mesh.triangles.Length / 3} reduced triangles, "
                + $"{snapshot.live.mesh.triangles.Length / 3} live triangles.");
            exit = 0;
        }
        catch (Exception error) { Debug.LogException(error); }
        finally { Reduced.SetValue(null, oldReduced); }
        EditorApplication.Exit(exit);
    }

    public static void ExportPortalCommandLine()
    {
        var exit = 1;
        try
        {
            var output = Path.GetFullPath(Argument("-frontRoomsOfficePortalOut"));
            var source = Argument("-frontRoomsExportSourceCommit");
            if (source.Length != 40 || !Array.TrueForAll(source.ToCharArray(), Uri.IsHexDigit))
                throw new ArgumentException("Pass the full inspected Unity source revision.");
            var office = AssetDatabase.LoadAssetAtPath<Material>("Assets/Resources/Surfaces/Office_Wall.mat");
            if (office == null) throw new InvalidOperationException("The actual Office wall profile is missing.");
            var samples = new PortalSnapshot {
                sourceCommit = source.ToLowerInvariant(), unityVersion = Application.unityVersion,
                cases = new[] {
                    PortalCase("finished-two-jambs", office, true, true, true, false),
                    PortalCase("finished-open-start", office, false, false, true, false),
                    PortalCase("renovated-two-jambs", office, false, true, true, true),
                    PortalCase("renovated-open-end", office, true, true, false, true),
                    PortalCase("free-corner-post", office, false, false, false, false, true)
                }
            };
            Directory.CreateDirectory(Path.GetDirectoryName(output));
            File.WriteAllText(output, JsonUtility.ToJson(samples, true) + "\n", new UTF8Encoding(false));
            Debug.Log($"[FrontRoomsMigration] Office portal oracle {output}, {samples.cases.Length} authored FrameKit cases.");
            exit = 0;
        }
        catch (Exception error) { Debug.LogException(error); }
        EditorApplication.Exit(exit);
    }

    static PortalSample PortalCase(string name, Material officeWall, bool north, bool leftJamb, bool rightJamb,
        bool renovated, bool freePost = false)
    {
        var a = Point;
        var b = new GridCoord(a.x + (north ? 0 : 1), a.y + (north ? 1 : 0));
        var along = north ? new GridCoord(1, 0) : new GridCoord(0, 1);
        var links = new System.Collections.Generic.List<Link>();
        if (leftJamb)
            links.Add(new Link(new GridCoord(a.x - along.x, a.y - along.y), a, EdgeKind.Wall));
        if (rightJamb)
            links.Add(new Link(b, new GridCoord(b.x + along.x, b.y + along.y), EdgeKind.Wall));
        var topology = new TestCase {
            name = name, origin = Origin, point = a, north = north, renovated = renovated, corner = freePost,
            hasLine = !freePost, hasSingleOffice = freePost, office = new GridCoord(a.x, a.y - 1), edges = links.ToArray()
        };
        var sink = new PortalSink();
        var h = MapGrid.CeilingHeight(ZoneHeight.Standard);
        if (freePost) Frame.Corner(At(topology, a), sink, officeWall);
        else
        {
            Frame.Edge(new Frame.TransitionEdge {
                a = a, b = b, kind = EdgeKind.Open, themeA = topology.Theme(a), themeB = topology.Theme(b),
                start = Local(b), along = north ? Vector3.right : Vector3.forward,
                across = north ? Vector3.forward : Vector3.right, height = h, heightA = h, heightB = h,
                centre = MapGrid.CellSize * .5f, width = MapGrid.CellSize, top = h,
                c0 = At(topology, b), c1 = At(topology, new GridCoord(a.x + 1, a.y + 1)),
                officeWall = officeWall, renovated = renovated
            }, sink);
        }
        return new PortalSample {
            topology = topology, height = h, surfaces = sink.Export(),
            sourceColliders = sink.Colliders.ToArray(), cove = MeshData.Of(sink.Base)
        };
    }

    sealed class PortalSink : Frame.ISink
    {
        readonly System.Collections.Generic.Dictionary<string, PortalSurface> surfaces =
            new System.Collections.Generic.Dictionary<string, PortalSurface>();
        public readonly FrontRoomsTransitionKit.TransitionMesh Base = new FrontRoomsTransitionKit.TransitionMesh();
        public readonly System.Collections.Generic.List<PortalCollider> Colliders = new System.Collections.Generic.List<PortalCollider>();

        public FrontRoomsTransitionKit.TransitionMesh Mesh(Material material, float ceiling, bool castShadows)
        {
            if (material == null) throw new InvalidOperationException("The original portal surface did not resolve.");
            if (surfaces.TryGetValue(material.name, out var value)) return value.Buffer;
            value = new PortalSurface { name = material.name, castShadows = castShadows };
            surfaces.Add(value.name, value);
            return value.Buffer;
        }

        public FrontRoomsTransitionKit.TransitionMesh BaseMesh(float ceiling) => Base;
        public void Collider(Vector3 centre, Vector3 size) { Colliders.Add(new PortalCollider { centre = centre, size = size }); }

        public PortalSurface[] Export()
        {
            var result = new PortalSurface[surfaces.Count];
            var i = 0;
            foreach (var surface in surfaces.Values)
            {
                surface.mesh = MeshData.Of(surface.Buffer);
                result[i++] = surface;
            }
            return result;
        }
    }

    [Serializable] sealed class PortalSnapshot
    {
        public int schemaVersion = 1;
        public string sourceCommit, unityVersion;
        public PortalSample[] cases;
    }

    [Serializable] sealed class PortalSample
    {
        public TestCase topology;
        public float height;
        public PortalSurface[] surfaces;
        public PortalCollider[] sourceColliders;
        public MeshData cove;
    }

    [Serializable] struct PortalCollider { public Vector3 centre, size; }

    [Serializable] sealed class PortalSurface
    {
        [NonSerialized] public readonly FrontRoomsTransitionKit.TransitionMesh Buffer = new FrontRoomsTransitionKit.TransitionMesh();
        public string name;
        public bool castShadows;
        public MeshData mesh;
    }

    public static void ExportArchCommandLine()
    {
        var exit = 1;
        var wasReduced = (bool)Reduced.GetValue(null);
        var wasPhone = FrontRoomsTransitionKit.DebugForcePhoneTier;
        try
        {
            var output = Path.GetFullPath(Argument("-frontRoomsOfficeCasedArchOut"));
            var source = Argument("-frontRoomsExportSourceCommit");
            if (source.Length != 40 || !Array.TrueForAll(source.ToCharArray(), Uri.IsHexDigit))
                throw new ArgumentException("Pass the full inspected Unity source revision.");
            var office = AssetDatabase.LoadAssetAtPath<Material>("Assets/Resources/Surfaces/Office_Wall.mat");
            if (office == null) throw new InvalidOperationException("The actual Office wall profile is missing.");
            Reduced.SetValue(null, false);
            var cases = new[] {
                ArchCase.From("north-office-b", Origin, Point, true, 1.31f, 1.47f, 2.2f, false, false, ZoneTheme.Level0, ZoneTheme.Office),
                ArchCase.From("east-office-a", Origin, Point, false, 1.74f, 1.16f, 2.2f, false, false, ZoneTheme.Office, ZoneTheme.Level0),
                ArchCase.From("renovated", Origin, Point, true, 1.31f, 1.47f, 2.2f, true, false, ZoneTheme.Office, ZoneTheme.Level0),
                ArchCase.From("same-theme", Origin, Point, true, 1.31f, 1.47f, 2.2f, false, false, ZoneTheme.Office, ZoneTheme.Office),
                ArchCase.From("excluded-station", Origin, Point, false, 1.31f, 1.47f, 2.2f, false, true, ZoneTheme.Office, ZoneTheme.Level0),
                ArchCase.From("reduced", Origin, Point, true, 1.31f, 1.47f, 2.2f, false, false, ZoneTheme.Level0, ZoneTheme.Office),
                ArchCase.From("phone", Origin, Point, true, 1.31f, 1.47f, 2.2f, false, false, ZoneTheme.Level0, ZoneTheme.Office)
            };
            foreach (var sample in cases)
            {
                Reduced.SetValue(null, sample.name == "reduced");
                FrontRoomsTransitionKit.DebugForcePhoneTier = sample.name == "phone";
                SampleArch(sample, office);
            }
            Reduced.SetValue(null, false);
            FrontRoomsTransitionKit.DebugForcePhoneTier = false;
            var live = CaptureLiveArch(office);
            var snapshot = new ArchSnapshot {
                sourceCommit = source.ToLowerInvariant(), unityVersion = Application.unityVersion, cases = cases, live = live
            };
            Directory.CreateDirectory(Path.GetDirectoryName(output));
            File.WriteAllText(output, JsonUtility.ToJson(snapshot, true) + "\n", new UTF8Encoding(false));
            Debug.Log($"[FrontRoomsMigration] Office cased arch oracle {output}, seed {live.seed} chunk {live.chunk}, "
                + $"edge {live.geometry.a}, north={live.geometry.north} {live.geometry.width:R}m at {live.geometry.centre:R}m.");
            exit = 0;
        }
        catch (Exception error) { Debug.LogException(error); }
        finally
        {
            Reduced.SetValue(null, wasReduced);
            FrontRoomsTransitionKit.DebugForcePhoneTier = wasPhone;
        }
        EditorApplication.Exit(exit);
    }

    static void SampleArch(ArchCase sample, Material officeWall)
    {
        var a = sample.a;
        var b = new GridCoord(a.x + (sample.north ? 0 : 1), a.y + (sample.north ? 1 : 0));
        var sink = new PortalSink();
        if (!sample.excluded)
            Frame.Edge(new Frame.TransitionEdge {
                a = a, b = b, kind = EdgeKind.Arch, themeA = sample.themeA, themeB = sample.themeB,
                start = new Vector3((b.x - sample.origin.x) * MapGrid.CellSize, 0f, (b.y - sample.origin.y) * MapGrid.CellSize),
                along = sample.north ? Vector3.right : Vector3.forward,
                across = sample.north ? Vector3.forward : Vector3.right, height = Mathf.Max(sample.heightA, sample.heightB),
                heightA = sample.heightA, heightB = sample.heightB, centre = sample.centre, width = sample.width, top = sample.head,
                officeWall = officeWall, renovated = sample.renovated
            }, sink);
        sample.surfaces = sink.Export();
        sample.colliders = sink.Colliders.ToArray();
    }

    static ArchLive CaptureLiveArch(Material officeWall)
    {
        const int Seed = 2554;
        var chunk = new GridCoord(20, -5);
        var origin = new GridCoord(chunk.x * MapGrid.ChunkCells, chunk.y * MapGrid.ChunkCells);
        EditorSceneManager.NewScene(NewSceneSetup.EmptyScene, NewSceneMode.Single);
        var root = new GameObject("Office cased arch source probe");
        var profile = UnityEngine.Object.Instantiate(
            AssetDatabase.LoadAssetAtPath<FrontRoomsLevelProfile>("Assets/Levels/FrontRoomsLevel0.asset"));
        var world = root.AddComponent<FrontRoomsMapWorld>();
        try
        {
            profile.generation = profile.Generation(Seed);
            world.Profile = profile;
            world.StreamFocus = new Vector3((chunk.x + .5f) * MapGrid.ChunkSize, 0f, (chunk.y + .5f) * MapGrid.ChunkSize);
            world.BuildForCapture();
            if (!world.Settled || world.FailedChunkCount != 0)
                throw new InvalidOperationException("The actual Office district did not settle.");
            const BindingFlags Internal = BindingFlags.Instance | BindingFlags.NonPublic;
            var excluded = typeof(FrontRoomsMapWorld).GetMethod("TransitionExcluded", Internal);
            var span = typeof(FrontRoomsMapWorld).GetMethod("ArchOpening", Internal);
            for (var y = 0; y < MapGrid.ChunkCells; ++y)
            for (var x = 0; x < MapGrid.ChunkCells; ++x)
            for (var axis = 0; axis < 2; ++axis)
            {
                var north = axis == 1;
                var a = new GridCoord(origin.x + x, origin.y + y);
                var b = new GridCoord(a.x + (north ? 0 : 1), a.y + (north ? 1 : 0));
                if (world.EffectiveEdge(a, b) != EdgeKind.Arch || world.BorderRenovated(a, b)) continue;
                if ((bool)excluded.Invoke(world, new object[] { a }) || (bool)excluded.Invoke(world, new object[] { b })) continue;
                var zoneA = world.Cache.ZoneOf(a);
                var zoneB = world.Cache.ZoneOf(b);
                if (zoneA.theme == zoneB.theme || (zoneA.theme != ZoneTheme.Office && zoneB.theme != ZoneTheme.Office)) continue;
                var args = new object[] { a, north, 0f, 0f };
                span.Invoke(world, args);
                var ha = MapGrid.CeilingHeight(zoneA.height);
                var hb = MapGrid.CeilingHeight(zoneB.height);
                var head = Mathf.Min(ModuleUnits.ArchTop, Mathf.Max(ha, hb) - ModuleUnits.ArchHeaderMin);
                var sample = ArchCase.From("live", origin, a, north, (float)args[3], (float)args[2], head, false, false, zoneA.theme, zoneB.theme);
                sample.heightA = ha;
                sample.heightB = hb;
                SampleArch(sample, officeWall);
                if (sample.surfaces.Length != 2) throw new InvalidOperationException("The actual nonrenovated aperture has no frame.");
                return new ArchLive { seed = Seed, chunk = chunk, settledChunks = world.BuiltChunkCount, geometry = sample };
            }
            throw new InvalidOperationException("The examined source chunk did not contain a live nonrenovated Office arch.");
        }
        finally
        {
            world.Release();
            UnityEngine.Object.DestroyImmediate(root);
            UnityEngine.Object.DestroyImmediate(profile);
        }
    }

    [Serializable] sealed class ArchSnapshot
    {
        public int schemaVersion = 1;
        public string sourceCommit, unityVersion;
        public ArchCase[] cases;
        public ArchLive live;
    }

    [Serializable] sealed class ArchLive
    {
        public int seed, settledChunks;
        public GridCoord chunk;
        public ArchCase geometry;
    }

    [Serializable] sealed class ArchCase
    {
        public string name;
        public GridCoord origin, a;
        public bool north, renovated, excluded;
        public float centre, width, head, heightA, heightB;
        public ZoneTheme themeA, themeB;
        public PortalSurface[] surfaces;
        public PortalCollider[] colliders;

        public static ArchCase From(string name, GridCoord origin, GridCoord a, bool north, float centre, float width, float head,
            bool renovated, bool excluded, ZoneTheme themeA, ZoneTheme themeB)
        {
            var standard = MapGrid.CeilingHeight(ZoneHeight.Standard);
            return new ArchCase {
                name = name, origin = origin, a = a, north = north, centre = centre, width = width, head = head,
                heightA = standard, heightB = standard, renovated = renovated, excluded = excluded, themeA = themeA, themeB = themeB
            };
        }
    }

    static string Name(Texture value) => value != null ? value.name : "";

    static string Argument(string name)
    {
        var args = Environment.GetCommandLineArgs();
        var index = Array.IndexOf(args, name);
        if (index < 0 || index + 1 >= args.Length) throw new ArgumentException("Missing " + name);
        return args[index + 1];
    }

    static Vector3 Local(GridCoord point) => new Vector3((point.x - Origin.x) * MapGrid.CellSize, 0f,
        (point.y - Origin.y) * MapGrid.CellSize);

    static Frame.TransitionCorner At(TestCase test, GridCoord point)
    {
        var cells = new[] { new GridCoord(point.x - 1, point.y - 1), new GridCoord(point.x, point.y - 1),
            new GridCoord(point.x - 1, point.y), point };
        var corner = new Frame.TransitionCorner { point = point, at = Local(point) };
        for (var i = 0; i < 4; ++i)
        {
            corner.theme[i] = test.Theme(cells[i]);
            corner.ceiling[i] = MapGrid.CeilingHeight(ZoneHeight.Standard);
            corner.special |= test.Special(cells[i]);
        }
        for (var i = 0; i < 4; ++i)
        {
            var a = Quadrants[i, 0];
            var b = Quadrants[i, 1];
            corner.arm[i] = test.Kind(cells[a], cells[b]);
            corner.armHeight[i] = Mathf.Max(corner.ceiling[a], corner.ceiling[b]);
        }
        return corner;
    }

    static TestCase Edge(string name, EdgeKind kind, bool oneOffice = false, bool renovated = false, bool north = false,
        bool perpendicular = false, bool special = false)
    {
        var a = Point;
        var b = new GridCoord(a.x + (north ? 0 : 1), a.y + (north ? 1 : 0));
        var test = new TestCase {
            name = name, origin = Origin, point = a, north = north, kind = kind, renovated = renovated,
            centre = kind == EdgeKind.Arch ? 1.26f : 1.5f,
            width = kind == EdgeKind.Arch ? 1.4f : kind == EdgeKind.Door ? 1f : kind == EdgeKind.Window ? 1.4f : 0f,
            hasLine = oneOffice, special = special, specialCell = a,
            edges = perpendicular ? new[] { new Link(a, b, kind), new Link(new GridCoord(b.x - 1, b.y - 1),
                new GridCoord(b.x, b.y - 1), EdgeKind.Wall) } : new[] { new Link(a, b, kind) }
        };
        var sink = new ProbeSink();
        if (!test.Special(a) && !test.Special(b))
        {
            var last = new GridCoord(a.x + 1, a.y + 1);
            var ceiling = MapGrid.CeilingHeight(ZoneHeight.Standard);
            Frame.Base(new Frame.TransitionEdge {
                a = a, b = b, kind = kind, themeA = test.Theme(a), themeB = test.Theme(b),
                start = Local(b), along = north ? Vector3.right : Vector3.forward,
                across = north ? Vector3.forward : Vector3.right, heightA = ceiling, heightB = ceiling,
                centre = test.centre, width = test.width, c0 = At(test, b), c1 = At(test, last),
                renovated = renovated
            }, sink);
        }
        test.mesh = MeshData.Of(sink.Base);
        return test;
    }

    static TestCase Corner(string name, bool freePost = false)
    {
        var se = new GridCoord(Point.x, Point.y - 1);
        var test = new TestCase {
            name = name, origin = Origin, point = Point, corner = true, freePost = freePost,
            hasSingleOffice = true, office = se,
            edges = freePost ? Array.Empty<Link>() : new[] { new Link(se, Point, EdgeKind.Wall) }
        };
        var sink = new ProbeSink();
        Frame.Corner(At(test, Point), sink, null);
        test.mesh = MeshData.Of(sink.Base);
        return test;
    }

    static Live CaptureLive()
    {
        const int Seed = 2554;
        var coordinate = new GridCoord(20, -5);
        EditorSceneManager.NewScene(NewSceneSetup.EmptyScene, NewSceneMode.Single);
        var root = new GameObject("Office wall base source probe");
        var profile = UnityEngine.Object.Instantiate(
            AssetDatabase.LoadAssetAtPath<FrontRoomsLevelProfile>("Assets/Levels/FrontRoomsLevel0.asset"));
        var world = root.AddComponent<FrontRoomsMapWorld>();
        try
        {
            profile.generation = profile.Generation(Seed);
            world.Profile = profile;
            world.StreamFocus = new Vector3((coordinate.x + .5f) * MapGrid.ChunkSize, 0f, (coordinate.y + .5f) * MapGrid.ChunkSize);
            world.BuildForCapture();
            if (!world.Settled || world.FailedChunkCount != 0)
                throw new InvalidOperationException("The normal map failed to settle its Office chunks.");
            foreach (var chunk in root.GetComponentsInChildren<FrontRoomsWallFixtureSet>(true))
            {
                if (!chunk.coord.Equals(coordinate)) continue;
                var renderer = chunk.transform.Find("Transitions/Transition Cove_Base (no shadow)");
                if (renderer == null || !renderer.TryGetComponent<MeshFilter>(out var filter))
                    throw new InvalidOperationException("The actual Office chunk has no Cove_Base renderer.");
                var mesh = filter.sharedMesh;
                return new Live { seed = Seed, coordinate = coordinate, settledChunks = world.BuiltChunkCount,
                    mesh = new MeshData { vertices = mesh.vertices, normals = mesh.normals, uv = mesh.uv, triangles = mesh.triangles } };
            }
            throw new InvalidOperationException("The actual map did not produce the pinned Office chunk.");
        }
        finally
        {
            world.Release();
            UnityEngine.Object.DestroyImmediate(root);
            UnityEngine.Object.DestroyImmediate(profile);
        }
    }

    sealed class ProbeSink : Frame.ISink
    {
        public readonly FrontRoomsTransitionKit.TransitionMesh Base = new FrontRoomsTransitionKit.TransitionMesh();
        public FrontRoomsTransitionKit.TransitionMesh Mesh(Material material, float ceiling, bool castShadows) =>
            new FrontRoomsTransitionKit.TransitionMesh();
        public FrontRoomsTransitionKit.TransitionMesh BaseMesh(float ceiling) => Base;
        public void Collider(Vector3 centre, Vector3 size) { }
    }

    [Serializable] sealed class Snapshot
    {
        public int schemaVersion = 1;
        public string sourceCommit, unityVersion, material, shader, detailTexture, macroTexture, wearTexture;
        public float meshUv, smoothness;
        public Color baseColor;
        public TestCase[] cases;
        public TestCase reduced;
        public Live live;
    }

    [Serializable] sealed class TestCase
    {
        public string name;
        public GridCoord origin, point, specialCell, office;
        public bool north, renovated, corner, freePost, hasLine, hasSingleOffice, special;
        public EdgeKind kind;
        public float centre, width;
        public Link[] edges;
        public MeshData mesh;

        public ZoneTheme Theme(GridCoord cell) =>
            (hasLine ? (north ? cell.y <= point.y : cell.x <= point.x) :
                !hasSingleOffice || cell.Equals(office)) ? ZoneTheme.Office : ZoneTheme.Level0;
        public bool Special(GridCoord cell) => special && cell.Equals(specialCell);
        public EdgeKind Kind(GridCoord a, GridCoord b)
        {
            foreach (var link in edges)
                if (a.Equals(link.a) && b.Equals(link.b) || a.Equals(link.b) && b.Equals(link.a)) return link.kind;
            return EdgeKind.Open;
        }
    }

    [Serializable] struct Link
    {
        public GridCoord a, b;
        public EdgeKind kind;
        public Link(GridCoord a, GridCoord b, EdgeKind kind) { this.a = a; this.b = b; this.kind = kind; }
    }

    [Serializable] sealed class Live
    {
        public int seed, settledChunks;
        public GridCoord coordinate;
        public MeshData mesh;
    }

    [Serializable] sealed class MeshData
    {
        public Vector3[] vertices, normals;
        public Vector2[] uv;
        public int[] triangles;

        public static MeshData Of(FrontRoomsTransitionKit.TransitionMesh mesh) =>
            new MeshData { vertices = mesh.vertices.ToArray(), normals = mesh.normals.ToArray(),
                uv = mesh.uvs.ToArray(), triangles = mesh.triangles.ToArray() };
    }
}
