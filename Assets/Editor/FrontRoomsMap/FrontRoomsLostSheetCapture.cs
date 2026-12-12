using System;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.Reflection;
using System.Text;
using FrontRooms.Map;
using UnityEditor;
using UnityEditor.SceneManagement;
using UnityEngine;
using UnityEngine.Rendering;

/// <summary>
/// The lost sheet's moved window (v3) captured for review (20_design.md section 10 item 3; Red 2026-12-09, all as recommended; the
/// game visual line's composition of 2026-12-11: WindowFor's size and turn, YOU ARE HERE at least FrontRoomsMapWorld.SheetReaderInset
/// cells in from every edge, the goal on the sheet when it can be, else the longest run of the route and with it the farthest key
/// door; FrontRoomsMapWorld.LostSheetWindow). The shipped seed's floors 2-5 are held as the map tests hold a floor (its station set,
/// the EXIT locked by the floor key, the chunks round the arrival door built in edit mode, the route field ticked once), floor 2
/// first, the later ones only while a case is still missing. Three sheets, each hung through the director (HangAt: the lost sheet's
/// own input, FrontRoomsMapWorld.LostSheetInput; the visual line's FrontRoomsEgressSheet.Hang), drawn to Ready (edit mode runs no
/// Update, so the sheet's own Update is called until its print is uploaded), its print read back from the GPU as a PNG (4096 x 2048
/// RGBA: ForceTier 0, ForceBc1 0 for the run) and listed in lost_sheet_capture.txt: the seed, floor, sheet cell, wall side, the
/// window and the centred one, YOU ARE HERE's insets on the sheet, how the window was chosen (A's rule 1 or 2 on the route without
/// the field's dead end, or the centred window kept where A's would end the route short with no door), the goal, the route's cells,
/// the flag, the key door's edge, and the drawer's own notes (the key door, the route's end, where YOU ARE HERE's label went) and
/// READ text.
/// 1. 01_goal_on_sheet_1912: the 19:12 sheet of lost_sheet_v2 (seed 20261001, floor 2, cell (-44, 208), wall W, along -0.5 m; its
///    goal one cell off the centred window, its red door merged into YOU ARE HERE). Found by the director's own search from (-44, 207)
///    heading east, as at 19:12; when that search now gives another wall, hung there directly (HangAt, the tools' hang, no sight
///    test), and the listing says so. With the window moved its goal must be on the sheet, and the route must reach it or, where
///    no window that keeps YOU ARE HERE SheetReaderInset cells in holds the whole way (rule 2: the real 19:12 route bends east past
///    what that inset allows, proj5 2026-12-11 20:45), end at a key door off the reader's own cell: the 19:12 fault is gone either way.
/// 2. 02_reader_at_inset: a sheet whose YOU ARE HERE sits exactly SheetReaderInset cells from a window edge, the sheet's right edge
///    first (A.12's side for the label), else any edge, so the label must take the other side.
/// 3. 03_key_door_at_reader: a sheet whose key door is still on an edge of the reader's own cell (FrontRoomsMapWorld.KeyDoorAtReader),
///    if the floors searched have one; none is no failure.
/// Cases 2 and 3 are found as the director finds walls in play (FrontRoomsLostSheetDirector.Best from the cells round the door, then
/// round the goal, four headings; failing that, any plain wall of an allowed room), never on the 19:12 wall.
/// Silent (rule 24): the Editor's audio mute is on for the run, and nothing plays in edit mode. No scene on disk is touched: a
/// batch run works in a new unsaved scene, the menu in the open one with DontSave objects; all of it is destroyed after and the
/// render settings the map sets are put back. Needs a GPU (no -nographics). Batch: exit 0 once case 1 holds its goal and case 2 is
/// found and drawn; 1 with the reason (case 1's goal still off the sheet, or its route ending short of it other than at a key door
/// off the reader's own cell, no case 2 on floors 2-5, a print not made,
/// a key door the drawer does not mark).
/// Run: Unity -batchmode -projectPath CLONE -executeMethod FrontRoomsLostSheetCapture.RunBatch -captureOut DIR -logFile LOG
/// (no -nographics; without -captureOut: CLONE/Verification/lost-sheet), or: fr test CLONE FrontRoomsLostSheetCapture --graphics
/// --no-quit. Editor script: ASCII, no tuples.
/// </summary>
public static class FrontRoomsLostSheetCapture
{
    const string Prefix = "[LostSheetCapture] ";
    const string ReportName = "lost_sheet_capture.txt";
    // On whole world periods, far from the open scene and from every map test's world.
    const float Period = 771f;
    const int LastFloor = 5, SearchRadius = 12, GoalRadius = 8, ScanRadius = 20;
    const double ReadySeconds = 120.0;
    static readonly Vector2[] Headings = { new Vector2(1f, 0f), new Vector2(0f, 1f), new Vector2(-1f, 0f), new Vector2(0f, -1f) };
    // The 19:12 sheet (lost_sheet_v2's capture, its 01_key_door): the shipped seed's floor 2, the reader's cell, the wall's side, the
    // frame along it, and the director's search that found it then (from CaseFrom heading CaseHeading).
    const int CaseSeed = 20261001, CaseFloor = 2, CaseDir = 2;
    const float CaseAlong = -.5f;
    static readonly GridCoord CaseCell = new GridCoord(-44, 208), CaseFrom = new GridCoord(-44, 207);
    static readonly Vector2 CaseHeading = new Vector2(1f, 0f);

