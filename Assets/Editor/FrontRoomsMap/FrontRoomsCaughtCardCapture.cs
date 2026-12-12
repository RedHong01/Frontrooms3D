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
using UnityEngine.UI;

/// <summary>
/// TR5's one check on desktop (the graphic line's Documentation/research/desktop_ui/FIX_CARD_VL217.md section F5): the caught
/// card captured at 1920 x 1080 with a forced catch, and what section F3 sets measured in the picture: the gaps caps foot to caps
/// top (subtitle to stats, stats to the first log line, the log's pitch, the last log line or the stats to TRY AGAIN), the
/// colon column's x on each log line, and the block's offset from the screen centre, each beside the spec's number.
///
/// How: Play on the game scene as FrontRoomsMainScenePlaytest opens it, but without the autopilot (its walk, frames and report
/// would follow the catch): this tool presses the title's start (RequestTitleStart, the autopilot's Space) and waits for map
/// play. It then draws the HUD canvas through its own camera into a 1920 x 1080 RenderTexture with the canvas scaled as on a
/// 1080p screen (Screen Space - Camera, scale factor 1; the batch Editor's screen is 640 x 480), so the card is laid out and
/// drawn exactly as at 1080p; the canvas is put back at the end. That camera is a URP game camera, which the pipeline asset's
/// render scale and upscaler would reach (a screen's overlay canvas is drawn after them, at full size): each render is made at
/// scale 1 with no upscaler, and the asset put back at once. The camera lives in Play's DontDestroyOnLoad scene (leaving Play
/// takes it); what a capture cut short leaves (its camera, its target) is swept by name. The ground is the wash's own colour
/// (the card's 98 % wash hides the room: at most 2 % of it shows in play). The desktop card only: with the touch preview on
/// (FrontRooms 3D/Mobile/Touch preview in Play Mode) or a handheld forced, the run stops at once and says why. Five cases, each a
/// filed record on the run (FrontRooms3DGame.caughtCause) and the card dealt anew (ESC 2), captured once the deal is at rest:
///   01 three_lines           a glass visit, caught by sight, NEXT shown (ALARM / LOCATED / NEXT);
///   02 three_lines_longest   a foiled window, a thrown door, NEXT (the longest cause today, WINDOW ALARM TRIPPED);
///   03 two_lines             a routine patrol, caught by contact, no NEXT;
///   04 one_line              caught by sight only;
///   05 no_line               nothing known: the card without a log.
/// The first catch is the game's own End() (the card opens as in play); the others re-file the record and re-lay the card
/// (SetCaughtCauseLines, LayoutDesktopMenu, DealDesktopCard) on the same open card.
///
/// Out: one PNG a case and caught_card_report.txt in the output folder (the run's events CSV goes to the project's Temp folder,
/// never the player's data folder). Measured three ways: "caps" (pixel rows with at least a quarter of the line's most ink in
/// one row: the cap band without the slash's tails or round overshoot), "ink" (every row with ink, as section E's checks read
/// it) and "quads" (the game's own text layout, the glyph quads FrontRooms3DGame.InkBand reads: Unity's line model). PASS when
/// every case was captured and each caps number is within tolerance of the spec: gaps 2 px (89 / 34 / 58), the pitch 1 px
/// (30.7), the colon column 1 px across the lines (a monospaced face), the block 2 px of 12.8 above the centre and within 2 px
/// across the cases, the log block's rect centred on the card within 1 px; and overlayText laid at its caught size
/// (FrontRooms3DGame.CaughtTextSize, so every row takes its own size), each render at render scale 1.
///
/// Silent (rule 24): the Editor's audio mute is on for the run (FMOD's master bus follows it) and the game's own silence hold
/// (FrontRoomsCurtainSilence) is held every frame; the mute is put back as it was. Never touches PlayerPrefs: the events CSV's
/// session number is set before the run starts (as the record's tests do). The language is English unless -captureLanguage
/// names another (FrontRoomsLanguage.PreviewForTest: nothing is saved). Bounded: it gives up after -captureTimeout seconds
/// (600 by default), writes what it has, leaves Play and, in batch mode, quits with 0 on PASS and 1 otherwise.
/// Run: the menu FrontRooms/Map/Capture caught card (TR5), or a batch Editor WITH graphics (no -nographics, no -quit):
///   Unity -batchmode -projectPath CLONE -executeMethod FrontRoomsCaughtCardCapture.RunBatch -captureOut DIR -logFile LOG
/// (without -captureOut: CLONE/Verification/caught-card). The run log (FrontRoomsRunLog) still writes its run folder in the
/// player's data folder, as every Play does. Editor script: ASCII, no tuples.
/// </summary>
[InitializeOnLoad]
public static class FrontRoomsCaughtCardCapture
{
    const string ScenePath = "Assets/Scenes/FrontRooms3D.unity";
    const string ActiveKey = "FrontRooms.CaughtCapture.Active";
    const string OutKey = "FrontRooms.CaughtCapture.Out";
    const string DeadlineKey = "FrontRooms.CaughtCapture.Deadline";
    const string PlayedKey = "FrontRooms.CaughtCapture.Played";
    const string VerdictKey = "FrontRooms.CaughtCapture.Verdict";
    const string MutedKey = "FrontRooms.CaughtCapture.WasMuted";
    const string LanguageKey = "FrontRooms.CaughtCapture.Language";
    const string Prefix = "[CaughtCardCapture] ";
    const string ReportName = "caught_card_report.txt";
    // The capture camera's holder and its target, by name: a capture cut short is swept by them (SweepLeftovers).
    const string CameraName = "TR5 caught card capture camera", TargetName = "TR5 caught card capture";
    const float DefaultTimeout = 600f;
    const int Width = 1920, Height = 1080;
    // A row is in the cap band when it holds at least this share of the line's busiest row (Rows).
    const float CapsShare = .25f;
    const BindingFlags Members = BindingFlags.NonPublic | BindingFlags.Public | BindingFlags.Instance;
    const BindingFlags Statics = BindingFlags.NonPublic | BindingFlags.Public | BindingFlags.Static;
    // The spec (FIX_CARD_VL217 section F3): px of ink (the line model's 92 less E1's 3 px), and the line model's own numbers.
    const float SpecSubtitleToStats = 89f, ModelSubtitleToStats = 92f, SpecStatsToLog = 34f, SpecPitch = 30.7f,
        SpecToTryAgain = 58f, ModelNoLogToTryAgain = 57.2f, SpecBlockAbove = 12.8f;
    const float GapTolerance = 2f, PitchTolerance = 1f, ColonTolerance = 1f, BlockTolerance = 2f, CentreTolerance = 1f;
    static readonly Color Wash = new Color(.93f, .92f, .88f, 1f);
    static readonly char[] ColonChars = { ':', (char)0xFF1A };

