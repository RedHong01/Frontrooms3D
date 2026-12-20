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
using UnityEngine.Rendering.Universal;

/// <summary>
/// Ultrawide mockups for the desktop ASPECT RATIO setting (16:9, 16:10, 21:9, 32:9; the settings line, 2026-12-11): REAL renders
/// of the game view, for Red to choose how the game draws on a wide screen. On the desktop the game camera keeps a fixed vertical
/// field (FrontRoomsCameraRig.BaseFov, 76; ApplyAspectFov draws it as authored), so its horizontal field grows with the screen.
/// Every option of a viewpoint is drawn by the game camera itself (its URP renderer, post stack and volumes), from the same eye
/// and look, in one Editor tick (no game frame between them: the lamps, doors and fog are the same in all), all 1080 px tall:
///   R1  16:9 reference    1920 x 1080, vertical 76 (about 108.5 deg across);
///   R2  21:9 Hor+         2560 x 1080, vertical 76 (about 123.3 deg across);
///   A   32:9 pillarbox    3840 x 1080: R2's own pixels in the middle, 640 px black bars each side;
///   B   32:9 Hor+         3840 x 1080, vertical 76 (rectilinear, about 140.4 deg across);
///   C   32:9 Vert-        3840 x 1080 with R2's horizontal field: vertical 2 atan(tan(38) x (2560/1080) / (3840/1080)), about 55.0;
///   D   32:9 Hor+ Panini  3840 x 1080, vertical 76, through URP's Panini Projection (distance 1, crop to fit 1, or
///       -capturePaniniDistance / -capturePaniniCrop), from a global volume of this tool's own (a profile made in memory,
///       priority 1000, on a layer the camera reads volumes from) switched on for D's renders only. D is written only when its
///       picture differs from B's by more than the render noise (block means, against a second render of B); else the listing
///       says why and D is skipped.
///
/// The in-game view: Play on the game scene as FrontRoomsMainScenePlaytest opens it. With a seed (-captureSeed N; by default
/// 20261001, the shipped generation seed) the autopilot's session keys carry it, and that is all they do here: in the first tick
/// of Play the autopilot's walk, frames, report and done file are held off through its own switches (autoFinished,
/// autoDoorActive), which also keep the focus-loss pause off in batch mode. -captureSeed 0 plays the run's own random seed with
/// no autopilot at all. This tool presses the title's start once the prompt is ready (RequestTitleStart, the autopilot's Space;
/// after 300 s it presses anyway, as the Editor allows) and, in map play, puts the player where it wants them as the autopilot's
/// tools place a body (the CharacterController off, moved, on; yaw and pitch; the rig's layers reset), held there every tick, the
/// Relay held (HeldForTools; floor 1's reception gate keeps its first send away anyway). The way out of the stream rooms: a body
/// put down past the start door pushes no body door, so with the body 4 m or more past it the game is told the door opened
/// (startDoorOpened, what the push sets) and does the rest itself, as after a walk in: the start groups' lamps and the station
/// TV's light come up, the door shuts and locks behind, the stream rooms' lamps fade and go. Every runtime system runs:
/// streaming and furnishing, the lamps and their flicker, wall rows and room tone, air and fog, the station's set, the post
/// stack. For each render the camera takes the eye's own pose (FrontRoomsCameraRig.BaseEye, no shot or shake layer), a target of
/// the option's size with the pipeline's MSAA, aspect w / h and the option's vertical field; target, field, rect, aspect
/// (ResetAspect) and pose are put back after the viewpoint.
///
/// Viewpoints, chosen from the run's own map once it is built round the player (built chunks only), shot in this order:
///   c_station  the floor-1 reception (the station room) from 1.35 m inside the start door, looking at the station TV; the body
///              first steps 5 m in, so the start door shuts behind it as on a walk in. Without a station: c_doorway, an arch with
///              the longest open run beyond it.
///   a_level0   the longest straight run of open Level 0 cells (the eye's back to a wall, 4 to 16 cells) with lit ceiling lamps
///              along it, walls beside it and a Standard ceiling preferred, near the player (3 cells and one lamp when none is
///              found); a level look (pitch 0).
///   b_office   the cell and heading (eight headings) of an Office zone that see the most pieces of its office dressing within 62
///              deg of the axis, at least 6 m clear ahead; b_furniture when no Office zone has one (furniture piles, module
///              props); pitch 3 deg down.
/// Each is held until the map has settled (every chunk round the player built and furnished, the station's props in), no camera
/// shot runs, and 2.5 s of game time (30 frames at least) have passed; 45 s of game time at most, then it is shot anyway and the
/// listing says so. Level 0 and Office views are checked again after the move and planned once more if the map changed there.
///
/// Out (-captureOut DIR, else PROJECT/Verification/aspect-mockup/<time>): <viewpoint>_<option>.png and aspect_mockup_listing.txt
/// (seed, floor, cell, eye, yaw and pitch, each option's size and fields, the Panini settings and test, the settle, notes). The HUD
/// is not in the pictures (a Screen Space Overlay canvas never enters a camera target). Silent (rule 24): the Editor's audio mute
/// and the game's own silence hold (FrontRoomsCurtainSilence) for the whole run; the mute is put back after. Nothing is saved: no
/// scene or asset is written, the events CSV goes to PROJECT/Temp with its session number set (no PlayerPrefs for it), and the
/// volume, its profile and every target are destroyed (the game's own run log writes its folder as in every Play). Bounded:
/// -captureTimeout S (2400 by default). In batch mode it quits by itself: 0 when at least two viewpoints have R1, R2, A, B and C
/// written (D optional), else 1 with the reason.
/// Run: the menu FrontRooms/Map/Capture ultrawide aspect mockups, or a batch Editor WITH graphics (no -nographics, no -quit):
///   Unity -batchmode -projectPath CLONE -executeMethod FrontRoomsAspectMockupCapture.RunBatch -captureOut DIR -logFile LOG
/// or fr test CLONE FrontRoomsAspectMockupCapture --graphics --no-quit. With a seed, the autopilot's start clears and makes
/// CLONE/Verification/main-autopilot as every playtest does (nothing is written there afterwards). Editor script: ASCII, no tuples.
/// </summary>
[InitializeOnLoad]
public static class FrontRoomsAspectMockupCapture
{
    const string ScenePath = "Assets/Scenes/FrontRooms3D.unity";
    const string Prefix = "[AspectMockup] ";
    const string ActiveKey = "FrontRooms.AspectMockup.Active";
    const string OutKey = "FrontRooms.AspectMockup.Out";
    const string DeadlineKey = "FrontRooms.AspectMockup.Deadline";
    const string PlayedKey = "FrontRooms.AspectMockup.Played";
    const string VerdictKey = "FrontRooms.AspectMockup.Verdict";
    const string MutedKey = "FrontRooms.AspectMockup.WasMuted";
    const string SeedKey = "FrontRooms.AspectMockup.Seed";
    const string PaniniDistanceKey = "FrontRooms.AspectMockup.PaniniDistance";
    const string PaniniCropKey = "FrontRooms.AspectMockup.PaniniCrop";
    const string ListingName = "aspect_mockup_listing.txt";
    // What this tool makes, by name, so whatever a run cut short leaves behind is swept (Sweep).
    const string TargetName = "AspectMockup capture", VolumeName = "AspectMockup Panini volume", ProfileName = "AspectMockup Panini profile";
    const string PostVolumeName = "Post / FrontRooms film look";
    const int DefaultSeed = 20261001;
    const float DefaultTimeout = 2400f, DefaultPaniniDistance = 1f, DefaultPaniniCrop = 1f;
    // The desktop camera's authored vertical field (FrontRooms3DGame.CreateCamera and the scene's camera): only checked against.
    const float AuthoredFov = 76f;
    const int Tall = 1080, WideR1 = 1920, WideR2 = 2560, WideUltra = 3840;
    // Renders per option: the first meets the new target size, the last is read back.
    const int Renders = 3;
    // Waits: real seconds for the game object and the title's prompt; game seconds for map play, the first step in, a settle.
    const double BootWait = 180d, PromptWait = 300d;
    const float MapWait = 45f, PreWait = 10f, SettleSeconds = 2.5f, SettleWait = 45f;
    const int SettleFrames = 30, MaxPutBack = 3;
    // The look: level down the Level 0 rooms (verticals stay vertical), a few degrees down in the rooms.
    const float LevelPitch = 0f, RoomPitch = 3f;
    // The viewpoint search, in cells of MapGrid.CellSize.
    const int MinRun = 4, MaxRun = 16, MaxScoredRun = 14, KeepApart = 3, MinFurniture = 3;
    const float BackOffset = .9f, StationPreDepth = 5f, MinDepth = 6f, MaxDepth = 30f, FurnitureCone = 62f, FurnitureReach = 16f;
    const float PaniniMinDifference = .006f, PaniniNoiseFactor = 4f, FloorBand = .35f;
    static readonly float[] StationDepths = { 1.35f, 1.6f, 1.9f, 1.1f, 2.3f };
    static readonly float[] AlongTries = { 0f, .3f, .6f, .9f };
    static readonly float[] SideTries = { 0f, -.35f, .35f };
    static readonly GridCoord[] Dirs = { new GridCoord(0, 1), new GridCoord(1, 0), new GridCoord(0, -1), new GridCoord(-1, 0) };
    static readonly string[] OptionOrder = { "R1", "R2", "A", "B", "C", "D" };
    const BindingFlags Members = BindingFlags.NonPublic | BindingFlags.Public | BindingFlags.Instance;

    // One way of drawing the view.
    sealed class Option
    {
        public readonly string Id, Name;
        public readonly int Width;
        public readonly float Vertical;
        public readonly bool Panini;

        public Option(string id, string name, int width, float vertical, bool panini)
        {
            Id = id;
            Name = name;
            Width = width;
            Vertical = vertical;
            Panini = panini;
        }
    }

    // A viewpoint: where the body stands and looks, why, and what its shoot wrote.
    sealed class View
    {
        public int Step;
        public string Id, Kind, Why;
        public GridCoord Cell, Dir;
        public Vector3 Feet, PreFeet, Eye;
        public bool HasPre;
        public float Yaw, Pitch;
        public int Run;
        public float Depth;
        public float SettleGame, EyeOffset, EyeTurn, PaniniDifference = -1f, PaniniNoise = -1f, PaniniStack = -1f;
        public int SettleFrameCount, Chunks;
        public bool Settled, RelayOut, PaniniDrew;
        public readonly List<string> Written = new List<string>();
        public readonly Dictionary<string, string> Rows = new Dictionary<string, string>();
        public readonly List<string> Notes = new List<string>();