    [MenuItem("FrontRooms/Map/Capture lost sheet window (v3)")]
    public static void Run()
    {
        if (EditorApplication.isPlayingOrWillChangePlaymode)
        {
            Debug.LogError(Prefix + "leave Play mode first: the capture holds its floor in edit mode.");
            return;
        }
        var why = Capture(OutArgument());
        if (why != null) Debug.LogError(Prefix + "FAIL: " + why);
    }

    public static void RunBatch()
    {
        string why;
        try { why = Capture(OutArgument()); }
        catch (Exception e) { why = e.GetType().Name + ": " + e.Message + "\n" + e.StackTrace; }
        if (why != null) Debug.LogError(Prefix + "FAIL: " + why);
        EditorApplication.Exit(why == null ? 0 : 1);
    }

    // -captureOut DIR, else the project's Verification/lost-sheet (fr test lists what a run writes there).
    static string OutArgument()
    {
        var args = Environment.GetCommandLineArgs();
        for (var i = 0; i < args.Length - 1; i++)
            if (string.Equals(args[i], "-captureOut", StringComparison.OrdinalIgnoreCase)) return Path.GetFullPath(args[i + 1]);
        return Path.Combine(Directory.GetParent(Application.dataPath).FullName, "Verification", "lost-sheet");
    }

    // A floor of the run as the map tests chain it: floor 1 from the profile's station at the validator's door row, each next floor
    // from the last one's EXIT (FrontRoomsMapValidator.ValidateExits, as ChangeFloor does).
    sealed class Floor
    {
        public int floor, floorSeed;
        public CellRect area;
        public GridCoord door;
    }

    static List<Floor> Floors(FrontRoomsLevelProfile profile, List<RoomModuleData> modules, StartGroupTemplate floor1, int runSeed, int last)
    {
        var door = new GridCoord(Mathf.FloorToInt(FrontRooms3DGame.TitleCenterX / MapGrid.CellSize), 6);
        var run = FrontRoomsMapValidator.ValidateExits(profile.Generation(runSeed), last, door, FrontRoomsStartGroup.StripHalfCells, FrontRoomsStartGroup.CanonicalStripRows,
            modules, floor1, out _);
        var list = new List<Floor>();
        for (var f = 2; f <= last && f <= run.floors.Count; f++)
        {
            var prev = run.floors[f - 2].exit;
            if (!prev.found) break;
            var me = run.floors[f - 1];
            list.Add(new Floor { floor = f, floorSeed = me.floorSeed, area = prev.NextStartArea, door = prev.NextDoorCell });
        }
        return list;
    }

    // The floor held as the map tests hold it (their BsWorld): built for capture, the next floor's seed and door, X, the station
    // with its key and the EXIT locked by it, streamed round the arrival door.
    static FrontRoomsMapWorld Hold(List<GameObject> roots, FrontRoomsLevelProfile profile, Floor f, FloorStationTemplate waiting, FloorStationTemplate desk, float period)
    {
        var root = new GameObject("LOST SHEET CAPTURE / floor " + f.floor) { hideFlags = HideFlags.DontSave };
        roots.Add(root);
        root.transform.position = new Vector3(period * ModuleUnits.WorldPeriod, 0f, -27f * ModuleUnits.WorldPeriod);
        var world = root.AddComponent<FrontRoomsMapWorld>();
        world.Profile = profile;
        world.BuildForCapture();
        world.KeyPickupNeedsE = true;
        var eye = world.Player;
        world.NextFloor(f.floorSeed, f.floor, new RectInt(f.area.x, f.area.y, 1, 1), f.door);
        world.ZoneKeysOff = true;
        FrontRoomsExitPlanner.BandFor(f.floor, out var lo, out var hi);
        var exit = FrontRoomsExitPlanner.ChooseExit(world.Cache, f.area, f.door, f.floorSeed, lo, hi);
        world.SetExitArea(exit.exitCell);
        var plan = FrontRoomsFloorStation.Plan(world.Cache, waiting, desk, f.area, f.door, exit);
        if (plan.Ready) world.SetStation(plan, plan.floor.module);
        if (world.FloorKeyRule) world.SetExitLocked(true);
        eye.position = world.CellCenter(f.door) + Vector3.up * .05f;
        world.Begin(eye, false);
        world.StreamForTools(eye.position, 0f);
        Physics.SyncTransforms();
        return world;
    }

