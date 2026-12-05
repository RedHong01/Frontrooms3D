using System;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.Reflection;
using System.Text;
using FrontRooms.Map;
using UnityEditor;
using UnityEngine;

/// <summary>Exports Scene 4 district P from the authored pool planner and its accepted cache.</summary>
public static class FrontRoomsUnrealPoolRouteExporter
{
    const string StructuresProfileGuid = "726f5ecc3eaf749f3a6b366658c4638c";
    const int SeedTries = 24;
    const string SeedArgument = "-frontRoomsPoolRouteSeed";
    static readonly GridCoord ArrivalCell = new GridCoord(4, 4);
    static readonly GridCoord ArrivalDoor = new GridCoord(4, 5);
    static readonly CellRect ArrivalArea = new CellRect(4, 4, 1, 1);
    static readonly GridCoord[] Steps =
    {
        new GridCoord(1, 0), new GridCoord(-1, 0), new GridCoord(0, 1), new GridCoord(0, -1),
    };

    public static void ExportCommandLine()
    {
        var args = Environment.GetCommandLineArgs();
        var output = Path.GetFullPath(Argument(args, "-frontRoomsPoolRouteOut"));
        var commit = Argument(args, "-frontRoomsExportSourceCommit");
        if (commit.Length != 40 || !Array.TrueForAll(commit.ToCharArray(), Uri.IsHexDigit))
            throw new ArgumentException("Pass the full Unity source revision.");
        var profilePath = AssetDatabase.GUIDToAssetPath(StructuresProfileGuid);
        var profile = AssetDatabase.LoadAssetAtPath<FrontRoomsLevelProfile>(profilePath);
        if (profile == null)
            throw new InvalidOperationException("The profile referenced by FrontRoomsStructures.unity is missing.");

        var library = FrontRoomsPoolLibrary.FromCode();
        if (!library.Complete)
            throw new InvalidOperationException("Missing authored pool modules: " + library.Missing);
        var profileSeed = profile.generation?.seed ?? 20261001;
        var seed = RequestedSeed(args, profileSeed);
        var authored = CaptureLibrary(library, commit);
        var variants = FindVariants(profile.generation, profile.ModuleData(), library, seed, commit);

        Directory.CreateDirectory(output);
        FrontRoomsUnrealChunkExporter.WriteCatalog(Path.Combine(output, "pool-map-catalog.json"), profile,
            commit.ToLowerInvariant(), profileSeed);
        File.WriteAllText(Path.Combine(output, "pool-module-library.json"),
            JsonUtility.ToJson(authored, true) + "\n", new UTF8Encoding(false));
        foreach (var variant in variants)
        {
            var suffix = variant.variant == 0 ? "a" : "b";
            var file = Path.Combine(output, "pool-route-" + suffix + ".json");
            File.WriteAllText(file, JsonUtility.ToJson(variant, true) + "\n", new UTF8Encoding(false));
            Debug.Log($"[FrontRoomsMigration] Pool route {variant.variant} seed {variant.seed} "
                + $"(attempt {variant.acceptedAttempt} from {variant.requestedSeed}), plan {variant.planHash}, "
                + $"{variant.rooms.Count} rooms, {variant.cells.Count} cells, {variant.edges.Count} edges and {variant.focus.Count} guide stops: {file}");
        }
    }

    static int RequestedSeed(string[] args, int profileSeed)
    {
        if (Array.IndexOf(args, SeedArgument) < 0) return profileSeed;
        if (!int.TryParse(Argument(args, SeedArgument), NumberStyles.Integer, CultureInfo.InvariantCulture, out var seed))
            throw new ArgumentException(SeedArgument + " requires a signed 32-bit integer.");
        return seed;
    }

    static LibraryExport CaptureLibrary(FrontRoomsPoolLibrary library, string commit)
    {
        var export = new LibraryExport { sourceCommit = commit.ToLowerInvariant(), unityVersion = Application.unityVersion };
        foreach (var id in FrontRoomsPoolModules.Ids)
            export.modules.Add(new AuthoredModule { id = id, data = new AuthoredModuleData(library.Get(id)) });
        return export;
    }

