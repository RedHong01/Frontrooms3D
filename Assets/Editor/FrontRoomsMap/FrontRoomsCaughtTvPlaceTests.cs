using System;
using System.Reflection;
using FrontRooms.Map;
using UnityEditor;
using UnityEngine;

/// <summary>
/// EditMode tests for which set the caught TV shows (FrontRoomsCaughtTvPlace; Red 2026-12-20: by the place the player is caught in). Covered: the
/// rule over every input; the three station modules the maps use (floor 1's reception, the two rooms of the floors below), each with
/// its wall TV and its key inside its own footprint, so the guard's room and the set seen from below are one place; and Of for a player
/// standing on generated maps: every cell round floor 1's start (the guard's room, the corridor, the start rooms, Office zones, Level 0) and
/// every cell of a pool plan. The maps are caches alone, nothing is built and no scene is touched (the interaction tests' census idiom), so
/// the fields SetStation and Begin would fill are set by reflection. Deterministic: fixed seeds, no clock.
/// Batch: -executeMethod FrontRoomsCaughtTvPlaceTests.RunBatch -quit (throws on FAIL). Editor script: ASCII, no tuples.
/// </summary>
public static class FrontRoomsCaughtTvPlaceTests
{
    const BindingFlags Members = BindingFlags.NonPublic | BindingFlags.Public | BindingFlags.Instance;
    static readonly string[] Stations = { "Station_FrontDesk_4x4", "Station_Waiting_3x2", "Station_Desk_3x3" };
    // Seed 20656951 plans the stand-in station at door row 2 (FrontRoomsMapInteractionTests' StationPinSeed).
    const int StationSeed = 20656951, PoolSeed = 20261001, PoolSeeds = 24;
    const int Around = 48;

    static int checks;

    [MenuItem("FrontRooms/Map/Test caught TV place")]
    public static void Run() => Execute();

    public static void RunBatch() => Execute();

    static void Execute()
    {
        checks = 0;
        Check("the rule: the guard's room is the wall set in every zone; outside it Office is the desk monitor and all else the cart", () =>
        {
            foreach (ZoneTheme theme in Enum.GetValues(typeof(ZoneTheme)))
                if (FrontRoomsCaughtTvPlace.Rule(true, theme) != FrontRoomsCaughtTvSet.Station || FrontRoomsCaughtTvPlace.Rule(false, theme) != Outside(theme)) return false;
            return true;
        });
        foreach (var name in Stations)
            Check(name + " hangs its TV above the player's eye and keeps its key, both inside its footprint", () => HoldsTvAndKey(name));
        Check("no map and no player: the cart", () => FrontRoomsCaughtTvPlace.Of(null) == FrontRoomsCaughtTvSet.Cart);
        OnMap("round floor 1's start", StationMap, cells => cells.station == 16 && cells.office > 0 && cells.level0 > 0 && cells.start > 0);
        OnMap("over a pool plan", PoolMap, cells => cells.station == 0 && cells.pool > 0);
        Debug.Log("[CaughtTvPlaceTests] PASS: " + checks + " checks");
    }

    static FrontRoomsCaughtTvSet Outside(ZoneTheme theme) => theme == ZoneTheme.Office ? FrontRoomsCaughtTvSet.Office : FrontRoomsCaughtTvSet.Cart;

    static bool HoldsTvAndKey(string name)
    {
        var data = AssetDatabase.LoadAssetAtPath<FrontRoomsRoomModule>(FrontRoomsRoomModule.Folder + "/" + name + ".asset").data;
        bool tv = false, key = false;
        foreach (var p in data.props)
            if (p.kit == "Kit_CRTTV_Station") tv = p.y > ModuleUnits.PlayerEye && p.x > 0f && p.z > 0f && p.x < data.WidthMetres && p.z < data.DepthMetres;
        foreach (var m in data.markers)
            if (m.kind == ModuleMarkerKind.KeySpot) key = m.x > 0f && m.z > 0f && m.x < data.WidthMetres && m.z < data.DepthMetres;
        return tv && key;
    }

    // ---------- a player on a generated map ----------

    sealed class Cells { public int station, start, office, level0, pool; }