        public bool Complete => Written.Contains("R1") && Written.Contains("R2") && Written.Contains("A") && Written.Contains("B") && Written.Contains("C");
    }

    // A piece of furniture as the Office view counts it: its bounds' centre.
    sealed class Item
    {
        public Vector3 Centre;
        public bool Office;
    }

    const int StageBoot = 0, StageTitle = 1, StageMap = 2, StagePre = 3, StageSettle = 4, StageDone = 5;
    static readonly string[] StageNames = { "boot", "title", "map play", "first step in", "settle", "done" };

    // The run's state inside Play (entering Play reloads the domain, so it starts fresh there; Run resets it too).
    static FrontRooms3DGame game;
    static FrontRoomsMapWorld map;
    static FrontRoomsCameraRig rig;
    static FrontRoomsMapHunter relay;
    static Camera cam;
    static Transform playerRoot;
    static CharacterController playerBody;
    static int stage, planStep, putBacks, replans, teleportFrame;
    static double stageAt, titleAt;
    static float teleportAt, preAt, paniniDistance = DefaultPaniniDistance, paniniCrop = DefaultPaniniCrop;
    static bool autopilotHeld, spaceEarly, headerDone, startLeft, doorTold;
    static View current;
    static readonly List<View> views = new List<View>();
    static readonly List<string> header = new List<string>();
    static readonly List<string> skipped = new List<string>();
    static readonly List<string> runNotes = new List<string>();
    static readonly List<GridCoord> refused = new List<GridCoord>();
    static readonly Dictionary<GridCoord, ZoneInfo> zones = new Dictionary<GridCoord, ZoneInfo>();
    static GameObject paniniHolder;
    static Volume paniniVolume;
    static VolumeProfile paniniProfile;
    static PaniniProjection paniniComponent;
    static string paniniWhy;
    static readonly object silenceOwner = new object();
    static readonly RaycastHit[] rayHits = new RaycastHit[32];
    static readonly Collider[] overlaps = new Collider[16];

    // Entering and leaving Play reload the domain; this re-attaches the watcher while a capture runs.
    static FrontRoomsAspectMockupCapture()
    {
        if (!SessionState.GetBool(ActiveKey, false)) return;
        EditorApplication.update -= Watch;
        EditorApplication.update += Watch;
    }

    [MenuItem("FrontRooms/Map/Capture ultrawide aspect mockups")]
    public static void Run()
    {
        if (EditorApplication.isPlayingOrWillChangePlaymode)
        {
            Debug.LogError(Prefix + "leave Play mode first: the capture enters Play itself.");
            if (Application.isBatchMode) EditorApplication.Exit(1);
            return;
        }
        if (!Application.isBatchMode && !EditorSceneManager.SaveCurrentModifiedScenesIfUserWantsTo()) return;
        var outDir = OutArgument();
        Directory.CreateDirectory(outDir);
        EditorSceneManager.OpenScene(ScenePath, OpenSceneMode.Single);
        ResetRun();
        var seed = SeedArgument();
        SessionState.SetBool(ActiveKey, true);
        SessionState.SetString(OutKey, outDir);
        SessionState.SetFloat(DeadlineKey, (float)EditorApplication.timeSinceStartup + TimeoutArgument());
        SessionState.EraseBool(PlayedKey);
        SessionState.EraseString(VerdictKey);
        SessionState.SetInt(SeedKey, seed);
        SessionState.SetFloat(PaniniDistanceKey, FloatArgument("-capturePaniniDistance", DefaultPaniniDistance, 0f, 1f));
        SessionState.SetFloat(PaniniCropKey, FloatArgument("-capturePaniniCrop", DefaultPaniniCrop, 0f, 1f));
        // Rule 24: Unity's audio mute for the run (FMOD's RuntimeManager mutes its master bus with it); put back in Finish.
        SessionState.SetBool(MutedKey, EditorUtility.audioMasterMute);
        EditorUtility.audioMasterMute = true;
        // The seed rides the autopilot's own session keys (the game reads them at Awake); its walk is held off in Play (Begin).
        if (seed != 0)
        {
            SessionState.SetBool(FrontRooms3DGame.AutopilotKey, true);
            SessionState.SetInt(FrontRooms3DGame.AutopilotSeedKey, seed);
        }
        else
        {
            SessionState.EraseBool(FrontRooms3DGame.AutopilotKey);
            SessionState.EraseInt(FrontRooms3DGame.AutopilotSeedKey);
        }
        Debug.Log(Prefix + "capturing to " + outDir + " (seed " + (seed != 0 ? seed.ToString(CultureInfo.InvariantCulture) : "the run's own") + ")");
        EditorApplication.update -= Watch;
        EditorApplication.update += Watch;
        EditorApplication.EnterPlaymode();
    }

    public static void RunBatch() => Run();

    static void ResetRun()
    {
        game = null;
        map = null;
        rig = null;
        relay = null;
        cam = null;
        playerRoot = null;
        playerBody = null;
        stage = StageBoot;
        stageAt = 0d;
        titleAt = 0d;
        planStep = putBacks = replans = teleportFrame = 0;
        teleportAt = preAt = 0f;
        autopilotHeld = spaceEarly = headerDone = startLeft = doorTold = false;
        current = null;
        views.Clear();
        header.Clear();
        skipped.Clear();
        runNotes.Clear();
        refused.Clear();
        zones.Clear();
        paniniHolder = null;
        paniniVolume = null;
        paniniProfile = null;
        paniniComponent = null;
        paniniWhy = null;
    }

    static string OutDir => SessionState.GetString(OutKey, Path.Combine(Directory.GetParent(Application.dataPath).FullName, "Verification", "aspect-mockup"));

    // -captureOut DIR, else the project's Verification/aspect-mockup/<time> (fr test lists what a run writes under Verification).
    static string OutArgument()
    {
        var args = Environment.GetCommandLineArgs();
        for (var i = 0; i < args.Length - 1; i++)
            if (string.Equals(args[i], "-captureOut", StringComparison.OrdinalIgnoreCase)) return Path.GetFullPath(args[i + 1]);
        return Path.Combine(Directory.GetParent(Application.dataPath).FullName, "Verification", "aspect-mockup",
            DateTime.Now.ToString("yyyyMMdd_HHmmss", CultureInfo.InvariantCulture));
    }

    // -captureSeed N (an int; 0 plays the run's own random seed with no autopilot), else DefaultSeed.
    static int SeedArgument()
    {
        var args = Environment.GetCommandLineArgs();
        for (var i = 0; i < args.Length - 1; i++)
            if (string.Equals(args[i], "-captureSeed", StringComparison.OrdinalIgnoreCase)
                && int.TryParse(args[i + 1], NumberStyles.Integer, CultureInfo.InvariantCulture, out var seed)) return seed;
        return DefaultSeed;
    }

    // -captureTimeout S (a positive number of seconds), else DefaultTimeout.
    static float TimeoutArgument()
    {
        var seconds = FloatArgument("-captureTimeout", DefaultTimeout, 1f, 86400f);
        return seconds > 0f ? seconds : DefaultTimeout;
    }

    static float FloatArgument(string flag, float fallback, float min, float max)
    {
        var args = Environment.GetCommandLineArgs();
        for (var i = 0; i < args.Length - 1; i++)
            if (string.Equals(args[i], flag, StringComparison.OrdinalIgnoreCase)
                && float.TryParse(args[i + 1], NumberStyles.Float, CultureInfo.InvariantCulture, out var value)) return Mathf.Clamp(value, min, max);
        return fallback;
    }

    static void Watch()
    {
        try
        {
            Tick();
        }
        catch (Exception e)
        {
            Fail(e.GetType().Name + ": " + e.Message + "\n" + e.StackTrace);
        }
    }

    static void Tick()
    {
        var late = EditorApplication.timeSinceStartup > SessionState.GetFloat(DeadlineKey, float.MaxValue);
        if (EditorApplication.isPlaying)
        {
            SessionState.SetBool(PlayedKey, true);
            if (stage == StageDone) return;
            if (late)
            {
                Fail("timed out in the " + StageNames[stage] + " stage (the -captureTimeout deadline)");
                return;
            }
            Play();
            return;
        }
        if (EditorApplication.isPlayingOrWillChangePlaymode) return;
        if (!SessionState.GetBool(PlayedKey, false))
        {
            if (late) Finish("FAIL: Play mode never started");
            return;
        }
        Finish(SessionState.GetString(VerdictKey, "FAIL: Play mode was left before the capture finished"));
    }

    // ---------- inside Play mode ----------

    static void Play()
    {
        // Rule 24: the game's own silence hold (FMOD's master bus at 0 once it is up, Unity's listener paused), every tick.
        FrontRoomsCurtainSilence.Set(silenceOwner, 1f);
        if (stageAt <= 0d) Next(StageBoot);
        if (game == null)
        {
            game = UnityEngine.Object.FindAnyObjectByType<FrontRooms3DGame>();
            if (game == null)
            {
                if (Since() > BootWait) Fail("no FrontRooms3DGame in " + ScenePath + " after " + BootWait + " s");
                return;
            }
            Begin();
            if (stage != StageDone) Next(StageTitle);
            return;
        }
        if (stage == StageTitle) TitleStep();
        else if (stage == StageMap) MapStep();
        else if (stage == StagePre) PreStep();
        else if (stage == StageSettle) SettleStep();
    }

    static void Next(int s)
    {
        stage = s;
        stageAt = EditorApplication.timeSinceStartup;
        if (s == StageTitle) titleAt = stageAt;
    }

    static double Since() => EditorApplication.timeSinceStartup - stageAt;

    static void Begin()
    {
        if (FrontRoomsHandheld.Active)
        {
            Fail("the handheld layer is on (the touch preview or a forced device): these mockups are the desktop's");
            return;
        }
        paniniDistance = SessionState.GetFloat(PaniniDistanceKey, DefaultPaniniDistance);
        paniniCrop = SessionState.GetFloat(PaniniCropKey, DefaultPaniniCrop);
        // The events CSV's session number set here, so the run never reads or writes PlayerPrefs for it; the CSV goes to the
        // project's Temp folder, never the player's data folder (as FrontRoomsCaughtCardCapture keeps it).
        var session = typeof(FrontRooms3DGame).GetField("eventsSession", BindingFlags.NonPublic | BindingFlags.Static);
        if (session != null && (int)session.GetValue(null) <= 0) session.SetValue(null, 1);
        var temp = Path.Combine(Directory.GetParent(Application.dataPath).FullName, "Temp");
        Directory.CreateDirectory(temp);
        TrySet("eventsFile", Path.Combine(temp, "aspect_mockup_events.csv"));
        // The autopilot's session keys only carried the seed: its walk, frames, report and done file stay off for the whole run.
        autopilotHeld = (bool)Get("autopilot");
        if (autopilotHeld)
        {
            Set("autoFinished", true);
            Set("autoDoorActive", true);
        }
        Log("game found; " + (autopilotHeld ? "seed " + SessionState.GetInt(SeedKey, 0) + " through the autopilot's session keys, its walk held off"
            : "no autopilot (the run's own seed)"));
    }