    static RouteExport[] FindVariants(MapSettings settings, IReadOnlyList<RoomModuleData> modules,
        FrontRoomsPoolLibrary library, int seed, string commit)
    {
        var error = "";
        for (var attempt = 0; attempt < SeedTries; ++attempt)
        {
            // Scene 4 V rebuilds both variants on the first seed that accepts both plans.
            var probe = unchecked(seed + attempt);
            var cacheA = FrontRoomsExitPlanner.CacheFor(settings, modules, probe, FrontRoomsPoolPlanner.PoolFloor);
            var planA = FrontRoomsPoolPlanner.Plan(cacheA, library, ArrivalArea, ArrivalDoor, probe, FrontRoomsPoolPlanOptions.Variant(0));
            if (!planA.Ready) { error = planA.error; continue; }
            var cacheB = FrontRoomsExitPlanner.CacheFor(settings, modules, probe, FrontRoomsPoolPlanner.PoolFloor);
            var planB = FrontRoomsPoolPlanner.Plan(cacheB, library, ArrivalArea, ArrivalDoor, probe, FrontRoomsPoolPlanOptions.Variant(1));
            if (!planB.Ready) { error = planB.error; continue; }
            var variants = new[] { Capture(planA, cacheA, 0, commit), Capture(planB, cacheB, 1, commit) };
            foreach (var variant in variants)
            {
                variant.requestedSeed = seed;
                variant.acceptedAttempt = attempt + 1;
            }
            return variants;
        }

        throw new InvalidOperationException($"No common Scene 4 district P seed in {SeedTries} tries from {seed}: {error}");
    }

    static List<HashEdge> CaptureHashEdges(FrontRoomsPoolPlan plan)
    {
        // MakeHash enumerates the first-insert order of this dictionary, even when Repair changes its values.
        // The public occupied-cell view is filtered and sorted. Read the original enumeration for the oracle.
        var field = typeof(FrontRoomsPoolPlan).GetField("edges", BindingFlags.Instance | BindingFlags.NonPublic);
        if (!(field?.GetValue(plan) is Dictionary<long, EdgeKind> edges))
            throw new InvalidOperationException("The pool planner's source edge order is unavailable.");

        var ordered = new List<HashEdge>();
        var hash = 2166136261u;
        void Mix(int value) => hash = unchecked((hash ^ (uint)value) * 16777619u);
        Mix(plan.Seed);
        Mix(plan.OriginChunk.x);
        Mix(plan.OriginChunk.y);
        foreach (var room in plan.Rooms)
        {
            foreach (var letter in room.id) Mix(letter);
            Mix(room.origin.x);
            Mix(room.origin.y);
        }
        foreach (var entry in edges)
        {
            if (entry.Value == EdgeKind.Wall) continue;
            var key = entry.Key;
            var y = (int)((key >> 1) & 0x7fffffffL);
            if ((y & 0x40000000) != 0) y |= int.MinValue;
            var a = new GridCoord((int)(key >> 33), y);
            var b = a + ((key & 1L) != 0 ? Steps[0] : Steps[2]);
            if (MapGrid.EdgeId(a, b) != key)
                throw new InvalidOperationException("A pool hash edge did not preserve its source key.");
            ordered.Add(new HashEdge { a = a, b = b, kind = (int)entry.Value });
            Mix((int)(key & 0x7fffffffL));
            Mix(unchecked((int)(key >> 31)));
            Mix((int)entry.Value);
        }
        if (!string.Equals(hash.ToString("x8", CultureInfo.InvariantCulture), plan.Hash, StringComparison.Ordinal))
            throw new InvalidOperationException("The exported pool edge order does not reproduce the source plan hash.");
        return ordered;
    }