    // What the run has found and shot so far, across the floors it holds.
    sealed class CaseState
    {
        public bool oneTried, two, three;
        // case 1's failure (null: its goal on the sheet, the route reaching it or ending at a key door off the reader's cell); the 19:12 spot as hung
        public string one;
        public FrontRoomsLostSheet.Spot oneSpot;
        // a found case 2 or 3 sheet that was not drawn as it must be
        public string twoWhy, threeWhy;
        public readonly List<string> floors = new List<string>();

        public string Result(int lastFloor)
        {
            if (one == null && !oneTried) one = "floor " + CaseFloor + " was never held";
            if (one != null) return "case 1: " + one;
            if (!two) return "case 2: no sheet on floors 2-" + lastFloor + " has YOU ARE HERE exactly " + FrontRoomsMapWorld.SheetReaderInset + " cells from a window edge";
            if (twoWhy != null) return "case 2: " + twoWhy;
            if (threeWhy != null) return "case 3: " + threeWhy;
            return null;
        }
    }

    static string Capture(string outDir)
    {
        if (SystemInfo.graphicsDeviceType == GraphicsDeviceType.Null) return "no graphics device: run without -nographics (the print is read back from the GPU)";
        Directory.CreateDirectory(outDir);
        if (Application.isBatchMode) EditorSceneManager.NewScene(NewSceneSetup.EmptyScene, NewSceneMode.Single);
        var muted = EditorUtility.audioMasterMute;
        var keepTier = FrontRoomsEgressSheet.ForceTier;
        var keepBc1 = FrontRoomsEgressSheet.ForceBc1;
        var ambientMode = RenderSettings.ambientMode;
        var sky = RenderSettings.ambientSkyColor;
        var equator = RenderSettings.ambientEquatorColor;
        var ground = RenderSettings.ambientGroundColor;
        var reflection = RenderSettings.reflectionIntensity;
        var fog = RenderSettings.fog;
        var fogMode = RenderSettings.fogMode;
        var fogColor = RenderSettings.fogColor;
        var fogDensity = RenderSettings.fogDensity;
        var skybox = RenderSettings.skybox;
        var roots = new List<GameObject>();
        var report = new StringBuilder();
        string result = null;
        try
        {
            EditorUtility.audioMasterMute = true;
            FrontRoomsEgressSheet.ForceTier = 0;
            FrontRoomsEgressSheet.ForceBc1 = 0;
            var profile = FrontRoomsLevelProfiles.Resolve();
            var seed = profile.generation.seed;
            var modules = profile.ModuleData();
            var floor1 = StartGroupTemplate.From(profile.StationData(), FrontRoomsMapWorld.KitFootprint, out var refused);
            var waiting = FloorStationTemplate.From(FrontRoomsMainScenePlaytest.StandInFloorStation(ZoneTheme.Level0), FrontRoomsMapWorld.KitFootprint, out _);
            var desk = FloorStationTemplate.From(FrontRoomsMainScenePlaytest.StandInFloorStation(ZoneTheme.Office), FrontRoomsMapWorld.KitFootprint, out _);
            if (floor1 == null || waiting == null || desk == null) return "the profile's station or a stand-in floor station is refused (" + refused + ")";
            var floors = Floors(profile, modules, floor1, seed, LastFloor);
            if (floors.Count == 0) return "seed " + seed + " has no floor 2 (its first EXIT is not found)";
            report.Append("lost sheet capture (v3, the window moved): ").Append(DateTime.Now.ToString("yyyy-MM-dd HH:mm", CultureInfo.InvariantCulture))
                .Append(", the shipped seed ").Append(seed).Append(" (profile ").Append(profile.name).Append("), language ").Append(FrontRoomsWorldText.AppliedCode)
                .Append("; YOU ARE HERE at least ").Append(FrontRoomsMapWorld.SheetReaderInset).Append(" cells in from every edge\n");
            var state = new CaseState();
            if (seed != CaseSeed) state.one = "the 19:12 sheet is the shipped seed " + CaseSeed + "'s; the profile's seed is " + seed;
            var last = floors[0].floor;
            foreach (var f in floors)
            {
                // floor 2 always (case 1, then 2 and 3); a later floor only while case 2 or 3 is still missing
                if (f.floor != CaseFloor && state.two && state.three) break;
                last = f.floor;
                var world = Hold(roots, profile, f, waiting, desk, Period + 2f * (f.floor - 2));
                try { CaptureFloor(world, seed, f, outDir, report, state); }
                finally
                {
                    roots.Remove(world.gameObject);
                    world.Release();
                    UnityEngine.Object.DestroyImmediate(world.gameObject);
                }
            }
            if (!state.three)
                report.Append("03_key_door_at_reader: none found on floors 2-").Append(last).Append(" (the director's search round the door and the goal, then every plain wall within ")
                    .Append(ScanRadius).Append(" cells of the door): no key door left on the reader's own cell there; not a failure\n");
            foreach (var line in state.floors) report.Append(line).Append('\n');
            result = state.Result(last);
            report.Append("result: ").Append(result == null ? "PASS" : "FAIL: " + result).Append('\n');
            File.WriteAllText(Path.Combine(outDir, ReportName), report.ToString());
            Debug.Log(Prefix + (result == null ? "PASS" : "FAIL") + ", written to " + outDir + "\n" + report);
            return result;
        }
        finally
        {
            foreach (var r in roots)
            {
                if (r == null) continue;
                var w = r.GetComponent<FrontRoomsMapWorld>();
                if (w != null) w.Release();
                UnityEngine.Object.DestroyImmediate(r);
            }
            FrontRoomsEgressSheet.ForceTier = keepTier;
            FrontRoomsEgressSheet.ForceBc1 = keepBc1;
            EditorUtility.audioMasterMute = muted;
            RenderSettings.ambientMode = ambientMode;
            RenderSettings.ambientSkyColor = sky;
            RenderSettings.ambientEquatorColor = equator;
            RenderSettings.ambientGroundColor = ground;
            RenderSettings.reflectionIntensity = reflection;
            RenderSettings.fog = fog;
            RenderSettings.fogMode = fogMode;
            RenderSettings.fogColor = fogColor;
            RenderSettings.fogDensity = fogDensity;
            RenderSettings.skybox = skybox;
            DynamicGI.UpdateEnvironment();
        }
    }