    // The title: its start pressed once the prompt is ready (the Editor allows it earlier, after PromptWait), until map play.
    static void TitleStep()
    {
        if ((bool)Get("mapPlay"))
        {
            runNotes.Add("Space at " + F1((float)(EditorApplication.timeSinceStartup - titleAt)) + " s of the title"
                + (spaceEarly ? ", before the title's prompt was ready (it was not after " + PromptWait + " s; the Editor allows that)" : ", the prompt ready"));
            Log("map play started");
            Next(StageMap);
            return;
        }
        if (Since() < 2d) return;
        var ready = (bool)Prop("TitlePromptReady");
        if (!ready && Since() < PromptWait) return;
        spaceEarly |= !ready;
        Call("RequestTitleStart");
    }

    // Map play: the player, the map and the camera in place, the map ready round the start door; then the first viewpoint.
    static void MapStep()
    {
        if (!Playing()) return;
        map = Get("map") as FrontRoomsMapWorld;
        rig = Get("rig") as FrontRoomsCameraRig;
        relay = Get("relay") as FrontRoomsMapHunter;
        cam = game.BackdropCamera;
        playerRoot = Get("playerRoot") as Transform;
        playerBody = Get("playerBody") as CharacterController;
        var elapsed = (float)Get("elapsed");
        if (map == null || rig == null || cam == null || playerRoot == null || playerBody == null)
        {
            if (elapsed > MapWait) Fail("map play has no map, camera rig, camera or player after " + MapWait + " s of game time");
            return;
        }
        if (elapsed < 3f) return;
        if ((!map.ReadyAround(map.BuildRadius) || FrontRoomsWarmPass.Running) && elapsed < MapWait) return;
        if (relay != null) relay.HeldForTools = true;
        if (!headerDone) Header();
        if (paniniVolume == null && paniniWhy == null && !MakePanini()) Log("D is skipped: " + paniniWhy);
        if (!PlanNext())
        {
            Done();
            return;
        }
        StartView();
    }

    // The way out of the stream rooms, before the first viewpoint. In play the body pushes the start door open (body doors) and
    // walks in; a body put down past it pushes nothing, so the game would hold the start groups' lamps and the station TV's light
    // dark (StartLampsNorth) and keep the stream rooms lit behind the shut door. So, with the body 4 m or more past the door line,
    // the game is told the door opened (startDoorOpened, what the push sets) and runs the rest itself (UpdateStartRooms): the
    // start lamps rise, the door shuts and locks behind, the stream rooms' lamps fade and go. Held until they have faded.
    static void PreStep()
    {
        if (!Playing()) return;
        var v = current;
        var spot = v.HasPre ? v.PreFeet : v.Feet;
        Hold(spot, v, false);
        if (!doorTold && !(bool)Get("startDoorOpened"))
        {
            doorTold = true;
            Set("startDoorOpened", true);
        }
        var waited = Time.time - preAt;
        var fade = (float)Get("streamFade");
        if (!(fade >= 1f || waited >= PreWait)) return;
        startLeft = true;
        runNotes.Add("the start door: " + (doorTold ? "the body was put " + F1(Flat(spot - StartDoorPoint()).magnitude) + " m past it and the game told it had opened (startDoorOpened, as the body's push sets it in play); "
            : "it had opened in play; ") + (fade >= 1f ? "the game shut it behind, lit the start groups' lamps and faded the stream rooms' lamps, " + F1(waited) + " s"
            : "the stream rooms' lamps had not faded after " + F1(waited) + " s (stream fade " + F2(fade) + ")"));
        Teleport(v.Feet, v.Yaw, v.Pitch);
        Mark();
        Next(StageSettle);
    }

    static Vector3 StartDoorPoint()
    {
        var field = typeof(FrontRooms3DGame).GetField("startDoorPoint", Members);
        return field != null ? (Vector3)field.GetValue(game) : Vector3.zero;
    }

    // Held on the spot until the map has settled round it; then checked again, shot, and the next viewpoint planned.
    static void SettleStep()
    {
        if (!Playing()) return;
        var v = current;
        Hold(v.Feet, v, true);
        var held = Time.time - teleportAt;
        var frames = Time.frameCount - teleportFrame;
        var settled = map.Settled && map.StationReady;
        var quiet = !FrontRoomsWarmPass.Running && !rig.InShot;
        var ok = settled && quiet && held >= SettleSeconds && frames >= SettleFrames;
        if (!ok && held < SettleWait) return;
        v.Settled = ok;
        v.SettleGame = held;
        v.SettleFrameCount = frames;
        if (!ok)
            v.Notes.Add("not settled after " + F1(held) + " s of game time (map settled " + map.Settled + ", station props in " + map.StationReady
                + ", warm pass running " + FrontRoomsWarmPass.Running + ", camera shot " + rig.InShot + "): shot anyway");
        if (replans < 1 && !StillGood(v))
        {
            replans++;
            refused.Add(v.Cell);
            views.Remove(v);
            string why;
            var again = v.Step == 1 ? PlanLevel0(out why) : PlanFurniture(out why);
            if (again != null)
            {
                again.Notes.Add("planned again: " + v.Notes[v.Notes.Count - 1]);
                Log("view " + again.Id + " planned again: " + again.Why);
                current = again;
                views.Add(again);
                StartView();
                return;
            }
            views.Add(v);
            v.Notes.Add("no other view found (" + why + "): shot as planned");
        }
        Shoot(v);
        if (!PlanNext())
        {
            Done();
            return;
        }
        StartView();
    }

    // A run phase the capture can work in: a pause is resumed (a lost focus or a key), a catch ends the run.
    static bool Playing()
    {
        var phase = PhaseName();
        if (phase == "Playing") return true;
        if (phase == "Paused")
        {
            Call("ResumeFromPause");
            return false;
        }
        if (phase == "Caught") Fail("the run ended (caught) before the capture finished");
        return false;
    }

    // The first viewpoint goes through the way out of the stream rooms (PreStep: the station's first step 5 m in, else its own
    // spot); the rest are put down at once.
    static void StartView()
    {
        var v = current;
        putBacks = 0;
        if (!startLeft)
        {
            Teleport(v.HasPre ? v.PreFeet : v.Feet, v.Yaw, v.Pitch);
            preAt = Time.time;
            Next(StagePre);
            return;
        }
        Teleport(v.Feet, v.Yaw, v.Pitch);
        Mark();
        Next(StageSettle);
    }

    static void Mark()
    {
        teleportAt = Time.time;
        teleportFrame = Time.frameCount;
    }

    // The body put down as the autopilot's tools place it (ToolRoutePlace): no walk, no fall, no drift, no shot or shake layer.
    static void Teleport(Vector3 feet, float yaw, float pitch)
    {
        playerBody.enabled = false;
        playerRoot.position = feet;
        playerRoot.rotation = Quaternion.Euler(0f, yaw, 0f);
        playerBody.enabled = true;
        Physics.SyncTransforms();
        Set("yaw", yaw);
        Set("pitch", pitch);
        Set("fallSpeed", 0f);
        TrySet("glide", Vector3.zero);
        TrySet("pullClear", null);
        TrySet("climbTime", -1f);
        rig.SetBase(pitch);
        rig.ResetLayers();
    }

    // Every tick: the look as planned, and the body back on its spot if anything moved it (a door, the controller).
    static void Hold(Vector3 feet, View v, bool settling)
    {
        Set("yaw", v.Yaw);
        Set("pitch", v.Pitch);
        var p = playerRoot.position;
        var off = new Vector2(p.x - feet.x, p.z - feet.z).magnitude;
        if (off <= .15f || putBacks >= MaxPutBack) return;
        putBacks++;
        v.Notes.Add("the body moved " + F2(off) + " m off its spot: put back (" + putBacks + ")");
        Teleport(feet, v.Yaw, v.Pitch);
        if (settling) Mark();
    }

    // ---------- the viewpoints ----------

    static bool PlanNext()
    {
        while (planStep < 3)
        {
            var step = planStep++;
            string why;
            var v = step == 0 ? PlanStation(out why) : step == 1 ? PlanLevel0(out why) : PlanFurniture(out why);
            if (v != null)
            {
                current = v;
                views.Add(v);
                replans = 0;
                Log("view " + v.Id + ": " + v.Why);
                return true;
            }
            skipped.Add((step == 0 ? "c (station or doorway)" : step == 1 ? "a (Level 0 long view)" : "b (Office or furniture)") + ": " + why);
            Log("no " + (step == 0 ? "station" : step == 1 ? "Level 0" : "furniture") + " view: " + why);
        }
        return false;
    }