    // The cases: a name, the log lines the record gives, and the record (filed: the catch included).
    sealed class Case
    {
        public string Name;
        public int Lines;
        public Func<FrontRoomsCaughtCause> Record;
    }

    static readonly Case[] Cases =
    {
        new Case { Name = "three_lines", Lines = 3, Record = () => Filed(FrontRoomsRelayCallCause.Device, FrontRoomsCaughtCause.GlassDeviceId, FrontRoomsCaughtHow.Sight, true) },
        new Case { Name = "three_lines_longest", Lines = 3, Record = () => Filed(FrontRoomsRelayCallCause.Device, FrontRoomsFoil.Tag, FrontRoomsCaughtHow.DoorThrown, true) },
        new Case { Name = "two_lines", Lines = 2, Record = () => Filed(FrontRoomsRelayCallCause.Sweep, null, FrontRoomsCaughtHow.Contact, false) },
        new Case { Name = "one_line", Lines = 1, Record = () => Filed(null, null, FrontRoomsCaughtHow.Sight, false) },
        new Case { Name = "no_line", Lines = 0, Record = () => Filed(null, null, FrontRoomsCaughtHow.Unknown, false) },
    };

    // The stages of the run inside Play mode.
    const int StageTitle = 0, StageMap = 1, StageCase = 2, StageSettle = 3, StageShoot = 4, StageDone = 5;

    // The run's state inside Play mode (entering Play reloads the domain, so it starts fresh there; Run resets it too).
    static FrontRooms3DGame game;
    static int stage, stageFrame, caseIndex;
    static double stageAt;
    static Canvas canvas;
    static CanvasScaler scaler;
    static RenderMode canvasMode;
    static Camera canvasCamera, captureCamera;
    static float canvasPlane;
    static bool canvasSwitched;
    static RenderTexture captureTarget;
    static readonly StringBuilder report = new StringBuilder();
    static readonly List<string> findings = new List<string>();
    static readonly List<float> blockOffsets = new List<float>();
    static readonly object silenceOwner = new object();

    // Entering and leaving Play reload the domain; this re-attaches the watcher while a capture runs.
    static FrontRoomsCaughtCardCapture()
    {
        if (!SessionState.GetBool(ActiveKey, false)) return;
        EditorApplication.update -= Watch;
        EditorApplication.update += Watch;
    }

    [MenuItem("FrontRooms/Map/Capture caught card (TR5)")]
    public static void Run()
    {
        if (EditorApplication.isPlayingOrWillChangePlaymode)
        {
            Debug.LogError(Prefix + "leave Play mode first: the capture enters Play itself.");
            if (Application.isBatchMode) EditorApplication.Exit(1);
            return;
        }
        // The desktop card only: with the touch preview on, Play builds the handheld HUD, which has no desktop card (a batch Editor
        // never takes the preview, FrontRoomsHandheld.Active). The pref is left as it is: the touch playtest sets it at each reload.
        if (!Application.isBatchMode && FrontRoomsHandheld.EditorPreviewRequested)
        {
            Debug.LogError(Prefix + "turn off FrontRooms 3D/Mobile/Touch preview in Play Mode first: this capture checks the desktop caught card.");
            return;
        }
        if (!Application.isBatchMode && !EditorSceneManager.SaveCurrentModifiedScenesIfUserWantsTo()) return;
        var outDir = OutArgument();
        Directory.CreateDirectory(outDir);
        EditorSceneManager.OpenScene(ScenePath, OpenSceneMode.Single);
        ResetRun();
        SessionState.SetBool(ActiveKey, true);
        SessionState.SetString(OutKey, outDir);
        SessionState.SetFloat(DeadlineKey, (float)EditorApplication.timeSinceStartup + TimeoutArgument());
        SessionState.EraseBool(PlayedKey);
        SessionState.EraseString(VerdictKey);
        SessionState.SetString(LanguageKey, LanguageArgument());
        // Rule 24: Unity's audio mute for the run (FMOD's RuntimeManager mutes its master bus with it, every frame).
        SessionState.SetBool(MutedKey, EditorUtility.audioMasterMute);
        EditorUtility.audioMasterMute = true;
        Debug.Log(Prefix + "capturing to " + outDir);
        EditorApplication.update -= Watch;
        EditorApplication.update += Watch;
        EditorApplication.EnterPlaymode();
    }

    public static void RunBatch() => Run();

    static void ResetRun()
    {
        game = null;
        stage = StageTitle;
        stageFrame = 0;
        stageAt = 0d;
        caseIndex = 0;
        canvas = null;
        scaler = null;
        canvasCamera = captureCamera = null;
        canvasSwitched = false;
        captureTarget = null;
        report.Length = 0;
        findings.Clear();
        blockOffsets.Clear();
    }

    static string OutDir => SessionState.GetString(OutKey, Path.Combine(Directory.GetParent(Application.dataPath).FullName, "Verification", "caught-card"));

    // -captureOut DIR, else the project's Verification/caught-card (fr test lists what a run writes there).
    static string OutArgument()
    {
        var args = Environment.GetCommandLineArgs();
        for (var i = 0; i < args.Length - 1; i++)
            if (string.Equals(args[i], "-captureOut", StringComparison.OrdinalIgnoreCase)) return Path.GetFullPath(args[i + 1]);
        return Path.Combine(Directory.GetParent(Application.dataPath).FullName, "Verification", "caught-card");
    }