    // One held floor: case 1 on the 19:12 floor, then the walls for the cases still missing, each sheet hung, drawn and shot.
    static void CaptureFloor(FrontRoomsMapWorld world, int seed, Floor f, string outDir, StringBuilder report, CaseState state)
    {
        var driver = world.gameObject.AddComponent<FrontRoomsWayCueDriver>();
        FrontRoomsLostSheetDirector director = null;
        try
        {
            driver.Bind(world, null);
            driver.TickForTools(1f / 60f);
            var way = driver.Way;
            director = new FrontRoomsLostSheetDirector(world, () => way, () => f.floor, null)
            {
                Ignore = c => world.Player != null && c.transform.IsChildOf(world.Player),
                Log = what => Debug.Log(Prefix + "SHEET " + what),
            };
            if (f.floor == CaseFloor && seed == CaseSeed && !state.oneTried)
            {
                state.oneTried = true;
                state.one = CaseOne(world, way, director, seed, f, outDir, report, out state.oneSpot);
            }
            if (state.two && state.three) return;
            var finds = new Finds();
            Find(world, way, director, f, state.oneSpot, finds, !state.two, !state.three);
            var two = finds.right.valid ? finds.right : finds.any;
            var parts = new List<string>();
            if (!state.two)
            {
                parts.Add(two.valid ? "case 2 found" + (finds.right.valid ? " (the sheet's right edge)" : " (another edge: none on the right)") : "no case 2");
                if (two.valid)
                {
                    state.two = true;
                    var edge = finds.right.valid ? "the sheet's right edge (A.12's side for the label)" : "a window edge (none on this floor had it on the right)";
                    state.twoWhy = Shoot(world, way, director, seed, f, two, "02_reader_at_inset", "YOU ARE HERE exactly " + FrontRoomsMapWorld.SheetReaderInset + " cells from " + edge
                        + ", so its label takes the other side", finds.right.valid ? finds.rightHow : finds.anyHow, outDir, report, false, out _);
                }
            }
            if (!state.three)
            {
                parts.Add(finds.touch.valid ? "case 3 found" : "no case 3");
                if (finds.touch.valid)
                {
                    state.three = true;
                    state.threeWhy = Shoot(world, way, director, seed, f, finds.touch, "03_key_door_at_reader", "the key door still on an edge of the reader's own cell (no later door on the route "
                        + "while it is on the sheet)", finds.touchHow, outDir, report, true, out _);
                }
            }
            state.floors.Add("floor " + f.floor + " searched: " + string.Join("; ", parts.ToArray()));
        }
        finally
        {
            if (director != null) director.Dispose();
            driver.Unbind();
        }
    }