    static View PlanStation(out string why)
    {
        why = null;
        zones.Clear();
        if (!map.HasStation) return PlanDoorway(out why);
        var layout = map.StationLayout;
        var cs = MapGrid.CellSize;
        var north = Flat(map.transform.forward).normalized;
        Vector3 entrance;
        Quaternion turn;
        GridCoord at;
        var marked = map.StationAnchor(ModuleMarkerKind.StationEntrance, out entrance, out turn, out at);
        if (!marked) entrance = map.CellCenter(layout.door) - north * (cs * .5f);
        entrance.y = map.transform.position.y;
        var mid = map.transform.TransformPoint(new Vector3((layout.station.x + layout.station.w * .5f) * cs, 0f, (layout.station.y + layout.station.h * .5f) * cs));
        var into = AxisOf(mid - entrance);
        var depth = Mathf.Abs(Vector3.Dot(mid - entrance, into)) * 2f;
        Vector3 beacon;
        var hasBeacon = map.StationAnchor(ModuleMarkerKind.StationBeacon, out beacon, out turn, out at);
        var target = hasBeacon ? beacon : map.CellCenter(layout.e1In);
        Vector3 feet = entrance;
        var found = false;
        var inside = 0f;
        foreach (var d in StationDepths)
        {
            if (!Spot(entrance + into * d, into, out feet)) continue;
            found = true;
            inside = Vector3.Dot(feet - entrance, into);
            break;
        }
        if (!found)
        {
            why = "no clear spot for the body within 2.3 m inside the start door";
            return null;
        }
        Vector3 pre;
        var preDepth = Mathf.Clamp(StationPreDepth, 2f, Mathf.Max(2f, depth - 1.2f));
        var hasPre = Spot(entrance + into * preDepth, into, out pre) && Flat(pre - entrance).magnitude >= 4.1f;
        var look = Flat(target - feet);
        var yaw = YawOf(look.sqrMagnitude > 1e-4f ? look.normalized : into);
        var cell = map.CellOf(feet);
        var v = new View
        {
            Step = 0, Id = "c_station", Cell = cell, Dir = DirOf(into), Feet = feet, PreFeet = pre, HasPre = hasPre, Yaw = yaw, Pitch = RoomPitch,
            Kind = "the floor-1 reception (station) from just inside the start door",
        };
        v.Why = "the station " + layout.station.w + " x " + layout.station.h + " cells at (" + layout.station.x + ", " + layout.station.y + "), the eye "
            + F2(inside) + " m inside the start door" + (marked ? " (its StationEntrance marker)" : " (door cell " + layout.door + ")")
            + ", looking at " + (hasBeacon ? "the station TV (StationBeacon)" : "E1's inside cell " + layout.e1In) + ", yaw " + F1(yaw)
            + (hasPre ? "; first " + F1(Flat(pre - entrance).magnitude) + " m in so the start door shuts behind" : "; no clear spot 4 m in: no first step");
        return v;
    }

    // Without a station: an arch (or an open door) 1.5 to 2 m ahead with the longest open run beyond it.
    static View PlanDoorway(out string why)
    {
        why = null;
        var center = map.CellOf(playerRoot.position);
        var centerChunk = MapGrid.ChunkOf(center);
        var radius = (map.BuildRadius + 1) * MapGrid.ChunkCells;
        View best = null;
        var bestScore = float.MinValue;
        for (var y = center.y - radius; y <= center.y + radius; y++)
            for (var x = center.x - radius; x <= center.x + radius; x++)
            {
                var c = new GridCoord(x, y);
                if (!Free(c) || Excluded(c)) continue;
                foreach (var d in Dirs)
                {
                    var n = c + d;
                    if (!Free(n) || !Open(c, n)) continue;
                    var edge = map.Cache.Edge(c, n);
                    if (edge != EdgeKind.Arch && edge != EdgeKind.Door) continue;
                    if (Open(StepOf(c, d, -1), c)) continue;
                    var run = 1;
                    var prev = n;
                    for (var k = 2; k <= MaxRun; k++)
                    {
                        var m = StepOf(c, d, k);
                        if (!Free(m) || !Open(prev, m)) break;
                        run = k;
                        prev = m;
                    }
                    if (run < 3) continue;
                    var lamps = 0;
                    for (var k = 0; k <= run; k++) if (Lit(StepOf(c, d, k))) lamps++;
                    var score = Mathf.Min(run, MaxScoredRun) * 2f + lamps * 1.5f + (edge == EdgeKind.Door ? 1f : 0f) - ChunksAway(c, centerChunk) * 2.5f;
                    if (score <= bestScore) continue;
                    var dir = WorldDir(d);
                    if (!Spot(map.CellCenter(c) - dir * BackOffset, dir, out var feet)) continue;
                    var eye = feet + Vector3.up * ModuleUnits.PlayerEye;
                    if (Blocked(eye, map.CellCenter(StepOf(c, d, run)) + Vector3.up * ModuleUnits.PlayerEye)) continue;
                    bestScore = score;
                    best = new View
                    {
                        Step = 0, Id = "c_doorway", Cell = c, Dir = d, Feet = feet, Yaw = YawOf(dir), Pitch = RoomPitch, Run = run,
                        Kind = "a doorway view (no station on this floor)",
                        Why = "cell " + c + ", an " + (edge == EdgeKind.Arch ? "arch" : "open door") + " ahead, " + run + " open cells (" + F1(run * MapGrid.CellSize) + " m) beyond the eye's cell, "
                            + lamps + " lit lamps along, yaw " + F1(YawOf(dir)),
                    };
                }
            }
        if (best == null) why = "no station on this floor and no arch with 3+ open cells beyond it in the built map round " + center;
        return best;
    }

    // The longest straight run of open Level 0 cells from a wall, with lit lamps along it, near the player.
    static View PlanLevel0(out string why)
    {
        why = null;
        zones.Clear();
        var view = Level0Search(MinRun, 2);
        if (view != null) return view;
        // Relaxed once: a shorter run (3 cells) with one lit lamp still shows the rooms' edges and lamp light.
        view = Level0Search(MinRun - 1, 1);
        if (view != null)
        {
            view.Notes.Add("no run of " + MinRun + "+ cells with 2+ lit lamps: the relaxed search (3+ cells, 1+ lamp) chose this one");
            return view;
        }
        why = "no straight run of " + (MinRun - 1) + "+ open Level 0 cells with a lit lamp in the built map round " + map.CellOf(playerRoot.position);
        return null;
    }

    static View Level0Search(int minRun, int minLamps)
    {
        var center = map.CellOf(playerRoot.position);
        var centerChunk = MapGrid.ChunkOf(center);
        var radius = (map.BuildRadius + 1) * MapGrid.ChunkCells;
        View best = null;
        var bestScore = float.MinValue;
        for (var y = center.y - radius; y <= center.y + radius; y++)
            for (var x = center.x - radius; x <= center.x + radius; x++)
            {
                var c = new GridCoord(x, y);
                if (!Free(c) || Excluded(c) || Zone(c).theme != ZoneTheme.Level0) continue;
                foreach (var d in Dirs)
                {
                    // The start of a run: the eye's back to a wall (or a door), so the whole run is ahead of it.
                    if (Open(StepOf(c, d, -1), c)) continue;
                    var run = 0;
                    var prev = c;
                    for (var k = 1; k <= MaxRun; k++)
                    {
                        var n = StepOf(c, d, k);
                        if (!Free(n) || Zone(n).theme != ZoneTheme.Level0 || !Open(prev, n)) break;
                        run = k;
                        prev = n;
                    }
                    if (run < minRun) continue;
                    var right = new GridCoord(d.y, -d.x);
                    var left = new GridCoord(-d.y, d.x);
                    int along = 0, beside = 0, leftWalls = 0, rightWalls = 0;
                    for (var k = 0; k <= run; k++)
                    {
                        var cell = StepOf(c, d, k);
                        if (Lit(cell)) along++;
                        var l = cell + left;
                        var r = cell + right;
                        if (Free(l) && Lit(l)) beside++;
                        if (Free(r) && Lit(r)) beside++;
                        if (Wall(cell, l)) leftWalls++;
                        if (Wall(cell, r)) rightWalls++;
                    }
                    if (along < minLamps) continue;
                    var height = Zone(c).height;
                    var score = Mathf.Min(run, MaxScoredRun) * 3f + along * 1.5f + beside * .4f + Mathf.Max(leftWalls, rightWalls) * .3f
                        + Mathf.Min(leftWalls, rightWalls) * .15f + (height == ZoneHeight.Standard ? 2f : height == ZoneHeight.Tall ? .5f : 0f)
                        - ChunksAway(c, centerChunk) * 2.5f;
                    if (score <= bestScore) continue;
                    var dir = WorldDir(d);
                    if (!Spot(map.CellCenter(c) - dir * BackOffset, dir, out var feet)) continue;
                    var eye = feet + Vector3.up * ModuleUnits.PlayerEye;
                    if (Blocked(eye, map.CellCenter(StepOf(c, d, run)) + Vector3.up * ModuleUnits.PlayerEye)) continue;
                    bestScore = score;
                    best = new View
                    {
                        Step = 1, Id = "a_level0", Cell = c, Dir = d, Feet = feet, Yaw = YawOf(dir), Pitch = LevelPitch, Run = run,
                        Kind = "a long Level 0 view down rooms with ceiling lamps",
                        Why = "cell " + c + " facing " + Compass(d) + ": " + run + " open Level 0 cells ahead (" + F1(run * MapGrid.CellSize) + " m), "
                            + along + " lit lamps along it and " + beside + " beside, walls on " + leftWalls + " left and " + rightWalls + " right of "
                            + (run + 1) + " edges, " + height + " ceiling (" + F1(MapGrid.CeilingHeight(height)) + " m), " + ChunksAway(c, centerChunk)
                            + " chunks from the player, yaw " + F1(YawOf(dir)),
                    };
                }
            }
        return best;
    }