    // -captureTimeout S (a positive number of seconds), else DefaultTimeout.
    static float TimeoutArgument()
    {
        var args = Environment.GetCommandLineArgs();
        for (var i = 0; i < args.Length - 1; i++)
            if (string.Equals(args[i], "-captureTimeout", StringComparison.OrdinalIgnoreCase)
                && float.TryParse(args[i + 1], NumberStyles.Float, CultureInfo.InvariantCulture, out var seconds) && seconds > 0f) return seconds;
        return DefaultTimeout;
    }

    // -captureLanguage CODE (a FrontRoomsLanguage code), else English: the spec's numbers are English's (IBM Plex Mono).
    static string LanguageArgument()
    {
        var args = Environment.GetCommandLineArgs();
        for (var i = 0; i < args.Length - 1; i++)
            if (string.Equals(args[i], "-captureLanguage", StringComparison.OrdinalIgnoreCase) && FrontRoomsLanguage.Find(args[i + 1]) != null) return args[i + 1];
        return FrontRoomsLanguage.All[0].Code;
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
                Fail("timed out in stage " + stage + " (case " + (caseIndex + 1) + ")");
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
        // Rule 24: the game's own silence hold (FMOD's master bus at 0 once it is up, Unity's listener paused), every frame.
        FrontRoomsCurtainSilence.Set(silenceOwner, 1f);
        if (stageAt <= 0d) Next(StageTitle);
        if (game == null)
        {
            game = UnityEngine.Object.FindAnyObjectByType<FrontRooms3DGame>();
            if (game == null)
            {
                if (Since() > 60d) Fail("no FrontRooms3DGame in " + ScenePath);
                return;
            }
            Begin();
        }
        if (stage == StageTitle) TitleStep();
        else if (stage == StageMap) MapStep();
        else if (stage == StageCase) CaseStep();
        else if (stage == StageSettle) SettleStep();
        else if (stage == StageShoot) ShootStep();
    }

    static void Next(int s)
    {
        stage = s;
        stageAt = EditorApplication.timeSinceStartup;
        stageFrame = Time.frameCount;
    }

    static double Since() => EditorApplication.timeSinceStartup - stageAt;

    static void Begin()
    {
        // The handheld layer (the touch preview, or a device a harness forced) draws the touch card instead: nothing to measure.
        if (FrontRoomsHandheld.Active)
        {
            Fail("the handheld layer is on (the touch preview or a forced device): there is no desktop caught card to capture");
            return;
        }
        // The events CSV's session number set here, so the run never reads or writes PlayerPrefs for it; the CSV itself goes to
        // the project's Temp folder (SaveEvents writes eventsFile), neither the player's data folder nor the output.
        var session = Field("eventsSession", true);
        if ((int)session.GetValue(null) <= 0) session.SetValue(null, 1);
        var temp = Path.Combine(Directory.GetParent(Application.dataPath).FullName, "Temp");
        Directory.CreateDirectory(temp);
        Set("eventsFile", Path.Combine(temp, "caught_card_capture_events.csv"));
        Header();
    }

    // The title: its start pressed as the autopilot does (the game starts once the title lets it), until map play.
    static void TitleStep()
    {
        if (Since() < 1.5d) return;
        if ((bool)Get("mapPlay"))
        {
            Next(StageMap);
            return;
        }
        Call("RequestTitleStart");
    }

    // Map play: a lost focus in batch mode can pause the game, so a pause is resumed; then the canvas goes to the capture.
    static void MapStep()
    {
        var phase = PhaseName();
        if (phase == "Paused")
        {
            Call("ResumeFromPause");
            return;
        }
        if (phase != "Playing" || Since() < 2d) return;
        if (!SwitchCanvas()) return;
        Next(StageCase);
    }

    // A case: the record filed on the run, then the card: the game's own catch the first time, re-laid and dealt anew after.
    static void CaseStep()
    {
        var c = Cases[caseIndex];
        UseLanguage();
        if (caseIndex == 0)
        {
            var phase = PhaseName();
            if (phase == "Paused")
            {
                Call("ResumeFromPause");
                return;
            }
            if (phase != "Playing") return;
            Set("caughtCause", c.Record());
            Call("End");
            if (PhaseName() != "Caught")
            {
                Fail("End() did not open the caught card (phase " + PhaseName() + ")");
                return;
            }
        }
        else
        {
            Set("caughtCause", c.Record());
            Call("SetCaughtCauseLines");
            Set("cardShown", PhaseValue("Title"));
            Call("LayoutDesktopMenu");
            Call("DealDesktopCard", PhaseValue("Caught"));
        }
        Next(StageSettle);
    }

    // The deal comes to rest (ESC 2: under half a second); four seconds at most.
    static void SettleStep()
    {
        var rest = (bool)Get("cardAtRest");
        if (!(rest && Since() >= .8d) && Since() < 4d) return;
        if (!rest) findings.Add(Cases[caseIndex].Name + ": the deal was not at rest after 4 s (captured anyway)");
        Next(StageShoot);
    }

    static void ShootStep()
    {
        if (Time.frameCount - stageFrame < 2) return;
        Shoot(Cases[caseIndex], caseIndex + 1);
        caseIndex++;
        if (caseIndex < Cases.Length) Next(StageCase);
        else Done();
    }

    static void UseLanguage()
    {
        var language = FrontRoomsLanguage.Find(SessionState.GetString(LanguageKey, FrontRoomsLanguage.All[0].Code)) ?? FrontRoomsLanguage.All[0];
        if (FrontRoomsLanguage.Current != language) FrontRoomsLanguage.PreviewForTest(language);
    }

    static FrontRoomsCaughtCause Filed(FrontRoomsRelayCallCause? cause, string deviceId, FrontRoomsCaughtHow how, bool next)
    {
        var record = new FrontRoomsCaughtCause();
        if (cause.HasValue) record.BeginVisit(new FrontRoomsRelayCall(Vector3.zero, 0, cause.Value, true, false, 20f, null, deviceId));
        record.Catch(how, next);
        return record;
    }