    // Case 1: the 19:12 sheet. The director's own search from CaseFrom heading east first, as at 19:12; when it gives another wall or
    // none, the sheet is hung there directly (HangAt: the tools' hang, no sight test). Shot either way; null when the sheet as hung
    // has its goal on the sheet with the route reaching it and no key door, else why not.
    static string CaseOne(FrontRoomsMapWorld world, FrontRoomsWayfinding way, FrontRoomsLostSheetDirector director, int seed, Floor f, string outDir, StringBuilder report,
        out FrontRoomsLostSheet.Spot spot)
    {
        spot = new FrontRoomsLostSheet.Spot { cell = CaseCell, dir = CaseDir, along = CaseAlong, from = CaseFrom, into = CaseCell, valid = true };
        director.ResetPrediction();
        var found = director.Best(EyeFrame(world, CaseFrom, CaseHeading));
        string how;
        if (found.SameWall(spot))
        {
            spot = found;
            how = "the director's own search from " + CaseFrom + " heading " + CaseHeading + ", as at 19:12";
        }
        else how = "hung there directly (FrontRoomsLostSheetDirector.HangAt, the tools' hang, no sight test): the director's search from " + CaseFrom + " heading " + CaseHeading
            + " now gives " + (found.valid ? found.ToString() : "no wall (" + director.LastRefusals + ")");
        FrontRoomsEgressSheet.Input input;
        var shot = Shoot(world, way, director, seed, f, spot, "01_goal_on_sheet_1912", "the 19:12 sheet (its key door had merged into YOU ARE HERE), its window moved: "
            + "the goal on the sheet, the route reaching it or a key door off the reader's cell", how, outDir, report, false, out input);
        if (shot != null) return shot;
        if (input.goal == FrontRoomsEgressSheet.GoalKind.None || input.route == null || input.routeCount < 1) return "the sheet at " + spot + " has no goal or no route";
        var end = input.route[input.routeCount - 1];
        if (!FrontRoomsMapWorld.InSheetWindow(input, input.goalCell))
            return "the goal " + input.goalCell + " is still off the sheet (window " + input.min + " " + input.width + " x " + input.height + "; the calm route does not fit any window that keeps "
                + "YOU ARE HERE " + FrontRoomsMapWorld.SheetReaderInset + " cells in, see the listing)";
        // The route reaches the goal where a window that keeps YOU ARE HERE in holds the whole way (rule 1); where none does (rule 2)
        // it must end at a key door off the reader's own cell, so the 19:12 fault (a 2-cell route whose door merged into the mark) is gone.
        if (end == input.goalCell && !input.endsAtKeyDoor) return null;
        if (input.endsAtKeyDoor && !FrontRoomsMapWorld.KeyDoorAtReader(input)) return null;
        return "the route ends at " + end + (input.endsAtKeyDoor ? " (a key door on the reader's own cell)" : "") + ", not at the goal " + input.goalCell;
    }

    static FrontRoomsLostSheetDirector.Frame EyeFrame(FrontRoomsMapWorld world, GridCoord cell, Vector2 h)
    {
        return new FrontRoomsLostSheetDirector.Frame
        {
            now = 0f, stage = 2, walked = 0f, hold = null, player = cell, viewport = null,
            eye = world.CellCenter(cell) + world.transform.up * ModuleUnits.PlayerEye,
            heading = world.transform.TransformDirection(new Vector3(h.x, 0f, h.y)),
        };
    }

    // What the search looks for, the first wall of each kind winning: YOU ARE HERE exactly SheetReaderInset cells from the sheet's
    // right edge (right), or from any edge (any); the key door on an edge of the reader's own cell (touch).
    sealed class Finds
    {
        public FrontRoomsLostSheet.Spot right, any, touch;
        public string rightHow, anyHow, touchHow;
    }

    // The walls: first as the director searches in play (from a player's cell by heading, nearest the door first, then nearest the
    // goal: the first wall whose keep-clear box is empty and whose frame is out of sight); then any plain wall of an allowed room. It
    // stops once every wanted kind is found (case 2 on the sheet's right edge; any edge serves only when none is).
    static void Find(FrontRoomsMapWorld world, FrontRoomsWayfinding way, FrontRoomsLostSheetDirector director, Floor f, FrontRoomsLostSheet.Spot avoid, Finds finds,
        bool wantTwo, bool wantThree)
    {
        Func<bool> done = () => (!wantTwo || finds.right.valid) && (!wantThree || finds.touch.valid);
        Search(world, way, director, f.floor, f.door, SearchRadius, avoid, finds, done);
        GridCoord target;
        if (!done() && way != null && way.TryGetTarget(out target, out _))
            Search(world, way, director, f.floor, target, GoalRadius, avoid, finds, done);
        if (done()) return;
        var cells = new FrontRoomsMapWorld.SheetCells(world, way);
        for (var y = f.door.y - ScanRadius; y <= f.door.y + ScanRadius && !done(); y++)
            for (var x = f.door.x - ScanRadius; x <= f.door.x + ScanRadius && !done(); x++)
            {
                var c = new GridCoord(x, y);
                if (!world.IsBuilt(c) || cells.Excluded(c) != null) continue;
                for (var k = 0; k < 4 && !done(); k++)
                {
                    if (world.SheetEdge(c, FrontRoomsLostSheet.Step(c, k)) != EdgeKind.Wall) continue;
                    var spot = new FrontRoomsLostSheet.Spot { cell = c, dir = k, along = 0f, from = c, into = c, valid = true };
                    Classify(world, way, f.floor, spot, "a plain wall of an allowed room (the director's search found none)", avoid, finds);
                }
            }
    }