    // The cell and heading that see the most furniture: Office zones' dressing first, else furniture piles and module props.
    static View PlanFurniture(out string why)
    {
        why = null;
        zones.Clear();
        var items = Furniture();
        if (items.Count == 0)
        {
            why = "no furniture built round the player (no office dressing, furniture pile or module props)";
            return null;
        }
        var center = map.CellOf(playerRoot.position);
        var centerChunk = MapGrid.ChunkOf(center);
        var radius = (map.BuildRadius + 1) * MapGrid.ChunkCells;
        var near = new List<Item>();
        View best = null;
        var bestScore = float.MinValue;
        var bestSeen = 0;
        for (var pass = 0; pass < 2 && (best == null || bestSeen < MinFurniture); pass++)
        {
            var office = pass == 0;
            for (var y = center.y - radius; y <= center.y + radius; y++)
                for (var x = center.x - radius; x <= center.x + radius; x++)
                {
                    var c = new GridCoord(x, y);
                    if (!Free(c) || Excluded(c)) continue;
                    if (office != (Zone(c).theme == ZoneTheme.Office)) continue;
                    var middle = map.CellCenter(c);
                    near.Clear();
                    foreach (var item in items)
                        if (Flat(item.Centre - middle).sqrMagnitude <= FurnitureReach * FurnitureReach) near.Add(item);
                    if (near.Count < MinFurniture) continue;
                    // Near the cell's middle, either way along its axis (a desk may stand in the middle itself).
                    if (!Spot(middle, map.transform.forward, out var feet) && !Spot(middle, -map.transform.forward, out feet)) continue;
                    var eye = feet + Vector3.up * ModuleUnits.PlayerEye;
                    for (var h = 0; h < 8; h++)
                    {
                        var yaw = map.transform.eulerAngles.y + h * 45f;
                        var dir = Quaternion.Euler(0f, yaw, 0f) * Vector3.forward;
                        var depth = Depth(eye, dir, MaxDepth);
                        if (depth < MinDepth) continue;
                        int seen, side, ofOffice;
                        Seen(near, eye, dir, Mathf.Min(depth + 2f, FurnitureReach), out seen, out side, out ofOffice);
                        if (seen < MinFurniture) continue;
                        var score = ofOffice + (seen - ofOffice) * .6f + side * .5f + Mathf.Min(depth, 20f) * .15f + (office ? 3f : 0f) - ChunksAway(c, centerChunk) * 2.5f;
                        if (score <= bestScore) continue;
                        bestScore = score;
                        bestSeen = seen;
                        best = new View
                        {
                            Step = 2, Id = office ? "b_office" : "b_furniture", Cell = c, Dir = DirOf(dir), Feet = feet, Yaw = yaw, Pitch = RoomPitch, Depth = depth,
                            Kind = office ? "an Office room with its furniture" : "a room with furniture (no Office zone qualified)",
                            Why = "cell " + c + " (" + Zone(c).theme + ", " + Zone(c).height + " ceiling), heading " + F1(yaw) + ": " + seen + " pieces of furniture in view within "
                                + F1(FurnitureCone) + " deg of the axis (" + ofOffice + " office dressing, " + side + " beyond 30 deg), " + F1(depth) + " m clear ahead, "
                                + ChunksAway(c, centerChunk) + " chunks from the player",
                        };
                    }
                }
        }
        if (best == null || bestSeen < MinFurniture)
        {
            why = "no cell sees " + MinFurniture + "+ pieces of furniture with " + F1(MinDepth) + "+ m clear ahead (" + items.Count + " pieces built)";
            return null;
        }
        return best;
    }

    static List<Item> Furniture()
    {
        var list = new List<Item>();
        // Dressing roots sit directly under the chunk roots, which sit directly under the map (as FrontRooms3DGame.OfficeDressingNear reads them).
        foreach (Transform chunk in map.transform)
            foreach (Transform root in chunk)
            {
                var office = root.name == "office dressing";
                if (!office && root.name != "module props" && !root.name.StartsWith("furniture pile", StringComparison.Ordinal)) continue;
                foreach (var r in root.GetComponentsInChildren<Renderer>())
                {
                    if (r == null || !r.enabled) continue;
                    var b = r.bounds;
                    var size = b.size.magnitude;
                    if (size < .35f || size > 6f || map.InStation(map.CellOf(b.center))) continue;
                    list.Add(new Item { Centre = b.center, Office = office });
                }
            }
        return list;
    }

    static void Seen(List<Item> near, Vector3 eye, Vector3 dir, float reach, out int seen, out int side, out int ofOffice)
    {
        seen = side = ofOffice = 0;
        var right = new Vector3(dir.z, 0f, -dir.x);
        foreach (var item in near)
        {
            var flat = Flat(item.Centre - eye);
            var distance = flat.magnitude;
            if (distance < .8f || distance > reach) continue;
            var ahead = Vector3.Dot(flat, dir);
            if (ahead <= 0f) continue;
            var angle = Mathf.Abs(Mathf.Atan2(Vector3.Dot(flat, right), ahead) * Mathf.Rad2Deg);
            if (angle > FurnitureCone || Blocked(eye, item.Centre)) continue;
            seen++;
            if (angle > 30f) side++;
            if (item.Office) ofOffice++;
        }
    }

    // After the move: is the planned view still there (a rebuilt chunk can shift a room)?
    static bool StillGood(View v)
    {
        zones.Clear();
        if (v.Step == 1)
        {
            var run = 0;
            var prev = v.Cell;
            for (var k = 1; k <= v.Run; k++)
            {
                var n = StepOf(v.Cell, v.Dir, k);
                if (!Free(n) || !Open(prev, n)) break;
                run = k;
                prev = n;
            }
            if (run >= Mathf.Max(MinRun, v.Run * 2 / 3)) return true;
            v.Notes.Add("the run ahead shrank from " + v.Run + " to " + run + " cells after the move");
            return false;
        }
        if (v.Step == 2)
        {
            var depth = Depth(v.Feet + Vector3.up * ModuleUnits.PlayerEye, Quaternion.Euler(0f, v.Yaw, 0f) * Vector3.forward, MaxDepth);
            if (depth >= MinDepth - 1f) return true;
            v.Notes.Add("the view ahead closed to " + F1(depth) + " m after the move");
            return false;
        }
        return true;
    }

    static bool Free(GridCoord c) => map.IsBuilt(c) && !map.InStation(c) && !map.InExitArea(c) && !map.InStairwell(c);

    // Only between built cells: the map's cache would generate a chunk for an edge of one it does not hold.
    static bool Open(GridCoord a, GridCoord b) => map.IsBuilt(a) && map.IsBuilt(b) && map.PassageBetween(a, b) == FrontRoomsMapWorld.Passage.Open;

    static bool Wall(GridCoord a, GridCoord b) => map.IsBuilt(a) && map.IsBuilt(b) && map.Cache.Edge(a, b) == EdgeKind.Wall;

    static bool Lit(GridCoord c) => map.LampLevel(c) > .05f;

    static ZoneInfo Zone(GridCoord c)
    {
        if (zones.TryGetValue(c, out var zone)) return zone;
        zone = map.ZoneOf(c);
        zones[c] = zone;
        return zone;
    }

    static bool Excluded(GridCoord c)
    {
        foreach (var v in views)
            if (Mathf.Max(Mathf.Abs(v.Cell.x - c.x), Mathf.Abs(v.Cell.y - c.y)) <= KeepApart) return true;
        return refused.Contains(c);
    }

    static int ChunksAway(GridCoord c, GridCoord centerChunk)
    {
        var chunk = MapGrid.ChunkOf(c);
        return Mathf.Max(Mathf.Abs(chunk.x - centerChunk.x), Mathf.Abs(chunk.y - centerChunk.y));
    }

    static GridCoord StepOf(GridCoord c, GridCoord d, int k) => new GridCoord(c.x + d.x * k, c.y + d.y * k);

    static Vector3 WorldDir(GridCoord d) => Flat(map.transform.TransformDirection(new Vector3(d.x, 0f, d.y))).normalized;

    static GridCoord DirOf(Vector3 world)
    {
        var local = map.transform.InverseTransformDirection(world);
        return Mathf.Abs(local.x) > Mathf.Abs(local.z) ? new GridCoord(local.x > 0f ? 1 : -1, 0) : new GridCoord(0, local.z > 0f ? 1 : -1);
    }

    static Vector3 AxisOf(Vector3 world)
    {
        var d = DirOf(world);
        return WorldDir(d);
    }

    static string Compass(GridCoord d) => d.y > 0 ? "north (+z)" : d.y < 0 ? "south (-z)" : d.x > 0 ? "east (+x)" : "west (-x)";

    static Vector3 Flat(Vector3 v) => new Vector3(v.x, 0f, v.z);

    static float YawOf(Vector3 dir) => Mathf.Atan2(dir.x, dir.z) * Mathf.Rad2Deg;

    // A spot for the body near ideal: on the map's floor, with the player's capsule clear of everything but the player itself.
    static bool Spot(Vector3 ideal, Vector3 dir, out Vector3 feet)
    {
        var forward = Flat(dir).normalized;
        var side = new Vector3(forward.z, 0f, -forward.x);
        foreach (var along in AlongTries)
            foreach (var across in SideTries)
            {
                if (!FloorAt(ideal + forward * along + side * across, out var f) || !Clear(f)) continue;
                feet = f;
                return true;
            }
        feet = ideal;
        return false;
    }

    // The walkable surface at floor level under p: the highest upward face within FloorBand of the map's floor (a riser's top
    // over the slab, never a desk's), the map's architecture preferred.
    static bool FloorAt(Vector3 p, out Vector3 feet)
    {
        feet = p;
        var floor = map.transform.position.y;
        var from = new Vector3(p.x, floor + 1.3f, p.z);
        var n = Physics.RaycastNonAlloc(from, Vector3.down, rayHits, 2.6f, ~0, QueryTriggerInteraction.Ignore);
        var found = false;
        var architecture = false;
        for (var i = 0; i < n; i++)
        {
            var c = rayHits[i].collider;
            var y = rayHits[i].point.y;
            if (c == null || c == playerBody || rayHits[i].normal.y < .7f || Mathf.Abs(y - floor) > FloorBand) continue;
            var arch = map.IsArchitecture(c);
            if (found && (architecture && !arch || architecture == arch && y <= feet.y)) continue;
            found = true;
            architecture = arch;
            feet = rayHits[i].point;
        }
        return found;
    }

    static bool Clear(Vector3 feet)
    {
        var r = ModuleUnits.PlayerRadius;
        var n = Physics.OverlapCapsuleNonAlloc(feet + Vector3.up * (r + .2f), feet + Vector3.up * (ModuleUnits.PlayerHeight - r), r, overlaps, ~0, QueryTriggerInteraction.Ignore);
        for (var i = 0; i < n; i++)
            if (overlaps[i] != null && overlaps[i] != playerBody) return false;
        return true;
    }

    // Is the map's architecture (a wall, a shut door, a column) between the two points?
    static bool Blocked(Vector3 from, Vector3 to)
    {
        var d = to - from;
        var distance = d.magnitude;
        if (distance < .3f) return false;
        var n = Physics.RaycastNonAlloc(from, d / distance, rayHits, distance - .25f, ~0, QueryTriggerInteraction.Ignore);
        for (var i = 0; i < n; i++)
            if (rayHits[i].collider != null && map.IsArchitecture(rayHits[i].collider)) return true;
        return false;
    }

    // How far the eye sees along dir before the map's architecture (max when nothing is met).
    static float Depth(Vector3 eye, Vector3 dir, float max)
    {
        var n = Physics.RaycastNonAlloc(eye, dir, rayHits, max, ~0, QueryTriggerInteraction.Ignore);
        var best = max;
        for (var i = 0; i < n; i++)
            if (rayHits[i].collider != null && map.IsArchitecture(rayHits[i].collider) && rayHits[i].distance < best) best = rayHits[i].distance;
        return best;
    }

    // ---------- the renders ----------

