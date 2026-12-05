using System;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using FrontRooms.Map;
using UnityEditor;
using UnityEngine;

/// <summary>Records the shipped floor planners after each descent with a fixed run tier.</summary>
public static class FrontRoomsUnrealFloorOracle
{
    const string ProfilePath = "Assets/Levels/FrontRoomsLevel0.asset";
    const int RunSeed = 20656951;
    const int Tier = 1;
    // Go beyond the deepest individually named handset cue on B7.
    const int LastFloor = 10;

    public static void ExportCommandLine()
    {
        var args = Environment.GetCommandLineArgs();
        var output = Path.GetFullPath(Argument(args, "-frontRoomsFloorOracleOut"));
        var source = Argument(args, "-frontRoomsExportSourceCommit");
        var lastFloor = LastFloor;
        const string lastFloorOption = "-frontRoomsFloorOracleLastFloor";
        if (Array.IndexOf(args, lastFloorOption) >= 0 &&
            (!int.TryParse(Argument(args, lastFloorOption), NumberStyles.None, CultureInfo.InvariantCulture, out lastFloor) ||
             lastFloor < 2))
            throw new ArgumentException("The last floor must be an integer of at least 2.");
        if (source.Length != 40 || !Array.TrueForAll(source.ToCharArray(), Uri.IsHexDigit))
            throw new ArgumentException("Pass the full Unity revision.");

        var profile = AssetDatabase.LoadAssetAtPath<FrontRoomsLevelProfile>(ProfilePath);
        if (profile == null || !profile.walkableStair)
            throw new InvalidOperationException("Expected the authored walkable-stair profile.");
        var modules = profile.ModuleData();
        var findVestibule = Array.IndexOf(args, "-frontRoomsFloorOracleFindVestibule") >= 0;
        var initial = StartGroupTemplate.From(profile.StationData(), FrontRoomsMapWorld.KitFootprint, out var whyStart);
        if (initial == null)
            throw new InvalidOperationException("Missing authored reception: " + whyStart);
        var waiting = FloorStationTemplate.From(profile.FloorStationData(ZoneTheme.Level0), FrontRoomsMapWorld.KitFootprint, out var whyWaiting);
        var desk = FloorStationTemplate.From(profile.FloorStationData(ZoneTheme.Office), FrontRoomsMapWorld.KitFootprint, out var whyDesk);
        if (waiting == null || desk == null)
            throw new InvalidOperationException("Missing lower station template: " + whyWaiting + " / " + whyDesk);

        var worldDoor = new GridCoord(Mathf.FloorToInt(FrontRooms3DGame.TitleCenterX / MapGrid.CellSize), 2);
        var runSeed = findVestibule ? FindVestibuleSeed(profile, modules, initial, worldDoor) : RunSeed;
        var settings = profile.Generation(runSeed);
        var cache = new FrontRoomsMapCache(settings, modules) { Tier = Tier };
        var start = FrontRoomsStartGroup.Plan(cache, initial, worldDoor);
        if (!start.Ready)
            throw new InvalidOperationException("Could not plan the authored opening: " + start.error);
        var exit = FrontRoomsExitPlanner.StairFromStartGroup(cache, start.layout.strip, start.exit, out var stairRejected);
        var data = new FloorOracle
        {
            sourceCommit = source.ToLowerInvariant(),
            unityVersion = Application.unityVersion,
            runSeed = runSeed,
            tier = Tier,
            openingStairRejection = stairRejected,
        };
        data.floors.Add(Record(1, new FloorSeedPlan { seed = runSeed }, start.layout.strip, start.layout.door, exit, start));
        for (var floor = 2; floor <= lastFloor && exit.found; ++floor)
        {
            var area = exit.NextStartArea;
            var door = exit.NextDoorCell;
            var seed = exit.stair
                ? FrontRoomsExitPlanner.SeedForStair(runSeed, floor, exit.exitCell, settings, modules, Tier, out cache)
                : FrontRoomsExitPlanner.SeedFor(runSeed, floor, exit.exitCell, settings, modules, Tier, out cache);
            FrontRoomsExitPlanner.BandFor(floor, out var lo, out var hi);
            exit = FrontRoomsExitPlanner.ChooseStairExit(cache, area, door, seed.seed, lo, hi);
            var station = FrontRoomsFloorStation.Plan(cache, waiting, desk, area, door, exit, 1,
                profile.floorBands, profile.floorBandStation);
            data.floors.Add(Record(floor, seed, area, door, exit, station));
        }

        Directory.CreateDirectory(Path.GetDirectoryName(output));
        File.WriteAllText(output, JsonUtility.ToJson(data, true) + "\n");
        Debug.Log($"[FrontRoomsMigration] Captured {data.floors.Count} consecutive authored floors at tier {Tier}: {output}");
    }

    static int FindVestibuleSeed(FrontRoomsLevelProfile profile, List<RoomModuleData> modules, StartGroupTemplate initial, GridCoord worldDoor)
    {
        for (var runSeed = 20656952; runSeed < 20657080; ++runSeed)
        {
            var cache = new FrontRoomsMapCache(profile.Generation(runSeed), modules) { Tier = Tier };
            var start = FrontRoomsStartGroup.Plan(cache, initial, worldDoor);
            if (start.Ready && start.exit.found &&
                !FrontRoomsExitPlanner.StairFromStartGroup(cache, start.layout.strip, start.exit, out _).stair)
                return runSeed;
        }

        throw new InvalidOperationException("The seed range did not produce an authored C22 vestibule.");
    }

    static FloorRow Record(int floor, FloorSeedPlan seed, CellRect area, GridCoord door, ExitPlan exit, StartGroupPlan station)
    {
        var row = new FloorRow
        {
            floor = floor,
            seed = seed.seed,
            seedTries = seed.tries,
            standard = seed.standard,
            arrivalArea = area,
            arrival = door,
            exitFound = exit.found,
            exitCell = exit.exitCell,
            exitFront = exit.frontCell,
            walkable = exit.stair,
            corridor = exit.corridor,
            distance = exit.distance,
            throughGlass = exit.throughGlass,
            stationFit = station.Ready,
            stationTheme = station.floor != null && station.Ready ? (int)station.floor.theme : -1,
            stationHash = station.Ready ? station.mapCarve.Hash : "",
            stationArea = station.Ready ? station.layout.station : default,
        };
        Debug.Log(string.Format(CultureInfo.InvariantCulture,
            "[FrontRoomsMigration] Floor {0}, seed {1}, arrival {2}, EXIT {3}, station {4}.",
            floor, seed.seed, door, exit.exitCell, row.stationHash));
        return row;
    }

    static string Argument(string[] arguments, string name)
    {
        var index = Array.IndexOf(arguments, name);
        if (index < 0 || index + 1 == arguments.Length)
            throw new ArgumentException("Missing " + name);
        return arguments[index + 1];
    }

    [Serializable]
    sealed class FloorOracle
    {
        public string schema = "frontrooms.unity.deep-floor-oracle";
        public string sourceCommit;
        public string unityVersion;
        public int runSeed, tier;
        public string openingStairRejection;
        public List<FloorRow> floors = new List<FloorRow>();
    }

    [Serializable]
    sealed class FloorRow
    {
        public int floor, seed, seedTries;
        public bool standard;
        public CellRect arrivalArea;
        public GridCoord arrival, exitCell, exitFront;
        public bool exitFound, walkable, corridor, throughGlass;
        public int distance;
        public bool stationFit;
        public int stationTheme;
        public string stationHash;
        public CellRect stationArea;
    }
}