    // The director's own search (Best) from every built cell within radius of a centre, nearest first, four headings each.
    static void Search(FrontRoomsMapWorld world, FrontRoomsWayfinding way, FrontRoomsLostSheetDirector director, int floor, GridCoord centre, int radius,
        FrontRoomsLostSheet.Spot avoid, Finds finds, Func<bool> done)
    {
        for (var r = 0; r <= radius && !done(); r++)
            foreach (var cell in Ring(centre, r))
            {
                if (!world.IsBuilt(cell)) continue;
                foreach (var h in Headings)
                {
                    director.ResetPrediction();
                    var spot = director.Best(EyeFrame(world, cell, h));
                    if (spot.valid) Classify(world, way, floor, spot, "the director's own search from " + cell + " heading " + h, avoid, finds);
                }
                if (done()) break;
            }
    }

    // The cells at Chebyshev distance r from c (c itself for 0).
    static IEnumerable<GridCoord> Ring(GridCoord c, int r)
    {
        if (r == 0) { yield return c; yield break; }
        for (var x = -r; x <= r; x++)
        {
            yield return new GridCoord(c.x + x, c.y - r);
            yield return new GridCoord(c.x + x, c.y + r);
        }
        for (var y = -r + 1; y <= r - 1; y++)
        {
            yield return new GridCoord(c.x - r, c.y + y);
            yield return new GridCoord(c.x + r, c.y + y);
        }
    }

    // A wall by its lost sheet's input (never the 19:12 wall, whatever its frame's place along it; only where the wall's chunk stands,
    // so the director's HangAt has its root to hang under).
    static void Classify(FrontRoomsMapWorld world, FrontRoomsWayfinding way, int floor, FrontRoomsLostSheet.Spot spot, string how, FrontRoomsLostSheet.Spot avoid, Finds finds)
    {
        if (avoid.valid && spot.cell == avoid.cell && spot.dir == avoid.dir) return;
        if (world.ChunkRoot(FrontRoomsMapWorld.WallOwnerChunk(spot.cell, FrontRoomsLostSheet.Step(spot.cell, spot.dir))) == null) return;
        var input = world.LostSheetInput(spot.cell, spot.dir, spot.along, way, floor);
        if (input.goal == FrontRoomsEgressSheet.GoalKind.None || input.route == null || input.routeCount < 1) return;
        int up, right, down, left;
        Insets(input, out up, out right, out down, out left);
        var inset = FrontRoomsMapWorld.SheetReaderInset;
        if (!finds.right.valid && right == inset)
        {
            finds.right = spot;
            finds.rightHow = how;
        }
        if (!finds.any.valid && Mathf.Min(Mathf.Min(up, right), Mathf.Min(down, left)) == inset)
        {
            finds.any = spot;
            finds.anyHow = how;
        }
        if (!finds.touch.valid && FrontRoomsMapWorld.KeyDoorAtReader(input))
        {
            finds.touch = spot;
            finds.touchHow = how;
        }
    }

    // YOU ARE HERE's insets: whole cells between the reader's cell and each edge of the window, in the sheet's terms (up = the
    // reader's forward, the wall's side; right = the reader's right, as the drawer turns the plan).
    static void Insets(FrontRoomsEgressSheet.Input input, out int up, out int right, out int down, out int left)
    {
        var east = input.min.x + input.width - 1 - input.sheetCell.x;
        var west = input.sheetCell.x - input.min.x;
        var north = input.min.y + input.height - 1 - input.sheetCell.y;
        var south = input.sheetCell.y - input.min.y;
        switch (((input.wallDir % 4) + 4) % 4)
        {
            case 0: up = east; right = south; down = west; left = north; break;
            case 1: up = north; right = east; down = south; left = west; break;
            case 2: up = west; right = north; down = east; left = south; break;
            default: up = south; right = west; down = north; left = east; break;
        }
    }

    // The calm route from the reader's cell past any window, as LostSheetWindow walks it (the field's own steps to the goal, RouteMax
    // cells, or as far as the field leads, up to its last cell with a route of its own or the goal: the field's dead end left out).
    // reaches: it ends at the goal.
    static List<GridCoord> FullRoute(FrontRoomsWayfinding way, GridCoord from, out bool reaches)
    {
        var path = new List<GridCoord> { from };
        reaches = false;
        GridCoord target;
        if (way == null || !way.TryGetTarget(out target, out _)) return path;
        var at = from;
        while (path.Count < FrontRoomsLostSheet.RouteMax && at != target && way.Route(at, out var d))
        {
            var next = FrontRoomsLostSheet.Step(at, d);
            if (next != target && !way.Route(next, out _)) break;
            at = next;
            path.Add(at);
        }
        reaches = at == target;
        return path;
    }