    static void Shoot(View v)
    {
        var urp = GraphicsSettings.currentRenderPipeline as UniversalRenderPipelineAsset;
        var msaa = cam.allowMSAA && urp != null ? Mathf.Max(1, urp.msaaSampleCount) : 1;
        var vertical = rig.BaseFov;
        var acrossR2 = Horizontal(vertical, WideR2, Tall);
        var verticalC = VerticalFor(acrossR2, WideUltra, Tall);
        var options = new List<Option>
        {
            new Option("R1", "16:9 reference", WideR1, vertical, false),
            new Option("R2", "21:9 Hor+", WideR2, vertical, false),
            new Option("B", "32:9 Hor+", WideUltra, vertical, false),
            new Option("C", "32:9 Vert-", WideUltra, verticalC, false),
        };
        if (paniniVolume != null) options.Add(new Option("D", "32:9 Hor+ Panini", WideUltra, vertical, true));
        else v.Notes.Add("D skipped: " + paniniWhy);
        var pose = rig.BaseEye;
        var look = Quaternion.Euler(v.Pitch, v.Yaw, 0f);
        v.Eye = pose.position;
        v.EyeTurn = Quaternion.Angle(pose.rotation, look);
        v.EyeOffset = Vector3.Distance(pose.position, v.Feet + Vector3.up * ModuleUnits.PlayerEye);
        v.RelayOut = relay != null && relay.Released;
        v.Chunks = map.BuiltChunkCount;
        var t = cam.transform;
        var localPosition = t.localPosition;
        var localRotation = t.localRotation;
        var target = cam.targetTexture;
        var fov = cam.fieldOfView;
        var rect = cam.rect;
        var physical = cam.usePhysicalProperties;
        Texture2D r2 = null, b = null, bAgain = null, d = null;
        try
        {
            try
            {
                if (physical) cam.usePhysicalProperties = false;
                t.SetPositionAndRotation(v.Eye, look);
                foreach (var o in options)
                {
                    Texture2D tex = null;
                    try
                    {
                        var watch = System.Diagnostics.Stopwatch.StartNew();
                        tex = RenderOne(o.Width, Tall, o.Vertical, o.Panini, msaa);
                        var ms = watch.ElapsedMilliseconds;
                        if (o.Panini)
                        {
                            v.PaniniStack = PaniniOnStack();
                            d = tex;
                            tex = null;
                            continue;
                        }
                        Write(v, o.Id, tex);
                        Log(v.Id + " " + o.Id + " (" + o.Name + ", " + o.Width + " x " + Tall + ", vertical " + F1(o.Vertical) + ") written, " + ms + " ms");
                        v.Rows[o.Id] = Row(o.Id, o.Name, o.Width, o.Vertical, Horizontal(o.Vertical, o.Width, Tall), v.Id + "_" + o.Id + ".png", tex, ms,
                            o.Id == "C" ? "R2's horizontal field kept, the top and bottom cropped" : o.Id == "B" ? "rectilinear, the game's draw today" : "");
                        if (o.Id == "B" && options.Count > 4) bAgain = SecondB(v, o, msaa);
                        if (o.Id == "R2")
                        {
                            r2 = tex;
                            tex = null;
                        }
                        else if (o.Id == "B")
                        {
                            b = tex;
                            tex = null;
                        }
                    }
                    catch (Exception e)
                    {
                        v.Notes.Add(o.Id + " failed: " + e.GetType().Name + ": " + e.Message);
                        Debug.LogException(e);
                    }
                    finally
                    {
                        if (tex != null) UnityEngine.Object.DestroyImmediate(tex);
                    }
                }
            }
            finally
            {
                SetPanini(false);
                if (physical) cam.usePhysicalProperties = true;
                cam.targetTexture = target;
                cam.fieldOfView = fov;
                cam.rect = rect;
                cam.ResetAspect();
                t.localPosition = localPosition;
                t.localRotation = localRotation;
            }
            try
            {
                Pillarbox(v, r2, vertical, acrossR2);
            }
            catch (Exception e)
            {
                v.Notes.Add("A failed: " + e.GetType().Name + ": " + e.Message);
                Debug.LogException(e);
            }
            try
            {
                PaniniTest(v, b, bAgain, d, vertical);
            }
            catch (Exception e)
            {
                v.Notes.Add("D failed: " + e.GetType().Name + ": " + e.Message);
                Debug.LogException(e);
            }
        }
        finally
        {
            if (r2 != null) UnityEngine.Object.DestroyImmediate(r2);
            if (b != null) UnityEngine.Object.DestroyImmediate(b);
            if (bAgain != null) UnityEngine.Object.DestroyImmediate(bAgain);
            if (d != null) UnityEngine.Object.DestroyImmediate(d);
        }
        Log(v.Id + ": wrote " + string.Join(" ", v.Written.ToArray()) + (v.Complete ? "" : " (incomplete)") + " to " + OutDir);
    }

    // The game camera into a target of w x h with the pipeline's MSAA (URP takes a target's own samples for its intermediates),
    // its aspect and vertical field set for the option; read back after the last render.
    static Texture2D RenderOne(int w, int h, float vertical, bool panini, int msaa)
    {
        var rt = new RenderTexture(w, h, 24, RenderTextureFormat.ARGB32) { name = TargetName, antiAliasing = msaa };
        rt.Create();
        try
        {
            SetPanini(panini);
            cam.targetTexture = rt;
            cam.rect = new Rect(0f, 0f, 1f, 1f);
            cam.aspect = w / (float)h;
            cam.fieldOfView = vertical;
            for (var i = 0; i < Renders; i++) cam.Render();
            return ReadBack(rt, w, h);
        }
        finally
        {
            if (cam.targetTexture == rt) cam.targetTexture = null;
            rt.Release();
            UnityEngine.Object.DestroyImmediate(rt);
        }
    }

    // A second render of B, only to measure the render noise (grain, dither) that D's test must beat; never written.
    static Texture2D SecondB(View v, Option o, int msaa)
    {
        try
        {
            return RenderOne(o.Width, Tall, o.Vertical, false, msaa);
        }
        catch (Exception e)
        {
            v.Notes.Add("the second render of B (D's noise floor) failed: " + e.GetType().Name + ": " + e.Message);
            return null;
        }
    }

    static Texture2D ReadBack(RenderTexture rt, int w, int h)
    {
        var previous = RenderTexture.active;
        var tex = new Texture2D(w, h, TextureFormat.RGB24, false) { name = TargetName };
        try
        {
            RenderTexture.active = rt;
            tex.ReadPixels(new Rect(0, 0, w, h), 0, 0, false);
            if (rt.antiAliasing > 1 && Blank(tex))
            {
                // A multisampled target read as black on this device: resolved through a plain one and read again.
                var plain = RenderTexture.GetTemporary(w, h, 0, RenderTextureFormat.ARGB32);
                try
                {
                    Graphics.Blit(rt, plain);
                    RenderTexture.active = plain;
                    tex.ReadPixels(new Rect(0, 0, w, h), 0, 0, false);
                }
                finally
                {
                    RenderTexture.active = previous;
                    RenderTexture.ReleaseTemporary(plain);
                }
            }
        }
        finally
        {
            RenderTexture.active = previous;
        }
        return tex;
    }

    static bool Blank(Texture2D tex)
    {
        for (var j = 1; j < 9; j++)
            for (var i = 1; i < 16; i++)
            {
                var c = tex.GetPixel(tex.width * i / 16, tex.height * j / 9);
                if (c.r > .01f || c.g > .01f || c.b > .01f) return false;
            }
        return true;
    }

    static void Write(View v, string id, Texture2D tex)
    {
        File.WriteAllBytes(Path.Combine(OutDir, v.Id + "_" + id + ".png"), tex.EncodeToPNG());
        v.Written.Add(id);
    }

    // A: a 32:9 screen around the 21:9 picture, R2's own pixels in the middle and black bars each side.
    static void Pillarbox(View v, Texture2D r2, float vertical, float acrossR2)
    {
        if (r2 == null)
        {
            v.Notes.Add("A not made: R2 was not rendered");
            return;
        }
        var src = r2.GetPixels32();
        var dst = new Color32[WideUltra * Tall];
        var black = new Color32(0, 0, 0, 255);
        for (var i = 0; i < dst.Length; i++) dst[i] = black;
        var bar = (WideUltra - WideR2) / 2;
        for (var y = 0; y < Tall; y++) Array.Copy(src, y * WideR2, dst, y * WideUltra + bar, WideR2);
        var tex = new Texture2D(WideUltra, Tall, TextureFormat.RGB24, false) { name = TargetName };
        try
        {
            tex.SetPixels32(dst);
            Write(v, "A", tex);
            v.Rows["A"] = Row("A", "32:9 pillarbox", WideUltra, vertical, acrossR2, v.Id + "_A.png", tex, 0L,
                "R2's 2560 x 1080 pixels in the middle (vertical " + F1(vertical) + ", " + F1(acrossR2) + " deg across), " + bar + " px black bars each side");
        }
        finally
        {
            UnityEngine.Object.DestroyImmediate(tex);
        }
    }

    // D: written only when the Panini render differs from B by more than two renders of B differ from each other.
    static void PaniniTest(View v, Texture2D b, Texture2D bAgain, Texture2D d, float vertical)
    {
        if (d == null) return;
        if (b == null || bAgain == null)
        {
            v.Notes.Add("D skipped: B or its second render is missing, so the Panini render could not be told from B");
            return;
        }
        var pb = b.GetPixels32();
        v.PaniniNoise = BlockDifference(pb, bAgain.GetPixels32(), WideUltra, Tall);
        v.PaniniDifference = BlockDifference(pb, d.GetPixels32(), WideUltra, Tall);
        var threshold = Mathf.Max(PaniniMinDifference, v.PaniniNoise * PaniniNoiseFactor);
        if (v.PaniniDifference <= threshold)
        {
            v.Notes.Add("D skipped: the Panini render did not differ from B (block difference " + F3(v.PaniniDifference) + ", render noise " + F3(v.PaniniNoise)
                + ", the volume stack's Panini distance after the render " + F2(v.PaniniStack) + "): URP did not draw the effect in this camera stack");
            return;
        }
        PaniniFields(vertical, WideUltra, Tall, paniniDistance, paniniCrop, out var across, out var centreTall, out var scale);
        Write(v, "D", d);
        v.PaniniDrew = true;
        v.Rows["D"] = Row("D", "32:9 Hor+ Panini", WideUltra, vertical, Horizontal(vertical, WideUltra, Tall), v.Id + "_D.png", d, 0L,
            "rendered as B, then Panini distance " + F2(paniniDistance) + ", crop to fit " + F2(paniniCrop) + ": the horizon "
            + (across > 0f ? F1(across) + " deg across" : "past the render's edge") + ", the centre column " + F1(centreTall) + " deg tall, the centre "
            + F2(scale) + "x larger than in B; differs from B by " + F3(v.PaniniDifference) + " (render noise " + F3(v.PaniniNoise) + ")");
    }