    static RouteExport Capture(FrontRoomsPoolPlan plan, FrontRoomsMapCache cache, int variant, string commit)
    {
        var stair = plan.RoomById("PL_FireStair");
        if (stair == null) throw new InvalidOperationException("The accepted plan has no authored fire stair.");
        var stairFoot = new GridCoord(stair.origin.x, stair.origin.y + stair.depth - 1);
        var at = new RouteExport
        {
            sourceCommit = commit.ToLowerInvariant(),
            unityVersion = Application.unityVersion,
            variant = variant,
            seed = plan.FloorSeed,
            floor = FrontRoomsPoolPlanner.PoolFloor,
            planHash = plan.Hash,
            hashEdges = CaptureHashEdges(plan),
            origin = plan.OriginCell,
            arrivalCell = ArrivalCell,
            arrivalDoor = ArrivalDoor,
            entranceOutside = plan.EntranceOutside,
            entranceIn = plan.EntranceIn,
            frontCell = plan.FrontCell,
            exitCell = plan.ExitCell,
            landing = new Landing { head = stair.origin, foot = stairFoot, gateInside = stairFoot, gateOutside = stairFoot + new GridCoord(0, 1) },
            exit = new Exit { distance = plan.exit.distance, area = new ExitArea(plan.exit.ExitArea), nextDoor = plan.exit.NextDoorCell },
            focus = FrontRoomsStructuresPoolRoute.StopFoci(plan, out _),
            approachRoute = ApproachPath(plan, cache),
        };
        if (at.focus.Count != FrontRoomsPoolPlan.FocusNames.Length)
            throw new InvalidOperationException("The accepted district does not have its full ordered guide.");

        var edges = new HashSet<long>();
        foreach (var room in plan.Rooms)
        {
            at.rooms.Add(new Room(room, plan));
            for (var j = 0; j < room.depth; ++j)
            for (var i = 0; i < room.width; ++i)
            {
                var cell = new GridCoord(room.origin.x + i, room.origin.y + j);
                if (plan.IsVoid(cell)) continue;
                var floor = plan.CellOf(cell);
                at.cells.Add(new Cell(cell, room.index, floor,
                    room.module == null ? ModuleLamp.Auto : room.module.LampAt(i, j)));
                AddFloorProbes(at.floorProbes, cell, floor);
                foreach (var side in Steps)
                {
                    var next = cell + side;
                    if (!edges.Add(MapGrid.EdgeId(cell, next))) continue;
                    var a = cell;
                    var b = next;
                    if (b.x < a.x || b.y < a.y) { a = next; b = cell; }
                    var kind = plan.EdgeOf(a, b);
                    plan.TryRecord(a, b, out var record);
                    var role = EdgeRole(plan, a, b, kind, record.style);
                    at.edges.Add(new Edge { a = a, b = b, kind = (int)kind, style = (int)record.style,
                        width = record.archWidth, crown = record.crown, trim = record.trim, role = role });
                }
            }
        }
        at.cells.Sort((a, b) => SortCell(a.x, a.y, b.x, b.y));
        at.edges.Sort((a, b) =>
        {
            var first = SortCell(a.a.x, a.a.y, b.a.x, b.a.y);
            return first != 0 ? first : SortCell(a.b.x, a.b.y, b.b.x, b.b.y);
        });

        // Scene 4 can jump to its guide stops. Build a continuous diagnostic walk in that order
        // using the accepted plan's directed step rule, including the physical EXIT front at stop 11.
        at.route.Add(plan.EntranceIn);
        for (var i = 0; i < at.focus.Count; ++i)
        {
            AppendWalk(at.route, plan, at.focus[i].cell);
            if (i == 11) AppendWalk(at.route, plan, plan.FrontCell);
        }
        at.returnRoute.Add(at.route[at.route.Count - 1]);
        AppendWalk(at.returnRoute, plan, plan.EntranceIn);
        CaptureOutside(at, plan, cache);
        return at;
    }