    // Hang one sheet through the director, draw it to Ready, write its print and its lines; the sheet goes after. Null when shot.
    // keyDoor: the drawer must have marked the door (its notes), else the capture fails. hung: the input the director hung it with.
    static string Shoot(FrontRoomsMapWorld world, FrontRoomsWayfinding way, FrontRoomsLostSheetDirector director, int seed, Floor f, FrontRoomsLostSheet.Spot spot, string name,
        string what, string how, string outDir, StringBuilder report, bool keyDoor, out FrontRoomsEgressSheet.Input hung)
    {
        hung = default(FrontRoomsEgressSheet.Input);
        director.Forget();
        var s = director.HangAt(spot, 0f);
        if (s == null) return name + ": the director hung nothing (" + director.LastRefusals + ")";
        hung = s.input;
        try
        {
            var sheet = FrontRoomsEgressSheet.Of(s.root);
            if (sheet == null) return name + ": no FrontRoomsEgressSheet on the hung root";
            var wait = WaitReady(sheet);
            if (wait != null) return name + ": " + wait;
            var png = name + ".png";
            File.WriteAllBytes(Path.Combine(outDir, png), ReadBack(sheet.Print));
            var notes = Notes(sheet.Log);
            Describe(report, way, seed, f, s, sheet, name, what, how, png, notes);
            if (keyDoor && (notes.IndexOf("key door: the edge", StringComparison.Ordinal) < 0 || notes.IndexOf("key door asked", StringComparison.Ordinal) >= 0))
                return name + ": the drawer did not mark the key door: " + notes;
            return null;
        }
        finally
        {
            // Edit mode runs no OnDestroy: what the sheet made goes here (its READ entry, its print and glow), then its root.
            var made = FrontRoomsEgressSheet.Of(s.root);
            if (made != null)
            {
                if (!string.IsNullOrEmpty(made.TranscriptId)) FrontRoomsInspectCatalog.SetTranscript(made.TranscriptId, null);
                if (made.Print != null) UnityEngine.Object.DestroyImmediate(made.Print);
                if (made.GlowMask != null) UnityEngine.Object.DestroyImmediate(made.GlowMask);
            }
            director.Forget();
        }
    }

    // Edit mode runs no Update: the sheet's own is called until its print is uploaded (its worker draws meanwhile).
    static string WaitReady(FrontRoomsEgressSheet sheet)
    {
        const BindingFlags Hidden = BindingFlags.NonPublic | BindingFlags.Instance;
        var update = typeof(FrontRoomsEgressSheet).GetMethod("Update", Hidden);
        var cancelled = typeof(FrontRoomsEgressSheet).GetField("cancelled", Hidden);
        if (update == null) return "FrontRoomsEgressSheet has no Update to run in edit mode";
        var watch = System.Diagnostics.Stopwatch.StartNew();
        while (!sheet.Ready)
        {
            if (cancelled != null && (bool)cancelled.GetValue(sheet)) return "its drawing failed (the [Placard] warning says why)";
            if (watch.Elapsed.TotalSeconds > ReadySeconds) return "its print was not Ready after " + ReadySeconds.ToString("0", CultureInfo.InvariantCulture) + " s";
            update.Invoke(sheet, null);
            if (!sheet.Ready) System.Threading.Thread.Sleep(20);
        }
        return null;
    }

    // The print as uploaded, through the GPU (it keeps no CPU copy): sRGB in, sRGB out, so the PNG holds the print's own bytes.
    static byte[] ReadBack(Texture2D print)
    {
        var rt = RenderTexture.GetTemporary(print.width, print.height, 0, RenderTextureFormat.ARGB32, RenderTextureReadWrite.sRGB);
        var keep = RenderTexture.active;
        var copy = new Texture2D(print.width, print.height, TextureFormat.RGBA32, false, false);
        try
        {
            Graphics.Blit(print, rt);
            RenderTexture.active = rt;
            copy.ReadPixels(new Rect(0, 0, print.width, print.height), 0, 0, false);
            copy.Apply(false, false);
            return copy.EncodeToPNG();
        }
        finally
        {
            RenderTexture.active = keep;
            RenderTexture.ReleaseTemporary(rt);
            UnityEngine.Object.DestroyImmediate(copy);
        }
    }

    // The drawer's own notes on the key door, the route's end and YOU ARE HERE's label (where it went from its mark), on one line.
    static string Notes(string log)
    {
        var lines = new List<string>();
        if (log != null)
            foreach (var line in log.Split('\n'))
                if (line.StartsWith("key door", StringComparison.Ordinal) || line.StartsWith("route:", StringComparison.Ordinal)
                    || line.StartsWith("label YOU ARE HERE", StringComparison.Ordinal)) lines.Add(line.Trim());
        return lines.Count > 0 ? string.Join(" | ", lines.ToArray()) : "(none)";
    }