    // Floor 1 as the game plans it: the start group carved into the cache, the start rooms south of its door.
    static GridCoord StationMap(FrontRoomsMapWorld world)
    {
        var profile = FrontRoomsLevelProfiles.Resolve();
        var cache = FrontRoomsExitPlanner.CacheFor(profile.generation, profile.ModuleData(), StationSeed, 1);
        var template = StartGroupTemplate.From(FrontRoomsMapVerification.StandInStation(4), null, out var why);
        if (template == null) throw new Exception("the stand-in station is refused: " + why);
        var plan = FrontRoomsStartGroup.Plan(cache, template, new GridCoord(Mathf.FloorToInt(FrontRooms3DGame.TitleCenterX / MapGrid.CellSize), 2));
        if (!plan.Ready) throw new Exception("no start planned on seed " + StationSeed + ": " + plan.error);
        Set(world, "Cache", cache);
        Set(world, "station", plan.layout);
        Set(world, "hasStation", true);
        var strip = plan.layout.strip;
        world.SetStartArea(new RectInt(strip.x, strip.y, strip.w, strip.h), plan.layout.door);
        return plan.layout.door;
    }

    // The structures scene's pool route on a cache (FrontRoomsBackOfHouseDoorTests.PoolDoors: arrival cell (4, 4), door (4, 5)).
    static GridCoord PoolMap(FrontRoomsMapWorld world)
    {
        var profile = FrontRoomsLevelProfiles.Resolve();
        var library = FrontRoomsPoolLibrary.FromCode();
        for (var seed = PoolSeed; seed < PoolSeed + PoolSeeds; seed++)
        {
            var cache = FrontRoomsExitPlanner.CacheFor(profile.generation, profile.ModuleData(), seed, FrontRoomsPoolPlanner.PoolFloor);
            if (!FrontRoomsPoolPlanner.Plan(cache, library, new CellRect(4, 4, 1, 1), new GridCoord(4, 5), seed, FrontRoomsPoolPlanOptions.Variant(0)).Ready) continue;
            Set(world, "Cache", cache);
            return new GridCoord(4, 5 + Around / 2);
        }
        throw new Exception("no pool route in " + PoolSeeds + " seeds from " + PoolSeed);
    }

    static void OnMap(string where, Func<FrontRoomsMapWorld, GridCoord> make, Func<Cells, bool> enough)
    {
        var root = new GameObject("CAUGHT TV PLACE TEST") { hideFlags = HideFlags.DontSave };
        try
        {
            Check("a player caught " + where + " finds the set of every cell they may stand in", () =>
            {
                var world = root.AddComponent<FrontRoomsMapWorld>();
                var player = new GameObject("player").transform;
                player.SetParent(root.transform, false);
                Set(world, "player", player);
                var mid = make(world);
                var cells = new Cells();
                for (var y = mid.y - Around; y <= mid.y + Around; y++)
                for (var x = mid.x - Around; x <= mid.x + Around; x++)
                {
                    var cell = new GridCoord(x, y);
                    var theme = world.ZoneOf(cell).theme;
                    // Near a corner of the cell as well as anywhere in it: the feet decide.
                    player.position = world.CellCenter(cell) + new Vector3(1.4f, 0f, -1.4f);
                    var want = world.InStation(cell) ? FrontRoomsCaughtTvSet.Station : world.InStartArea(cell) ? FrontRoomsCaughtTvSet.Cart : Outside(theme);
                    if (FrontRoomsCaughtTvPlace.Of(world) != want) throw new Exception(cell + " (" + theme + ") gets " + FrontRoomsCaughtTvPlace.Of(world) + ", not " + want);
                    if (world.InStation(cell)) cells.station++;
                    else if (world.InStartArea(cell)) cells.start++;
                    else if (theme == ZoneTheme.Office) cells.office++;
                    else if (theme == ZoneTheme.Level0) cells.level0++;
                    else cells.pool++;
                }
                Debug.Log("[CaughtTvPlaceTests] cells " + where + ": guard's room " + cells.station + ", start rooms " + cells.start + ", Office " + cells.office
                    + ", Level 0 " + cells.level0 + ", pool " + cells.pool);
                return enough(cells);
            });
        }
        finally { UnityEngine.Object.DestroyImmediate(root); }
    }

    static void Set(FrontRoomsMapWorld world, string member, object value)
    {
        var field = typeof(FrontRoomsMapWorld).GetField(member, Members);
        var property = field == null ? typeof(FrontRoomsMapWorld).GetProperty(member, Members) : null;
        if (field == null && property == null) throw new MissingMemberException("FrontRoomsMapWorld", member);
        if (field != null) field.SetValue(world, value);
        else property.GetSetMethod(true).Invoke(world, new[] { value });
    }

    static void Check(string name, Func<bool> test)
    {
        checks++;
        bool ok;
        try { ok = test(); }
        catch (Exception e) { throw new Exception("[CaughtTvPlaceTests] FAIL: " + name + " (" + e.GetType().Name + ": " + e.Message + ")\n" + e.StackTrace); }
        if (!ok) throw new Exception("[CaughtTvPlaceTests] FAIL: " + name);
        Debug.Log("[CaughtTvPlaceTests] ok: " + name);
    }
}