    // ---------- the 1080p canvas ----------

    // The HUD canvas drawn by the capture camera into a 1920 x 1080 target, scale factor 1 (a 1080p screen's, from the
    // CanvasScaler's 1920 x 1080 reference); the game lays the card out again for it (UpdateDesktopMenu sees the new scale).
    static bool SwitchCanvas()
    {
        canvas = (Canvas)Get("hudCanvas");
        if (canvas == null) return false;
        scaler = canvas.GetComponent<CanvasScaler>();
        canvasMode = canvas.renderMode;
        canvasCamera = canvas.worldCamera;
        canvasPlane = canvas.planeDistance;
        SweepLeftovers();
        captureTarget = new RenderTexture(Width, Height, 24, RenderTextureFormat.ARGB32) { name = TargetName };
        captureTarget.Create();
        // Not DontSave (such an object outlives Play mode in the Editor): in Play's DontDestroyOnLoad scene, which leaving Play
        // unloads, so the camera goes with Play however it ends; RestoreCanvas destroys it first on the normal path.
        var holder = new GameObject(CameraName) { hideFlags = HideFlags.HideInHierarchy | HideFlags.NotEditable };
        UnityEngine.Object.DontDestroyOnLoad(holder);
        // Far below the map, every layer: the camera sees the canvas (whatever layers its parts are on) and nothing of the world.
        holder.transform.SetPositionAndRotation(new Vector3(0f, -5000f, 0f), Quaternion.identity);
        captureCamera = holder.AddComponent<Camera>();
        captureCamera.orthographic = true;
        captureCamera.orthographicSize = 5f;
        captureCamera.nearClipPlane = .1f;
        captureCamera.farClipPlane = 10f;
        captureCamera.clearFlags = CameraClearFlags.SolidColor;
        captureCamera.backgroundColor = Wash;
        captureCamera.cullingMask = ~0;
        captureCamera.allowHDR = false;
        captureCamera.allowMSAA = false;
        captureCamera.depth = -100f;
        captureCamera.targetTexture = captureTarget;
        if (scaler != null) scaler.enabled = false;
        canvas.renderMode = RenderMode.ScreenSpaceCamera;
        canvas.worldCamera = captureCamera;
        canvas.planeDistance = 1f;
        canvas.scaleFactor = 1f;
        canvasSwitched = true;
        foreach (var graphic in canvas.GetComponentsInChildren<Graphic>(true)) graphic.SetAllDirty();
        Canvas.ForceUpdateCanvases();
        return true;
    }

    static void RestoreCanvas()
    {
        if (!canvasSwitched) return;
        canvasSwitched = false;
        if (canvas != null)
        {
            canvas.renderMode = canvasMode;
            canvas.worldCamera = canvasCamera;
            canvas.planeDistance = canvasPlane;
            if (scaler != null) scaler.enabled = true;
        }
        if (captureCamera != null)
        {
            captureCamera.targetTexture = null;
            UnityEngine.Object.DestroyImmediate(captureCamera.gameObject);
        }
        if (captureTarget != null)
        {
            captureTarget.Release();
            UnityEngine.Object.DestroyImmediate(captureTarget);
        }
        captureCamera = null;
        captureTarget = null;
    }

    // What a capture cut short left (Play left early, a script reload in Play: the static references are gone then): its
    // camera's holder and its target, found by name, destroyed. Before a new camera is made, and once Play is over (Finish).
    static void SweepLeftovers()
    {
        foreach (var camera in Resources.FindObjectsOfTypeAll<Camera>())
            if (camera != null && camera != captureCamera && camera.gameObject.name == CameraName && !EditorUtility.IsPersistent(camera))
            {
                camera.targetTexture = null;
                UnityEngine.Object.DestroyImmediate(camera.gameObject);
            }
        foreach (var target in Resources.FindObjectsOfTypeAll<RenderTexture>())
            if (target != null && target != captureTarget && target.name == TargetName && !EditorUtility.IsPersistent(target))
            {
                target.Release();
                UnityEngine.Object.DestroyImmediate(target);
            }
    }

    // ---------- the capture and its measures ----------

    // One line of the card as laid and as drawn: its glyph quads (the game's own text layout, as InkBand reads them) and its
    // rows of ink in the capture, y down from the image's top, in px.
    sealed class Line
    {
        public string Name;
        public Text Text;
        public bool Laid;
        public float Left, Right, QuadTop, QuadBottom, Ppu = 1f;
        public UICharInfo[] Chars;
        public int InkTop = -1, InkBottom = -1, CapsTop = -1, CapsBottom = -1;
        public bool Drawn => CapsTop >= 0;
    }

    static void Shoot(Case c, int number)
    {
        Call("LayoutDesktopMenu");
        Canvas.ForceUpdateCanvases();
        // URP gives a game camera the pipeline asset's render scale (FrontRoomsQuality's MEDIUM 85 %, LOW 70 %, a custom scale)
        // and runs FSR or STP even at 100 %; a 1080p screen draws its overlay canvas after both, at full size. So this render is
        // made at scale 1 with no upscaler (Auto at 1 is none), and the asset is put back as it was at once.
        var urp = UnityEngine.Rendering.GraphicsSettings.currentRenderPipeline as UnityEngine.Rendering.Universal.UniversalRenderPipelineAsset;
        var scaleWas = urp != null ? urp.renderScale : 1f;
        var filterWas = urp != null ? urp.upscalingFilter : UnityEngine.Rendering.Universal.UpscalingFilterSelection.Auto;
        var drawnAt = 1f;
        try
        {
            if (urp != null)
            {
                urp.renderScale = 1f;
                urp.upscalingFilter = UnityEngine.Rendering.Universal.UpscalingFilterSelection.Auto;
                drawnAt = urp.renderScale;
            }
            captureCamera.Render();
        }
        finally
        {
            if (urp != null)
            {
                urp.renderScale = scaleWas;
                urp.upscalingFilter = filterWas;
            }
        }
        var previous = RenderTexture.active;
        RenderTexture.active = captureTarget;
        var image = new Texture2D(Width, Height, TextureFormat.RGB24, false);
        image.ReadPixels(new Rect(0, 0, Width, Height), 0, 0);
        image.Apply();
        RenderTexture.active = previous;
        var png = number.ToString("00", CultureInfo.InvariantCulture) + "_" + c.Name + ".png";
        File.WriteAllBytes(Path.Combine(OutDir, png), image.EncodeToPNG());
        var pixels = image.GetPixels32();
        UnityEngine.Object.Destroy(image);
        var render = "render scale " + drawnAt.ToString("0.00", CultureInfo.InvariantCulture) + ", no upscaler (the pipeline asset "
            + (urp != null ? scaleWas.ToString("0.00", CultureInfo.InvariantCulture) + " / " + filterWas + ", put back" : "none: no URP scale") + ")";
        Measure(c, number, png, pixels, render, Mathf.Abs(drawnAt - 1f) < .001f);
        WriteReport("RUNNING: " + number + " of " + Cases.Length + " cases");
    }