    static void Describe(StringBuilder report, FrontRoomsWayfinding way, int seed, Floor f, FrontRoomsLostSheetDirector.Sheet s, FrontRoomsEgressSheet sheet, string name, string what,
        string how, string png, string notes)
    {
        var input = s.input;
        var inv = CultureInfo.InvariantCulture;
        var centred = FrontRoomsEgressSheet.WindowFor(input.sheetCell, input.wallDir);
        int up, right, down, left;
        Insets(input, out up, out right, out down, out left);
        bool reaches;
        var full = FullRoute(way, input.sheetCell, out reaches);
        var held = 0;
        while (held < full.Count && FrontRoomsMapWorld.InSheetWindow(input, full[held])) held++;
        // A's window; another one hung means LostSheetInput kept the centred window (A's would end the route short with no door)
        var moved = FrontRoomsMapWorld.LostSheetWindow(input.sheetCell, input.wallDir, way);
        var kept = moved.xMin != input.min.x || moved.yMin != input.min.y;
        report.Append(name).Append(": ").Append(what).Append('\n');
        report.Append("  found by: ").Append(how).Append('\n');
        report.Append("  seed ").Append(seed).Append(", floor ").Append(f.floor).Append(" (").Append(FrontRooms3DGame.FloorLabel(f.floor)).Append("), sheet A-").Append(sheet.Sheet)
            .Append(", hung as #").Append(s.number).Append('\n');
        report.Append("  sheet cell ").Append(input.sheetCell).Append(", wall side ").Append("ENWS"[input.wallDir]).Append(" (").Append(input.wallDir).Append("), along ")
            .Append(input.along.ToString("0.0", inv)).Append(" m; window ").Append(input.min).Append(' ').Append(input.width).Append(" x ").Append(input.height)
            .Append(" (the centred one ").Append(new GridCoord(centred.xMin, centred.yMin)).Append(", moved by ").Append(input.min.x - centred.xMin).Append(", ")
            .Append(input.min.y - centred.yMin).Append(" cells)\n");
        report.Append("  YOU ARE HERE ").Append(up).Append(" / ").Append(right).Append(" / ").Append(down).Append(" / ").Append(left)
            .Append(" cells in from the sheet's top / right / bottom / left edges (at least ").Append(FrontRoomsMapWorld.SheetReaderInset).Append(")\n");
        report.Append("  window chosen by: ").Append(kept
                ? "the centred window kept: A's window at " + new GridCoord(moved.xMin, moved.yMin) + " would end the route short of its edge with no door (the field's dead end on the sheet)"
                : reaches && held == full.Count ? "rule 1, the whole route to the goal held" : "rule 2, the longest leading run")
            .Append("; the calm route from the reader ").Append(full.Count).Append(" cells").Append(reaches ? " to the goal" : " (short of the goal, the field's dead end left out)")
            .Append(", the first ").Append(held).Append(" on the sheet\n");
        report.Append("  goal ").Append(input.goal).Append(" at ").Append(input.goalCell).Append(", on the sheet: ").Append(FrontRoomsMapWorld.InSheetWindow(input, input.goalCell) ? "yes" : "no")
            .Append("; EXIT ").Append(input.exitCell).Append(input.exitLocked ? " (locked)" : "").Append('\n');
        report.Append("  route ").Append(input.routeCount).Append(" cells:");
        for (var i = 0; i < input.routeCount; i++) report.Append(' ').Append(input.route[i]);
        report.Append('\n');
        report.Append("  endsAtKeyDoor: ").Append(input.endsAtKeyDoor ? "true" : "false").Append('\n');
        if (input.endsAtKeyDoor && input.routeCount >= 2)
        {
            var a = input.route[input.routeCount - 2];
            var b = input.route[input.routeCount - 1];
            report.Append("  key door edge: ").Append(a).Append(" to ").Append(b).Append(" (the ").Append(a.y == b.y ? "east" : "north").Append(" edge of ")
                .Append(new GridCoord(Mathf.Min(a.x, b.x), Mathf.Min(a.y, b.y))).Append("; the cell beyond ").Append(FrontRoomsMapWorld.InSheetWindow(input, b) ? "inside" : "outside")
                .Append(" the window; on the reader's own cell: ").Append(FrontRoomsMapWorld.KeyDoorAtReader(input) ? "yes" : "no").Append(")\n");
        }
        else report.Append("  key door edge: none\n");
        report.Append("  print: ").Append(sheet.PrintMode).Append(", ").Append(png).Append('\n');
        report.Append("  the drawer: ").Append(notes).Append('\n');
        if (sheet.Transcript != null)
            foreach (var line in sheet.Transcript)
                if (line != null) report.Append("  READ: ").Append(line.Replace("\u0001", "").Replace("\u0002", "")).Append('\n');
    }
}