    static void CaptureOutside(RouteExport at, FrontRoomsPoolPlan plan, FrontRoomsMapCache cache)
    {
        var chunks = new HashSet<GridCoord>();
        foreach (var cell in at.approachRoute)
        {
            var chunk = MapGrid.ChunkOf(cell);
            if (!plan.IsPlanChunk(chunk)) chunks.Add(chunk);
        }

        var edges = new HashSet<long>();
        foreach (var coord in chunks)
        {
            var chunk = cache.Get(coord);
            for (var j = 0; j < MapGrid.ChunkCells; ++j)
            for (var i = 0; i < MapGrid.ChunkCells; ++i)
            {
                var cell = chunk.Cell(i, j);
                var index = MapGrid.LocalIndex(i, j);
                at.outsideCells.Add(new OutsideCell
                {
                    x = cell.x, y = cell.y, theme = (int)cache.ZoneOf(cell).theme,
                    height = (int)chunk.height[index], lamp = (int)chunk.lamp[index],
                    reserved = ArrivalArea.Contains(cell.x, cell.y),
                });
                foreach (var side in Steps)
                {
                    var next = cell + side;
                    if (!edges.Add(MapGrid.EdgeId(cell, next))) continue;
                    var a = cell;
                    var b = next;
                    if (b.x < a.x || b.y < a.y) { a = next; b = cell; }
                    at.outsideEdges.Add(ReadOutsideEdge(plan, cache, a, b));
                }
            }
        }

        at.outsideCells.Sort((a, b) => SortCell(a.x, a.y, b.x, b.y));
        at.outsideEdges.Sort((a, b) =>
        {
            var first = SortCell(a.a.x, a.a.y, b.a.x, b.a.y);
            return first != 0 ? first : SortCell(a.b.x, a.b.y, b.b.x, b.b.y);
        });
    }

    static OutsideEdge ReadOutsideEdge(FrontRoomsPoolPlan plan, FrontRoomsMapCache cache, GridCoord a, GridCoord b)
    {
        var sourceKind = cache.Edge(a, b);
        var edge = new OutsideEdge { a = a, b = b, kind = (int)sourceKind, cacheKind = (int)sourceKind, role = "" };
        var aChunk = cache.Get(MapGrid.ChunkOf(a));
        var origin = aChunk.Origin;
        edge.height = Math.Max(MapGrid.CeilingHeight(aChunk.height[MapGrid.LocalIndex(a.x - origin.x, a.y - origin.y)]),
            MapGrid.CeilingHeight(cache.ZoneOf(b).height));

        // ReservedEdge makes the start area's sides ordinary outside-height walls, except its north side.
        // Scene 4 then puts StartAreaWall, a Standard-height solid wall, on that north edge as its own object.
        if (a == ArrivalCell || b == ArrivalCell)
        {
            edge.kind = (int)EdgeKind.Wall;
            var northWall = a == ArrivalCell && b == ArrivalDoor;
            edge.height = northWall ? ModuleUnits.StandardCeiling :
                MapGrid.CeilingHeight(cache.ZoneOf(a == ArrivalCell ? b : a).height);
            edge.role = northWall ? "arrivalWall" : "startWall";
            return edge;
        }

        if (a == plan.EntranceOutside && b == plan.EntranceIn) edge.role = "entrance";
        switch (sourceKind)
        {
            case EdgeKind.Arch:
                if (!cache.ArchOverride(a, b, out edge.openingWidth, out edge.openingCenter))
                    MapArch.Opening(cache.Generator.Seed, a, a.y != b.y, out edge.openingWidth, out edge.openingCenter);
                edge.openingTop = Math.Min(ModuleUnits.ArchTop, edge.height - ModuleUnits.ArchHeaderMin);
                break;
            case EdgeKind.Door:
                edge.openingCenter = MapGrid.CellSize * .5f;
                edge.openingWidth = ModuleUnits.DoorWidth;
                edge.openingTop = ModuleUnits.DoorHeight;
                break;
            case EdgeKind.Window:
                edge.openingCenter = MapGrid.CellSize * .5f;
                edge.openingWidth = ModuleUnits.WindowWidth;
                edge.openingTop = ModuleUnits.WindowTop;
                edge.sill = ModuleUnits.WindowSill;
                break;
        }
        return edge;
    }