    static void Measure(Case c, int number, string png, Color32[] pixels, string render, bool fullScale)
    {
        var threshold = Threshold(pixels);
        var causes = (Text[])Get("menuCauseLines");
        var count = (int)Get("menuCauseCount");
        var slots = (int)Get("caughtLogSlots");
        var action = (int)Prop("CaughtActionLine");
        var width = (float)Get("caughtLogWidth");
        var overlay = (Text)Get("overlayText");
        var monospaced = FrontRoomsCaughtCause.MonospacedLogFace;
        var expected = c.Record().AlignedLines(monospaced);
        var caught = Look("CAUGHT", (Text)Get("menuTitleProbe"), pixels, threshold);
        var subtitle = Look("subtitle", (Text)Get("menuSubtitle"), pixels, threshold);
        var stats = Look("stats", (Text)Get("menuStats"), pixels, threshold);
        var log = new List<Line>();
        for (var i = 0; i < count && i < causes.Length; i++) log.Add(Look("log " + (i + 1), causes[i], pixels, threshold));
        var retry = Look("TRY AGAIN", ((Text[])Get("menuLines"))[0], pixels, threshold);
        var name = c.Name;

        report.Append("\ncase ").Append(number).Append(' ').Append(name).Append(" (").Append(c.Lines).Append(c.Lines == 1 ? " line" : " lines").Append("): ").Append(png).Append('\n');
        report.Append("  drawn at ").Append(render).Append("  [a 1080p screen's full size: ").Append(Verdict(fullScale)).Append("]\n");
        Judge(fullScale, name + ": not drawn at render scale 1 (" + render + ")");
        var linesOk = count == c.Lines && count == expected.Length;
        for (var i = 0; i < count && i < expected.Length; i++) linesOk &= causes[i].text == expected[i];
        report.Append("  lines: ");
        for (var i = 0; i < count; i++) report.Append(i > 0 ? " | " : "").Append('"').Append(causes[i].text).Append('"');
        if (count == 0) report.Append("none");
        report.Append("  [AlignedLines(").Append(monospaced ? "monospaced" : "not monospaced").Append("): ").Append(Verdict(linesOk)).Append("]\n");
        Judge(linesOk, name + ": the card's log lines are not the record's AlignedLines");
        var title = FrontRoomsLanguage.T("CAUGHT");
        var text = (string)typeof(FrontRooms3DGame).GetMethod("CaughtText", Statics).Invoke(null, new object[] { title, slots });
        var slotsOk = overlay != null && overlay.text == text && slots == count && action == (count == 0 ? 5 : 6 + count);
        report.Append("  game: log slots ").Append(slots).Append(", TRY AGAIN on overlayText line ").Append(action)
            .Append(", block width ").Append(F(width)).Append(" px  [overlayText as F3 writes it: ").Append(Verdict(slotsOk)).Append("]\n");
        Judge(slotsOk, name + ": overlayText or its slots differ from section F3");
        // Unity lays a row no shorter than the Text's own size: the card's rows keep their own sizes only at CaughtTextSize.
        var ownSize = (int)typeof(FrontRooms3DGame).GetField("CaughtTextSize", Statics).GetRawConstantValue();
        var sizeOk = overlay != null && overlay.fontSize == ownSize;
        report.Append("  overlayText's own size ").Append(overlay != null ? overlay.fontSize : -1).Append(" (CaughtTextSize ").Append(ownSize)
            .Append(", its smallest row)  [every row at its own size: ").Append(Verdict(sizeOk)).Append("]\n");
        Judge(sizeOk, name + ": overlayText is laid at " + (overlay != null ? overlay.fontSize : -1) + ", not CaughtTextSize " + ownSize);

        var all = new List<Line> { caught, subtitle, stats };
        all.AddRange(log);
        all.Add(retry);
        report.Append("  rows (y down; caps / ink / quads):");
        foreach (var line in all)
            report.Append("  ").Append(line.Name).Append(' ').Append(Span(line.CapsTop, line.CapsBottom)).Append(" / ").Append(Span(line.InkTop, line.InkBottom))
                .Append(" / ").Append(line.Laid ? F(line.QuadTop) + "-" + F(line.QuadBottom) : "-");
        report.Append('\n');
        foreach (var line in all)
            if (!line.Drawn)
            {
                Judge(false, name + ": " + line.Name + " was not found in the picture");
                return;
            }

        Gap(name, "subtitle -> stats", subtitle, stats, SpecSubtitleToStats, GapTolerance, "spec " + F(SpecSubtitleToStats) + " px of ink (line model " + F(ModelSubtitleToStats) + ", table 88)");
        if (log.Count > 0)
        {
            Gap(name, "stats -> log", stats, log[0], SpecStatsToLog, GapTolerance, "spec " + F(SpecStatsToLog));
            if (log.Count > 1)
            {
                var pitchOk = true;
                report.Append("  log pitch (caps foot to caps foot):");
                for (var i = 1; i < log.Count; i++)
                {
                    var pitch = log[i].CapsBottom - log[i - 1].CapsBottom;
                    var model = log[i].QuadBottom - log[i - 1].QuadBottom;
                    pitchOk &= Mathf.Abs(pitch - SpecPitch) <= PitchTolerance;
                    report.Append(' ').Append(pitch).Append(" (quads ").Append(F(model)).Append(')');
                }
                report.Append("  [spec ").Append(F(SpecPitch)).Append(", caps gap 17: ").Append(Verdict(pitchOk)).Append("]\n");
                Judge(pitchOk, name + ": the log's pitch is off " + F(SpecPitch));
            }
            Gap(name, "log -> TRY AGAIN", log[log.Count - 1], retry, SpecToTryAgain, GapTolerance, "spec " + F(SpecToTryAgain));
        }
        else Gap(name, "stats -> TRY AGAIN", stats, retry, SpecToTryAgain, GapTolerance, "spec " + F(SpecToTryAgain) + " (line model " + F(ModelNoLogToTryAgain) + ")");

        // The colon column: each log line's first colon, its cursor (the layout) and the middle of its ink (the picture).
        if (log.Count > 0)
        {
            var spreadInk = 0f;
            var first = float.NaN;
            report.Append("  colon x (px from the left; ink middle, layout cursor):");
            foreach (var line in log)
            {
                if (ColonAt(line, pixels, threshold, out var cursor, out var ink))
                {
                    if (float.IsNaN(first)) first = ink;
                    spreadInk = Mathf.Max(spreadInk, Mathf.Abs(ink - first));
                    report.Append("  ").Append(F(ink)).Append(" (").Append(F(cursor)).Append(')');
                }
                else report.Append("  none");
            }
            var aligned = log.Count < 2 || !monospaced || spreadInk <= ColonTolerance;
            report.Append("  [spread ").Append(F(spreadInk)).Append(log.Count < 2 ? ", one line: as it is" : monospaced ? ", one column" : ", not monospaced: as they are")
                .Append(": ").Append(Verdict(aligned)).Append("]\n");
            Judge(aligned, name + ": the colons are not in one column (spread " + F(spreadInk) + " px)");
            // The block: each line's Text as wide as the block and centred on the card's x.
            var rect = new Vector3[4];
            var lefts = new List<float>();
            var centre = 0f;
            foreach (var line in log)
            {
                line.Text.rectTransform.GetWorldCorners(rect);
                var a = RectTransformUtility.WorldToScreenPoint(captureCamera, rect[0]).x;
                var b = RectTransformUtility.WorldToScreenPoint(captureCamera, rect[2]).x;
                lefts.Add(a);
                centre = (a + b) * .5f;
            }
            var leftSpread = 0f;
            foreach (var left in lefts) leftSpread = Mathf.Max(leftSpread, Mathf.Abs(left - lefts[0]));
            var inkLeft = float.MaxValue;
            var inkRight = float.MinValue;
            foreach (var line in log)
            {
                inkLeft = Mathf.Min(inkLeft, line.Left);
                inkRight = Mathf.Max(inkRight, line.Right);
            }
            var centred = Mathf.Abs(centre - Width * .5f) <= CentreTolerance && leftSpread <= .5f;
            report.Append("  log block: rect left ").Append(F(lefts[0])).Append(" (spread ").Append(F(leftSpread)).Append("), rect centre ").Append(F(centre))
                .Append(", glyph quads ").Append(F(inkLeft)).Append("-").Append(F(inkRight)).Append("  [centred on ").Append(F(Width * .5f)).Append(": ")
                .Append(Verdict(centred)).Append("]\n");
            Judge(centred, name + ": the log block is not centred on the card (rect centre " + F(centre) + ")");
        }

        // The block, CAUGHT's caps top to TRY AGAIN's caps foot, against the screen centre (positive: above it).
        var capsAbove = Height * .5f - (caught.CapsTop + retry.CapsBottom + 1) * .5f;
        var inkAbove = Height * .5f - (caught.InkTop + retry.InkBottom + 1) * .5f;
        var quadAbove = Height * .5f - (caught.QuadTop + retry.QuadBottom) * .5f;
        var blockOk = Mathf.Abs(capsAbove - SpecBlockAbove) <= BlockTolerance;
        blockOffsets.Add(capsAbove);
        report.Append("  block: caps ").Append(caught.CapsTop).Append("-").Append(retry.CapsBottom + 1).Append(", ").Append(F(capsAbove)).Append(" px above the centre (ink ")
            .Append(F(inkAbove)).Append(", quads ").Append(F(quadAbove)).Append(")  [spec ").Append(F(SpecBlockAbove)).Append(" (section E's check read 13): ")
            .Append(Verdict(blockOk)).Append("]\n");
        Judge(blockOk, name + ": the block is " + F(capsAbove) + " px above the centre, not " + F(SpecBlockAbove));
    }