    static float BlockDifference(Color32[] a, Color32[] b, int w, int h)
    {
        const int Columns = 48, Lines = 27;
        var bw = w / Columns;
        var bh = h / Lines;
        var total = 0d;
        for (var j = 0; j < Lines; j++)
            for (var i = 0; i < Columns; i++)
            {
                double sa = 0d, sb = 0d;
                var n = 0;
                for (var y = j * bh; y < (j + 1) * bh; y += 2)
                    for (var x = i * bw; x < (i + 1) * bw; x += 2)
                    {
                        var k = x + y * w;
                        sa += Luma(a[k]);
                        sb += Luma(b[k]);
                        n++;
                    }
                if (n > 0) total += Math.Abs(sa - sb) / n;
            }
        return (float)(total / (Columns * Lines));
    }

    static double Luma(Color32 c) => (.2126 * c.r + .7152 * c.g + .0722 * c.b) / 255d;

    static float MeanLuma(Texture2D tex)
    {
        var total = 0d;
        var n = 0;
        for (var y = 4; y < tex.height; y += 9)
            for (var x = 4; x < tex.width; x += 9)
            {
                var c = tex.GetPixel(x, y);
                total += .2126 * c.r + .7152 * c.g + .0722 * c.b;
                n++;
            }
        return n > 0 ? (float)(total / n) : 0f;
    }

    static string Row(string id, string name, int width, float vertical, float across, string file, Texture2D tex, long ms, string extra)
    {
        return "  " + id.PadRight(3) + name.PadRight(18) + width + " x " + Tall + "   vertical " + F1(vertical) + "  horizontal " + F1(across) + "   " + file
            + "   mean " + F2(MeanLuma(tex)) + (ms > 0L ? "   " + ms + " ms" : "") + (extra.Length > 0 ? "\n       " + extra : "");
    }

    // ---------- the Panini volume ----------

    // A global volume of this tool's own on a layer the game camera reads volumes from, its profile made in memory (never an
    // asset) with PaniniProjection only, priority 1000 over the film look (priority 0; zone grades 1), off until D renders.
    static bool MakePanini()
    {
        Sweep();
        var data = cam.GetUniversalAdditionalCameraData();
        if (data == null)
        {
            paniniWhy = "the game camera has no URP camera data";
            return false;
        }
        if (!data.renderPostProcessing)
        {
            paniniWhy = "post-processing is off on the game camera";
            return false;
        }
        var mask = data.volumeLayerMask.value;
        var post = game.transform.Find(PostVolumeName);
        var layer = post != null && (mask & (1 << post.gameObject.layer)) != 0 ? post.gameObject.layer : -1;
        for (var i = 0; i < 32 && layer < 0; i++)
            if ((mask & (1 << i)) != 0) layer = i;
        if (layer < 0)
        {
            paniniWhy = "the game camera reads volumes from no layer";
            return false;
        }
        paniniProfile = ScriptableObject.CreateInstance<VolumeProfile>();
        paniniProfile.name = ProfileName;
        paniniProfile.hideFlags = HideFlags.DontSave;
        paniniComponent = paniniProfile.Add<PaniniProjection>(true);
        paniniComponent.name = ProfileName;
        paniniComponent.hideFlags = HideFlags.DontSave;
        paniniComponent.distance.Override(paniniDistance);
        paniniComponent.cropToFit.Override(paniniCrop);
        // Not DontSave: in Play's DontDestroyOnLoad scene, which leaving Play unloads, so the volume goes with Play however it ends.
        paniniHolder = new GameObject(VolumeName) { hideFlags = HideFlags.HideInHierarchy | HideFlags.NotEditable, layer = layer };
        UnityEngine.Object.DontDestroyOnLoad(paniniHolder);
        paniniVolume = paniniHolder.AddComponent<Volume>();
        paniniVolume.isGlobal = true;
        paniniVolume.priority = 1000f;
        paniniVolume.weight = 0f;
        paniniVolume.sharedProfile = paniniProfile;
        paniniVolume.enabled = false;
        header.Add("Panini (D): a global volume of this tool (profile made in memory, priority 1000, layer " + layer + " " + LayerMask.LayerToName(layer)
            + ") with PaniniProjection distance " + F2(paniniDistance) + ", crop to fit " + F2(paniniCrop) + ", on for D's renders only");
        return true;
    }

    static void SetPanini(bool on)
    {
        if (paniniVolume == null) return;
        paniniVolume.weight = on ? 1f : 0f;
        paniniVolume.enabled = on;
    }

    // The default volume stack's Panini distance after the last render (URP blends it for each camera render in Every Frame mode).
    static float PaniniOnStack()
    {
        var stack = VolumeManager.instance.stack;
        var panini = stack != null ? stack.GetComponent<PaniniProjection>() : null;
        return panini != null ? panini.distance.value : -1f;
    }

    static void DestroyPanini()
    {
        if (paniniHolder != null) UnityEngine.Object.DestroyImmediate(paniniHolder);
        if (paniniComponent != null) UnityEngine.Object.DestroyImmediate(paniniComponent);
        if (paniniProfile != null) UnityEngine.Object.DestroyImmediate(paniniProfile);
        paniniHolder = null;
        paniniVolume = null;
        paniniComponent = null;
        paniniProfile = null;
    }

    // Whatever a capture cut short left (Play left early, a script reload: the static references are gone then), found by name.
    static void Sweep()
    {
        foreach (var volume in Resources.FindObjectsOfTypeAll<Volume>())
            if (volume != null && volume != paniniVolume && volume.gameObject.name == VolumeName && !EditorUtility.IsPersistent(volume))
                UnityEngine.Object.DestroyImmediate(volume.gameObject);
        foreach (var component in Resources.FindObjectsOfTypeAll<PaniniProjection>())
            if (component != null && component != paniniComponent && component.name == ProfileName && !EditorUtility.IsPersistent(component))
                UnityEngine.Object.DestroyImmediate(component);
        foreach (var profile in Resources.FindObjectsOfTypeAll<VolumeProfile>())
            if (profile != null && profile != paniniProfile && profile.name == ProfileName && !EditorUtility.IsPersistent(profile))
                UnityEngine.Object.DestroyImmediate(profile);
        foreach (var target in Resources.FindObjectsOfTypeAll<RenderTexture>())
            if (target != null && target.name == TargetName && !EditorUtility.IsPersistent(target))
            {
                target.Release();
                UnityEngine.Object.DestroyImmediate(target);
            }
        foreach (var tex in Resources.FindObjectsOfTypeAll<Texture2D>())
            if (tex != null && tex.name == TargetName && !EditorUtility.IsPersistent(tex))
                UnityEngine.Object.DestroyImmediate(tex);
    }

    // ---------- the fields ----------

    static float Horizontal(float vertical, int w, int h) => 2f * Mathf.Atan(Mathf.Tan(vertical * .5f * Mathf.Deg2Rad) * w / (float)h) * Mathf.Rad2Deg;

    static float VerticalFor(float horizontal, int w, int h) => 2f * Mathf.Atan(Mathf.Tan(horizontal * .5f * Mathf.Deg2Rad) * h / (float)w) * Mathf.Rad2Deg;

    // URP 17's Panini pass (PaniniProjectionPostProcessPass and its shader), followed for the listing: the field across the
    // horizon at the picture's edge, the centre column's field, and how much larger the centre is drawn than in B (1 / scale).
    static void PaniniFields(float vertical, int w, int h, float d, float crop, out float across, out float centreTall, out float magnify)
    {
        var view = new Vector2(Mathf.Tan(vertical * .5f * Mathf.Deg2Rad) * w / (float)h, Mathf.Tan(vertical * .5f * Mathf.Deg2Rad));
        var hyp = Mathf.Sqrt(view.x * view.x + 1f);
        var cylMinusD = 1f / hyp;
        var cropExtents = view * cylMinusD * ((1f + d) / (cylMinusD + d));
        var scale = Mathf.Lerp(1f, Mathf.Clamp01(Mathf.Min(cropExtents.x / view.x, cropExtents.y / view.y)), crop);
        var edge = PaniniMap(new Vector2(view.x * scale, 0f), d);
        var top = PaniniMap(new Vector2(0f, view.y * scale), d);
        across = edge.x > 0f ? 2f * Mathf.Atan(edge.x) * Mathf.Rad2Deg : -1f;
        centreTall = 2f * Mathf.Atan(top.y) * Mathf.Rad2Deg;
        magnify = scale > 1e-4f ? 1f / scale : 0f;
    }

    static Vector2 PaniniMap(Vector2 view, float d)
    {
        if (1f - Mathf.Abs(d) <= float.Epsilon)
        {
            var viewHyp = Mathf.Sqrt(view.x * view.x + 4f);
            var cylHyp = viewHyp - view.x * view.x / viewHyp;
            var frac = cylHyp / viewHyp;
            return view * frac / (2f * frac - 1f);
        }
        var viewDist = 1f + d;
        var hypSq = view.x * view.x + viewDist * viewDist;
        var isect = view.x * d;
        var discrim = hypSq - isect * isect;
        var cylMinusD = (-isect * view.x + viewDist * Mathf.Sqrt(Mathf.Max(0f, discrim))) / hypSq;
        var cyl = cylMinusD + d;
        return view * (cyl / viewDist) / (cyl - d);
    }

    // ---------- the listing ----------