    static void AddFloorProbes(List<FloorProbe> probes, GridCoord cell, ModuleCell floor)
    {
        var side = MapGrid.CellSize;
        var middle = side * .5f;
        void Sample(float u, float v) => probes.Add(new FloorProbe
        {
            x = cell.x, y = cell.y, u = u, v = v,
            floorY = floor.FloorAt(u, v), stepY = floor.StepAt(u, v),
        });

        // Explicit local samples: a world-space query at u/v == cell size would address the neighbour.
        Sample(middle, middle);
        Sample(0f, 0f);
        Sample(side, 0f);
        Sample(0f, side);
        Sample(side, side);
        if (floor.connector != CellConnector.Stair) return;
        for (var i = 0; i < floor.stairRisers; ++i)
        {
            var distance = floor.stairFrom + (i + .5f) * floor.stairRun;
            if (distance < 0f || distance > side)
                throw new InvalidOperationException("A pool stair tread extends outside its authored cell " + cell + ".");
            switch (floor.stairDir & 3)
            {
                case 0: Sample(middle, distance); break;
                case 1: Sample(distance, middle); break;
                case 2: Sample(middle, side - distance); break;
                default: Sample(side - distance, middle); break;
            }
        }
    }

    static string EdgeRole(FrontRoomsPoolPlan plan, GridCoord a, GridCoord b, EdgeKind kind, PoolEdgeStyle style)
    {
        if (a == plan.FrontCell && b == plan.ExitCell) return "exit";
        if (a == plan.EntranceOutside && b == plan.EntranceIn) return "entrance";
        if (style == PoolEdgeStyle.Gate) return "darkGate";
        if (kind != EdgeKind.Door) return "";
        var inFireA = plan.RoomAt(a)?.id == "PL_FireStair";
        var inFireB = plan.RoomAt(b)?.id == "PL_FireStair";
        return inFireA != inFireB ? "fireStairDoor" : "door";
    }

    static List<GridCoord> ApproachPath(FrontRoomsPoolPlan plan, FrontRoomsMapCache cache)
    {
        var distance = FrontRoomsExitPlanner.WalkDistances(cache, ArrivalArea, ArrivalDoor, plan.ExitCell, true,
            FrontRoomsPoolPlanner.BandMax);
        var cell = plan.EntranceOutside;
        if (!distance.TryGetValue(cell, out var steps) || steps != plan.walkToEntrance)
            throw new InvalidOperationException("The accepted plan cannot reproduce its approach length.");
        var backwards = new List<GridCoord> { cell };
        while (cell != ArrivalDoor)
        {
            var found = false;
            foreach (var side in Steps)
            {
                var next = cell + side;
                if (!distance.TryGetValue(next, out var shorter) || shorter != steps - 1 ||
                    !FrontRoomsExitPlanner.Walkable(cache.Edge(cell, next))) continue;
                cell = next;
                steps = shorter;
                backwards.Add(cell);
                found = true;
                break;
            }
            if (!found) throw new InvalidOperationException("The accepted approach has no continuous predecessor.");
        }
        backwards.Reverse();
        return backwards;
    }

    static void AppendWalk(List<GridCoord> route, FrontRoomsPoolPlan plan, GridCoord goal)
    {
        var start = route[route.Count - 1];
        if (goal == start) return;
        var predecessor = new Dictionary<GridCoord, GridCoord> { [start] = start };
        var pending = new Queue<GridCoord>();
        pending.Enqueue(start);
        while (pending.Count > 0 && !predecessor.ContainsKey(goal))
        {
            var here = pending.Dequeue();
            foreach (var side in Steps)
            {
                var next = here + side;
                if (predecessor.ContainsKey(next) || plan.RoomAt(next) == null ||
                    !FrontRoomsExitPlanner.Walkable(plan.EdgeOf(here, next))) continue;
                var up = PoolRules.EdgeFloor(plan.CellOf(next), -side.x, -side.y) -
                    PoolRules.EdgeFloor(plan.CellOf(here), side.x, side.y);
                if (up > PoolRules.StepUp + 1e-3f) continue;
                predecessor.Add(next, here);
                pending.Enqueue(next);
            }
        }
        if (!predecessor.ContainsKey(goal))
            throw new InvalidOperationException($"Accepted pool plan {plan.Hash} has no walk from {start} to guide cell {goal}.");
        var segment = new List<GridCoord>();
        for (var cell = goal; cell != start; cell = predecessor[cell]) segment.Add(cell);
        segment.Reverse();
        route.AddRange(segment);
    }