    // A gap, caps foot to caps top, three ways, judged on the caps.
    static void Gap(string name, string what, Line a, Line b, float spec, float tolerance, string specText)
    {
        var caps = b.CapsTop - a.CapsBottom - 1;
        var ink = b.InkTop - a.InkBottom - 1;
        var quads = b.QuadTop - a.QuadBottom;
        var ok = Mathf.Abs(caps - spec) <= tolerance;
        report.Append("  ").Append(what).Append(": caps ").Append(caps).Append(", ink ").Append(ink).Append(", quads ").Append(F(quads))
            .Append("  [").Append(specText).Append(": ").Append(Verdict(ok)).Append("]\n");
        Judge(ok, name + ": " + what + " is " + caps + " px, not " + F(spec));
    }

    static Line Look(string name, Text text, Color32[] pixels, float threshold)
    {
        var line = new Line { Name = name, Text = text };
        if (text == null || string.IsNullOrEmpty(text.text)) return line;
        var rt = text.rectTransform;
        var generator = new TextGenerator();
        line.Ppu = Mathf.Max(.01f, text.pixelsPerUnit);
        generator.Populate(text.text, text.GetGenerationSettings(rt.rect.size));
        var verts = generator.verts;
        if (verts.Count == 0) return line;
        var minX = float.MaxValue;
        var maxX = float.MinValue;
        var minY = float.MaxValue;
        var maxY = float.MinValue;
        for (var i = 0; i < verts.Count; i++)
        {
            var p = verts[i].position;
            minX = Mathf.Min(minX, p.x);
            maxX = Mathf.Max(maxX, p.x);
            minY = Mathf.Min(minY, p.y);
            maxY = Mathf.Max(maxY, p.y);
        }
        var topLeft = ScreenOf(rt, new Vector2(minX, maxY) / line.Ppu);
        var bottomRight = ScreenOf(rt, new Vector2(maxX, minY) / line.Ppu);
        line.Left = topLeft.x;
        line.QuadTop = topLeft.y;
        line.Right = bottomRight.x;
        line.QuadBottom = bottomRight.y;
        line.Chars = generator.GetCharactersArray();
        line.Laid = true;
        Rows(line, pixels, threshold);
        return line;
    }