    static void Header()
    {
        headerDone = true;
        var urp = GraphicsSettings.currentRenderPipeline as UniversalRenderPipelineAsset;
        var data = cam.GetUniversalAdditionalCameraData();
        var seed = (int)Get("runSeed");
        header.Add("run: seed " + seed + (autopilotHeld ? " (-captureSeed through the autopilot's session keys; its walk, frames and report held off)" : " (the run's own)")
            + ", floor " + Get("floor") + ", map seed " + map.Seed + ", build radius " + map.BuildRadius + " chunks; the Relay held (HeldForTools), "
            + (relay != null ? relay.State.ToString() : "none"));
        header.Add("game camera: " + cam.name + ", vertical field " + F1(rig.BaseFov) + " deg (FrontRoomsCameraRig.BaseFov, drawn as authored on the desktop), near "
            + F2(cam.nearClipPlane) + ", far " + F1(cam.farClipPlane) + ", HDR " + cam.allowHDR + ", MSAA " + cam.allowMSAA + ", physical " + cam.usePhysicalProperties
            + (data != null ? ", post " + data.renderPostProcessing + ", AA " + data.antialiasing + ", volume layers 0x" + data.volumeLayerMask.value.ToString("X", CultureInfo.InvariantCulture)
                + ", overlay cameras " + (data.cameraStack != null ? data.cameraStack.Count : 0) : ""));
        if (Mathf.Abs(rig.BaseFov - AuthoredFov) > .05f)
            runNotes.Add("the game camera's own vertical field is " + F1(rig.BaseFov) + ", not the authored " + F1(AuthoredFov) + ": every option is drawn from the game's " + F1(rig.BaseFov));
        header.Add("pipeline: " + (urp != null ? urp.name + ", MSAA " + urp.msaaSampleCount + " (each target is made with these samples), render scale " + F2(urp.renderScale)
            + ", upscaler " + urp.upscalingFilter + ", HDR " + urp.supportsHDR : "not URP") + "; quality " + FrontRoomsQuality.CurrentPreset + " (render scale "
            + F2(FrontRoomsQuality.EffectiveRenderScale) + ", MSAA " + FrontRoomsQuality.MsaaSamples + ", shadows " + FrontRoomsQuality.Shadows + ", AO "
            + FrontRoomsQuality.AmbientOcclusion + ", bloom " + FrontRoomsQuality.Bloom + ", air " + FrontRoomsQuality.Air + "), LOD bias " + F2(QualitySettings.lodBias));
        if (urp != null && (urp.renderScale < .999f || urp.msaaSampleCount < 4)) runNotes.Add("the pipeline draws below ULTRA's full size or 4x MSAA in this run: the mockups show that, as a player at these settings sees it");
        header.Add("renders: each option " + Renders + " renders of the game camera into its own target (targetTexture, aspect w / h, vertical field), the last read back;"
            + " every option of a viewpoint in one Editor tick from the same eye and look; the camera's target, field, rect, aspect and pose put back after");
        header.Add("not in the pictures: the HUD (a Screen Space Overlay canvas never enters a camera target); this Editor's own screen is " + Screen.width + " x " + Screen.height + " and is not used");
    }

    static void WriteListing(string verdict)
    {
        var dir = OutDir;
        Directory.CreateDirectory(dir);
        var s = new StringBuilder();
        s.Append("FrontRooms ultrawide aspect mockups (FrontRoomsAspectMockupCapture)\n");
        s.Append("verdict: ").Append(verdict).Append('\n');
        s.Append("time: ").Append(DateTime.Now.ToString("yyyy-MM-dd HH:mm:ss", CultureInfo.InvariantCulture)).Append('\n');
        s.Append("output: ").Append(dir).Append('\n');
        foreach (var line in header) s.Append(line).Append('\n');
        if (paniniWhy != null) s.Append("Panini (D): skipped, ").Append(paniniWhy).Append('\n');
        foreach (var v in views)
        {
            s.Append('\n').Append("viewpoint ").Append(v.Id).Append(": ").Append(v.Kind).Append('\n');
            s.Append("  why: ").Append(v.Why).Append('\n');
            s.Append("  cell ").Append(v.Cell).Append(", feet ").Append(V(v.Feet)).Append(", eye ").Append(V(v.Eye)).Append(", yaw ").Append(F1(v.Yaw))
                .Append(", pitch ").Append(F1(v.Pitch)).Append(" (positive looks down); the eye ").Append(F3(v.EyeOffset)).Append(" m and ").Append(F2(v.EyeTurn))
                .Append(" deg from the planned eye and look (the game's own BaseEye)\n");
            if (v.Chunks > 0)
                s.Append("  settle: ").Append(v.Settled ? "settled" : "NOT settled").Append(" after ").Append(F1(v.SettleGame)).Append(" s of game time and ").Append(v.SettleFrameCount)
                    .Append(" frames (").Append(v.Chunks).Append(" chunks built); the Relay ").Append(v.RelayOut ? "ON THE MAP" : "not on the map").Append('\n');
            foreach (var id in OptionOrder)
                if (v.Rows.TryGetValue(id, out var row)) s.Append(row).Append('\n');
            if (v.PaniniDifference >= 0f && !v.PaniniDrew)
                s.Append("  D  not written: block difference ").Append(F3(v.PaniniDifference)).Append(" against render noise ").Append(F3(v.PaniniNoise)).Append('\n');
            s.Append("  written: ").Append(v.Written.Count > 0 ? string.Join(" ", v.Written.ToArray()) : "nothing").Append(v.Complete ? " (complete)" : " (INCOMPLETE)").Append('\n');
            foreach (var note in v.Notes) s.Append("  note: ").Append(note).Append('\n');
        }
        if (skipped.Count > 0)
        {
            s.Append('\n');
            foreach (var line in skipped) s.Append("skipped viewpoint ").Append(line).Append('\n');
        }
        if (runNotes.Count > 0)
        {
            s.Append('\n');
            foreach (var line in runNotes) s.Append("note: ").Append(line).Append('\n');
        }
        s.Append("\nhow to read: every option of a viewpoint is the same moment from the same eye. R1 is today's 16:9. A is a 21:9 game on a 32:9 screen (Unity's\n");
        s.Append("full-screen bars). B is what the game draws on 32:9 today: the vertical stays at the authored field and the sides stretch. C keeps 21:9's width of\n");
        s.Append("the world and crops the top and bottom instead. D is B through Panini: verticals stay straight and the edges are squeezed, the middle drawn larger.\n");
        File.WriteAllText(Path.Combine(dir, ListingName), s.ToString().Replace("\r\n", "\n"), new UTF8Encoding(false));
    }

    // ---------- the end ----------

    static string Verdict(string failure)
    {
        var complete = 0;
        var panini = 0;
        foreach (var v in views)
        {
            if (v.Complete) complete++;
            if (v.PaniniDrew) panini++;
        }
        var text = complete + " of " + views.Count + " viewpoints with R1 R2 A B C written, D (Panini) for " + panini;
        if (complete >= 2) return "PASS: " + text + (failure != null ? "; stopped early: " + failure : "");
        return "FAIL: " + (failure ?? "fewer than 2 complete viewpoints") + " (" + text + ")";
    }

    static void Done() => End(null);

    static void Fail(string reason)
    {
        Debug.LogError(Prefix + reason);
        if (stage == StageDone) return;
        End(reason);
    }

    // The end inside Play: the listing written, the verdict kept for after the domain reload, the volume gone, Play left.
    static void End(string failure)
    {
        if (stage == StageDone) return;
        stage = StageDone;
        var verdict = Verdict(failure);
        try
        {
            WriteListing(verdict);
        }
        catch (Exception e)
        {
            Debug.LogError(Prefix + "could not write the listing: " + e.Message);
        }
        finally
        {
            SessionState.SetString(VerdictKey, verdict);
            try
            {
                FrontRoomsCurtainSilence.Set(silenceOwner, 0f);
                DestroyPanini();
            }
            catch (Exception e)
            {
                Debug.LogWarning(Prefix + "could not let go of the silence hold or the Panini volume: " + e.Message);
            }
            if (EditorApplication.isPlaying) EditorApplication.ExitPlaymode();
        }
    }

    // Out of Play: the leftovers swept, the mute and the session keys put back; in batch mode, quit with the verdict.
    static void Finish(string verdict)
    {
        EditorApplication.update -= Watch;
        var outDir = OutDir;
        try
        {
            Sweep();
        }
        catch (Exception e)
        {
            Debug.LogWarning(Prefix + "could not sweep the capture's leftovers: " + e.Message);
        }
        finally
        {
            EditorUtility.audioMasterMute = SessionState.GetBool(MutedKey, false);
            if (SessionState.GetInt(SeedKey, 0) != 0)
            {
                SessionState.EraseBool(FrontRooms3DGame.AutopilotKey);
                SessionState.EraseInt(FrontRooms3DGame.AutopilotSeedKey);
            }
            SessionState.EraseBool(ActiveKey);
            SessionState.EraseString(OutKey);
            SessionState.EraseFloat(DeadlineKey);
            SessionState.EraseBool(PlayedKey);
            SessionState.EraseString(VerdictKey);
            SessionState.EraseBool(MutedKey);
            SessionState.EraseInt(SeedKey);
            SessionState.EraseFloat(PaniniDistanceKey);
            SessionState.EraseFloat(PaniniCropKey);
            var passed = verdict.StartsWith("PASS", StringComparison.Ordinal);
            var line = Prefix + verdict + " (" + Path.Combine(outDir, ListingName) + ")";
            if (passed) Debug.Log(line);
            else Debug.LogError(line);
            if (Application.isBatchMode) EditorApplication.Exit(passed ? 0 : 1);
        }
    }

    static void Log(string message) => Debug.Log(Prefix + message);

    static string F1(float v) => v.ToString("0.0", CultureInfo.InvariantCulture);

    static string F2(float v) => v.ToString("0.00", CultureInfo.InvariantCulture);

    static string F3(float v) => v.ToString("0.000", CultureInfo.InvariantCulture);

    static string V(Vector3 p) => "(" + F2(p.x) + ", " + F2(p.y) + ", " + F2(p.z) + ")";

    // ---------- the game's members (private: by reflection, as the map line's capture tools reach them) ----------

    static FieldInfo Field(string name)
    {
        var field = typeof(FrontRooms3DGame).GetField(name, Members);
        if (field == null) throw new MissingMemberException("FrontRooms3DGame", name);
        return field;
    }

    static object Get(string name) => Field(name).GetValue(game);

    static void Set(string name, object value) => Field(name).SetValue(game, value);

    // A member the capture can do without (a missing one is left as it is).
    static void TrySet(string name, object value)
    {
        var field = typeof(FrontRooms3DGame).GetField(name, Members);
        if (field != null) field.SetValue(game, value);
    }

    static object Prop(string name)
    {
        var property = typeof(FrontRooms3DGame).GetProperty(name, Members);
        if (property == null) throw new MissingMemberException("FrontRooms3DGame", name);
        return property.GetValue(game, null);
    }

    static void Call(string name)
    {
        var method = typeof(FrontRooms3DGame).GetMethod(name, Members, null, Type.EmptyTypes, null);
        if (method == null) throw new MissingMemberException("FrontRooms3DGame", name);
        method.Invoke(game, null);
    }

    static string PhaseName() => Get("phase").ToString();
}