    static int SortCell(int ax, int ay, int bx, int by) => ay != by ? ay.CompareTo(by) : ax.CompareTo(bx);

    static string Argument(string[] args, string name)
    {
        var index = Array.IndexOf(args, name);
        if (index < 0 || index + 1 == args.Length || string.IsNullOrWhiteSpace(args[index + 1]))
            throw new ArgumentException("Missing " + name);
        return args[index + 1];
    }

    [Serializable]
    sealed class LibraryExport
    {
        public string schema = "frontrooms.unity.pool-module-library";
        public int schemaVersion = 1;
        public string sourceCommit, unityVersion;
        public List<AuthoredModule> modules = new List<AuthoredModule>();
    }

    [Serializable]
    struct AuthoredModule
    {
        public string id;
        public AuthoredModuleData data;
    }

    // Unity intentionally excludes the pool and its edge styling from RoomModuleData asset serialization.
    // These plain exporter fields retain the complete normalized planner input without altering the assets.
    [Serializable]
    sealed class AuthoredModuleData
    {
        public int width, depth, minTier, maxTier;
        public ZoneHeight height;
        public ZoneTheme theme;
        public ModuleEdge[] south, north, west, east, innerEast, innerNorth;
        public AuthoredEdgeRecord[] edgeRecords;
        public ModuleColumns columns;
        public ModuleColumn[] customColumns;
        public ModuleFill fill;
        public ModuleProp[] props;
        public ModuleMarker[] markers;
        public ModuleLamp[] lamps;
        public float weight;
        public bool allowRotate, backOfHouse;
        public ModulePlacement placement;
        public ModuleTrigger trigger;
        public ModuleFinish finish;
        public ModulePool pool;

        public AuthoredModuleData(RoomModuleData source)
        {
            width = source.width;
            depth = source.depth;
            height = source.height;
            theme = source.theme;
            south = source.south;
            north = source.north;
            west = source.west;
            east = source.east;
            innerEast = source.innerEast;
            innerNorth = source.innerNorth;
            edgeRecords = Array.ConvertAll(source.edgeRecords, edge => new AuthoredEdgeRecord
            {
                side = edge.side, index = edge.index, archWidth = edge.archWidth,
                style = edge.style, crown = edge.crown, trim = edge.trim,
            });
            columns = source.columns;
            customColumns = source.customColumns;
            fill = source.fill;
            props = source.props;
            markers = source.markers;
            lamps = source.lamps;
            weight = source.weight;
            allowRotate = source.allowRotate;
            minTier = source.minTier;
            maxTier = source.maxTier;
            placement = source.placement;
            trigger = source.trigger;
            finish = source.finish;
            backOfHouse = source.backOfHouse;
            pool = source.pool;
        }
    }

    [Serializable]
    struct AuthoredEdgeRecord
    {
        public ModuleSide side;
        public int index;
        public float archWidth, crown;
        public PoolEdgeStyle style;
        public byte trim;
    }

    [Serializable]
    struct HashEdge
    {
        public GridCoord a, b;
        public int kind;
    }

    [Serializable]
    sealed class RouteExport
    {
        public string schema = "frontrooms.unity.pool-route";
        public int schemaVersion = 1;
        public string sourceCommit, unityVersion;
        public int variant, seed, floor, requestedSeed, acceptedAttempt;
        public string planHash;
        public List<HashEdge> hashEdges;
        public GridCoord origin, arrivalCell, arrivalDoor, entranceOutside, entranceIn, frontCell, exitCell;
        public List<Room> rooms = new List<Room>();
        public List<Cell> cells = new List<Cell>();
        public List<Edge> edges = new List<Edge>();
        public List<PoolFocus> focus;
        public List<GridCoord> route = new List<GridCoord>();
        public List<GridCoord> returnRoute = new List<GridCoord>();
        public List<GridCoord> approachRoute;
        public List<OutsideCell> outsideCells = new List<OutsideCell>();
        public List<OutsideEdge> outsideEdges = new List<OutsideEdge>();
        public List<FloorProbe> floorProbes = new List<FloorProbe>();
        public Landing landing;
        public Exit exit;
    }