    // A point of a Text's local space in the capture: px from the left, y down from the top.
    static Vector2 ScreenOf(RectTransform rt, Vector2 local)
    {
        var s = RectTransformUtility.WorldToScreenPoint(captureCamera, rt.TransformPoint(local));
        return new Vector2(s.x, Height - s.y);
    }

    // The line's rows of ink: the run of inked rows round its busiest row inside its quads (so a neighbour's ink, apart by a gap,
    // is never taken in), and inside it the cap band: the rows with at least CapsShare of the busiest row's ink.
    static void Rows(Line line, Color32[] pixels, float threshold)
    {
        var r0 = Mathf.Clamp(Mathf.FloorToInt(line.QuadTop) - 10, 0, Height - 1);
        var r1 = Mathf.Clamp(Mathf.CeilToInt(line.QuadBottom) + 10, 0, Height - 1);
        var x0 = Mathf.Clamp(Mathf.FloorToInt(line.Left) - 2, 0, Width - 1);
        var x1 = Mathf.Clamp(Mathf.CeilToInt(line.Right) + 2, 0, Width - 1);
        var counts = new int[r1 - r0 + 1];
        for (var r = r0; r <= r1; r++)
            for (var x = x0; x <= x1; x++)
                if (Dark(pixels, x, r, threshold)) counts[r - r0]++;
        var seed = -1;
        var best = 0;
        var s0 = Mathf.Clamp(Mathf.FloorToInt(line.QuadTop), r0, r1);
        var s1 = Mathf.Clamp(Mathf.CeilToInt(line.QuadBottom), r0, r1);
        for (var r = s0; r <= s1; r++)
            if (counts[r - r0] > best)
            {
                best = counts[r - r0];
                seed = r;
            }
        if (seed < 0) return;
        var top = seed;
        var bottom = seed;
        while (top - 1 >= r0 && counts[top - 1 - r0] > 0) top--;
        while (bottom + 1 <= r1 && counts[bottom + 1 - r0] > 0) bottom++;
        line.InkTop = top;
        line.InkBottom = bottom;
        var enough = Mathf.Max(1, Mathf.CeilToInt(best * CapsShare));
        for (var r = top; r <= bottom; r++)
            if (counts[r - r0] >= enough)
            {
                if (line.CapsTop < 0) line.CapsTop = r;
                line.CapsBottom = r;
            }
    }

    // The middle of the line's first colon's ink, inside its own advance cell on the cap rows, and its cursor (the layout).
    static bool ColonAt(Line line, Color32[] pixels, float threshold, out float cursor, out float ink)
    {
        cursor = 0f;
        ink = 0f;
        if (!line.Drawn || line.Chars == null) return false;
        var i = line.Text.text.IndexOfAny(ColonChars);
        if (i < 0 || i >= line.Chars.Length) return false;
        var rt = line.Text.rectTransform;
        var info = line.Chars[i];
        var a = ScreenOf(rt, new Vector2(info.cursorPos.x / line.Ppu, 0f)).x;
        var b = ScreenOf(rt, new Vector2((info.cursorPos.x + info.charWidth) / line.Ppu, 0f)).x;
        cursor = a;
        var left = -1;
        var right = -1;
        for (var x = Mathf.Max(0, Mathf.CeilToInt(a)); x <= Mathf.Min(Width - 1, Mathf.FloorToInt(b) - 1); x++)
            for (var r = line.CapsTop; r <= line.CapsBottom; r++)
                if (Dark(pixels, x, r, threshold))
                {
                    if (left < 0) left = x;
                    right = x;
                    break;
                }
        if (left < 0) return false;
        ink = (left + right + 1) * .5f;
        return true;
    }

    // Ink is darker than halfway from the wash (sampled at the corners) to the ink's #0A0A0A.
    static float Threshold(Color32[] pixels)
    {
        var wash = (Luminance(pixels[8 * Width + 8]) + Luminance(pixels[(Height - 9) * Width + Width - 9])) * .5f;
        return (wash + 10f) * .5f;
    }

    static float Luminance(Color32 c) => .2126f * c.r + .7152f * c.g + .0722f * c.b;

    // Row r counts from the image's top; GetPixels32 starts at its bottom row.
    static bool Dark(Color32[] pixels, int x, int r, float threshold) => Luminance(pixels[(Height - 1 - r) * Width + x]) < threshold;

    // ---------- the report and the end ----------

    static void Header()
    {
        report.Length = 0;
        report.Append("TR5 desktop caught card capture (FIX_CARD_VL217 section F3, the check of F5)\n");
        report.Append("when ").Append(DateTime.Now.ToString("yyyy-MM-dd HH:mm:ss", CultureInfo.InvariantCulture)).Append(", Unity ").Append(Application.unityVersion)
            .Append(", ").Append(ScenePath).Append(", ").Append(Width).Append(" x ").Append(Height).Append(" (canvas scale 1), language ")
            .Append(SessionState.GetString(LanguageKey, FrontRoomsLanguage.All[0].Code)).Append('\n');
        report.Append("spec: subtitle -> stats 89 px of ink (line model 92, table 88), stats -> log 34, log pitch 30.7 (caps gap 17), log (or stats) -> TRY AGAIN 58 ")
            .Append("(57.2 with no line in the line model), block 12.8 above the screen centre for 0-3 lines (section E's check read 13)\n");
        report.Append("measures: caps = rows with at least ").Append(F(CapsShare * 100f)).Append(" % of the line's busiest row (judged), ink = every inked row, quads = the game's text layout\n");
        report.Append("  (glyph boxes, as InkBand reads them; the stats' slashes reach about 1.2 px above its caps and 2.8 px below its baseline in ink and quads, not in caps)\n");
        report.Append("render: each picture at URP render scale 1 with no upscaler (as a screen draws its overlay canvas), the pipeline asset put back after it\n");
    }