    [Serializable]
    sealed class Room
    {
        public int index;
        public string id, part;
        public GridCoord origin;
        public int width, depth, theme;
        public float baseY, ceilingY;
        public int ceiling, lampKit, upper;
        public float tileTop, bandLow, bandHigh;
        public bool bandOnFloor;
        public List<ModuleStandIn> standIns = new List<ModuleStandIn>();
        public int columns;
        public ModuleColumn[] customColumns;

        public Room(PoolRoom room, FrontRoomsPoolPlan plan)
        {
            index = room.index;
            id = room.id;
            part = room.part;
            origin = room.origin;
            width = room.width;
            depth = room.depth;
            theme = (int)room.zone.theme;
            baseY = room.BaseY;
            ceilingY = room.CeilingY;
            var module = room.module;
            columns = module == null ? (int)ModuleColumns.Auto : (int)module.columns;
            customColumns = module?.customColumns ?? Array.Empty<ModuleColumn>();
            if (module == null)
            {
                // The source builds the approach using the ordinary map ceiling and lamps.
                ceiling = (int)PoolCeiling.Grid;
                lampKit = (int)PoolLampKit.Troffer;
                return;
            }

            var skin = PoolRules.SkinOf(module);
            ceiling = (int)skin.ceiling;
            lampKit = (int)skin.lampKit;
            upper = (int)skin.upper;
            tileTop = skin.tileTop;
            bandLow = skin.bandLow;
            bandHigh = skin.bandHigh;
            bandOnFloor = skin.bandOnFloor;
            for (var i = 0; i < skin.standIns.Length; ++i)
                if (!plan.KitLeftOut(room, i)) standIns.Add(skin.standIns[i]);
        }
    }

    [Serializable]
    struct Cell
    {
        public int x, y, room;
        public float floorY, slopeX, slopeZ, waterY;
        public int water;
        public bool beach;
        public int connector, stairDir, stairRisers;
        public float stairFrom, stairRise, stairRun;
        public int lamp;

        public Cell(GridCoord address, int room, ModuleCell cell, ModuleLamp lamp)
        {
            x = address.x;
            y = address.y;
            this.room = room;
            floorY = cell.floorY;
            slopeX = cell.slopeX;
            slopeZ = cell.slopeZ;
            waterY = cell.waterY;
            water = (int)cell.water;
            beach = cell.beach;
            connector = (int)cell.connector;
            stairDir = cell.stairDir;
            stairRisers = cell.stairRisers;
            stairFrom = cell.stairFrom;
            stairRise = cell.stairRise;
            stairRun = cell.stairRun;
            this.lamp = (int)lamp;
        }
    }

    [Serializable]
    struct Edge
    {
        public GridCoord a, b;
        public int kind, style;
        public float width, crown;
        public int trim;
        public string role;
    }

    [Serializable]
    struct OutsideCell
    {
        public int x, y, theme, height, lamp;
        public bool reserved;
    }

    [Serializable]
    struct OutsideEdge
    {
        public GridCoord a, b;
        public int kind, cacheKind;
        public float height, openingWidth, openingCenter, openingTop, sill;
        public string role;
    }

    [Serializable]
    struct FloorProbe
    {
        public int x, y;
        public float u, v, floorY, stepY;
    }

    [Serializable]
    struct Landing
    {
        public GridCoord head, foot, gateInside, gateOutside;
    }

    [Serializable]
    struct Exit
    {
        public int distance;
        public ExitArea area;
        public GridCoord nextDoor;
    }

    [Serializable]
    struct ExitArea
    {
        public int x, y, width, depth;

        public ExitArea(CellRect area)
        {
            x = area.x;
            y = area.y;
            width = area.w;
            depth = area.h;
        }
    }
}