    static void Done()
    {
        if (blockOffsets.Count > 1)
        {
            float low = float.MaxValue, high = float.MinValue;
            foreach (var b in blockOffsets)
            {
                low = Mathf.Min(low, b);
                high = Mathf.Max(high, b);
            }
            var steady = high - low <= BlockTolerance;
            report.Append("\nblock across the cases: ").Append(F(low)).Append(" to ").Append(F(high)).Append(" px above the centre  [re-centres (within ")
                .Append(F(BlockTolerance)).Append(" px): ").Append(Verdict(steady)).Append("]\n");
            Judge(steady, "the block moves " + F(high - low) + " px between the cases");
        }
        var verdict = findings.Count == 0
            ? "PASS: " + Cases.Length + " cases captured, every number within tolerance"
            : "FAIL: " + findings.Count + (findings.Count == 1 ? " finding" : " findings") + ": " + string.Join("; ", findings.ToArray());
        End(verdict);
    }

    static void Fail(string reason)
    {
        try
        {
            findings.Add(reason);
            if (stage == StageDone) return;
            End("FAIL: " + string.Join("; ", findings.ToArray()));
        }
        catch (Exception e)
        {
            Debug.LogError(Prefix + "could not finish cleanly: " + e.Message);
            SessionState.SetString(VerdictKey, "FAIL: " + reason);
            if (EditorApplication.isPlaying) EditorApplication.ExitPlaymode();
        }
    }

    // The end inside Play: the report written, the verdict kept for after the domain reload, the canvas back, Play left.
    static void End(string verdict)
    {
        stage = StageDone;
        try
        {
            WriteReport(verdict);
        }
        finally
        {
            SessionState.SetString(VerdictKey, verdict);
            FrontRoomsCurtainSilence.Set(silenceOwner, 0f);
            try
            {
                RestoreCanvas();
            }
            finally
            {
                if (EditorApplication.isPlaying) EditorApplication.ExitPlaymode();
            }
        }
    }

    static void WriteReport(string verdict)
    {
        Directory.CreateDirectory(OutDir);
        var text = "verdict: " + verdict + "\n" + report.ToString();
        File.WriteAllText(Path.Combine(OutDir, ReportName), text.Replace("\r\n", "\n"), new UTF8Encoding(false));
    }

    // Out of Play: the mute and the session keys put back; in batch mode, quit with the verdict.
    static void Finish(string verdict)
    {
        EditorApplication.update -= Watch;
        // Play is over: whatever a run cut short left of the capture camera and its target goes (the references died with Play).
        canvasSwitched = false;
        captureCamera = null;
        captureTarget = null;
        try
        {
            SweepLeftovers();
        }
        catch (Exception e)
        {
            Debug.LogWarning(Prefix + "could not sweep the capture camera: " + e.Message);
        }
        EditorUtility.audioMasterMute = SessionState.GetBool(MutedKey, false);
        var outDir = OutDir;
        SessionState.EraseBool(ActiveKey);
        SessionState.EraseString(OutKey);
        SessionState.EraseFloat(DeadlineKey);
        SessionState.EraseBool(PlayedKey);
        SessionState.EraseString(VerdictKey);
        SessionState.EraseBool(MutedKey);
        SessionState.EraseString(LanguageKey);
        var passed = verdict.StartsWith("PASS", StringComparison.Ordinal);
        var line = Prefix + verdict + " (" + Path.Combine(outDir, ReportName) + ")";
        if (passed) Debug.Log(line);
        else Debug.LogError(line);
        if (Application.isBatchMode) EditorApplication.Exit(passed ? 0 : 1);
    }

    static void Judge(bool ok, string finding)
    {
        if (!ok) findings.Add(finding);
    }

    static string Verdict(bool ok) => ok ? "ok" : "OFF";

    static string F(float v) => v.ToString("0.0", CultureInfo.InvariantCulture);

    static string Span(int a, int b) => a < 0 ? "-" : a + "-" + (b + 1);

    // ---------- the game's members (private: by reflection, as the record's tests reach them) ----------

    static FieldInfo Field(string name, bool isStatic)
    {
        var field = typeof(FrontRooms3DGame).GetField(name, isStatic ? Statics : Members);
        if (field == null) throw new MissingMemberException("FrontRooms3DGame", name);
        return field;
    }

    static object Get(string name) => Field(name, false).GetValue(game);

    static void Set(string name, object value) => Field(name, false).SetValue(game, value);

    static object Prop(string name)
    {
        var property = typeof(FrontRooms3DGame).GetProperty(name, Members);
        if (property == null) throw new MissingMemberException("FrontRooms3DGame", name);
        return property.GetValue(game, null);
    }

    static void Call(string name, params object[] args)
    {
        var method = typeof(FrontRooms3DGame).GetMethod(name, Members);
        if (method == null) throw new MissingMemberException("FrontRooms3DGame", name);
        method.Invoke(game, args.Length == 0 ? null : args);
    }

    static Type PhaseType
    {
        get
        {
            var type = typeof(FrontRooms3DGame).GetNestedType("Phase", BindingFlags.NonPublic | BindingFlags.Public);
            if (type == null) throw new MissingMemberException("FrontRooms3DGame", "Phase");
            return type;
        }
    }

    static object PhaseValue(string name) => Enum.Parse(PhaseType, name);

    static string PhaseName() => Get("phase").ToString();
}
