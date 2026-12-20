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
/// The HUD's centred content frame (FrontRooms3DGame.HudContentFrame; Red 2026-12-11 22:5x in the map line's chat, with a 32:9 shot
/// of the settings sheet: a "Centered Content Container", so that on a very wide view the content stops flying to the screen's
/// edges) captured for review. The game's own HUD, built by the game in Play on the game scene, drawn through this tool's camera
/// at 1920 x 1080, 1920 x 1200, 2560 x 1080 and 3840 x 1080 over a plain mid-grey, in three states:
///   play    the key panel holding a key (the key HUD's harness override, FrontRoomsKeyHud.EditorHeldOverride), a prompt under the
///           crosshair, a flash line (the game's own Flash), and, for the picture only, the threat readout and one caption line
///           (both off by default: FrontRoomsSettings.RelayReadout and Captions; the room label is out of play since A88 and stays
///           hidden, its rect listed);
///   sheet   the pause, which opens the desktop settings sheet (the settings menu line's; it reads the frame for its content);
///   caught  the caught card with a three-line alarm log.
/// Each picture is saved as it is and as a copy with the frame's outline dashed in cyan, and listed: the frame's rect, every
/// piece of the HUD in the frame (each child of the frame and of its twin in 'Menu', and the key HUD's card), and the
/// full-screen layers, in px (x from the left, y down from the top). Judged: the frame on HudFramePixels' pixels and on the
/// raised phone's own right edge (FrontRoomsPhoneView.DeskRight) to 0.05 px; the frame the whole picture at 16:9 and 16:10; its
/// twin in 'Menu' the same rect; every piece inside the frame; at 2560 x 1080 and 3840 x 1080 every piece where 1920 x 1080 has
/// it, moved by the frame's left edge (the frame shows the 16:9 layout); the paper wash and the key HUD's panel root on the whole
/// picture. PASS when every picture was made and every check holds.
///
/// How: as FrontRoomsCaughtCardCapture does (its 1080p canvas, its camera, its silence): Play without the autopilot, the title's
/// start pressed (RequestTitleStart), then the HUD canvas moved to Screen Space - Camera through a camera of its own that renders
/// into a target of each size, the canvas's scale set as the game's CanvasScaler would set it for that size (reference
/// 1920 x 1080, match 1 above 16:9, 0.5 otherwise: UpdateHudMatch); the game lays its frame for the target's size itself
/// (HudPixels reads the canvas's camera), called once here so the size lands at once. Each render at URP render scale 1 with no
/// upscaler, the pipeline asset put back at once. The camera lives in Play's DontDestroyOnLoad scene; what a run cut short leaves
/// is swept by name. The desktop HUD only: with the touch preview on or a handheld forced the run stops and says why.
///
/// Silent (rule 24): the Editor's audio mute is on for the run (FMOD's master bus follows it) and the game's silence hold
/// (FrontRoomsCurtainSilence) is held every frame; the mute is put back as it was. Restores what it changes: the canvas (render
/// mode, camera, plane, scaler), the key HUD's harness override, the pipeline asset's scale. Never saves a scene or an asset,
/// never touches PlayerPrefs (the events CSV's session is set before the run, the CSV goes to the project's Temp folder); the
/// language is English (FrontRoomsLanguage.PreviewForTest: nothing is saved). Bounded: -captureTimeout seconds (600 by default),
/// then it writes what it has, leaves Play and, in batch mode, quits with 0 on PASS and 1 otherwise.
/// Run: the menu FrontRooms/Map/Capture HUD content frame, or a batch Editor WITH graphics (no -nographics, no -quit):
///   Unity -batchmode -projectPath CLONE -executeMethod FrontRoomsHudFrameCapture.RunBatch -captureOut DIR -logFile LOG
/// (without -captureOut: CLONE/Verification/hud-frame). Out: NN_state_WxH.png, NN_state_WxH_frame.png and hud_frame_report.txt.
/// Editor script: ASCII, no tuples.
/// </summary>
[InitializeOnLoad]
public static class FrontRoomsHudFrameCapture
{
    const string ScenePath = "Assets/Scenes/FrontRooms3D.unity";
    const string ActiveKey = "FrontRooms.HudFrameCapture.Active";
    const string OutKey = "FrontRooms.HudFrameCapture.Out";
    const string DeadlineKey = "FrontRooms.HudFrameCapture.Deadline";
    const string PlayedKey = "FrontRooms.HudFrameCapture.Played";
    const string VerdictKey = "FrontRooms.HudFrameCapture.Verdict";
    const string MutedKey = "FrontRooms.HudFrameCapture.WasMuted";
    const string Prefix = "[HudFrameCapture] ";
    const string ReportName = "hud_frame_report.txt";
    // The capture camera's holder and its target, by name: a capture cut short is swept by them (SweepLeftovers).
    const string CameraName = "HUD frame capture camera", TargetName = "HUD frame capture";
    const float DefaultTimeout = 600f;
    const BindingFlags Members = BindingFlags.NonPublic | BindingFlags.Public | BindingFlags.Instance;
    const BindingFlags Statics = BindingFlags.NonPublic | BindingFlags.Public | BindingFlags.Static;
    const string Dot = "\u00B7";
    // The tolerances: the frame against its rule (whole px, through float shares), a piece inside it or where 1080p has it.
    const float FrameTolerance = .05f, PieceTolerance = .5f;
    // The ground: a plain mid-grey, so the paper type with its keyline, the yellow and the paper wash all read.
    static readonly Color Ground = new Color(.4f, .4f, .4f, 1f);
    // The frame's outline in the review copies: dashed cyan, 2 px inside the frame's edges, 10 px on and 6 off.
    static readonly Color32 Outline = new Color32(0, 229, 255, 255);
    const int DashOn = 10, DashOff = 6, OutlineWidth = 2;

    // The views: 16:9, 16:10 (the frame is the whole picture), 21:9 and 32:9 (the centred 16:9).
    static readonly Vector2Int[] Views = { new Vector2Int(1920, 1080), new Vector2Int(1920, 1200), new Vector2Int(2560, 1080), new Vector2Int(3840, 1080) };
    static readonly string[] States = { "play", "sheet", "caught" };

    // The stages of the run inside Play mode.
    const int StageTitle = 0, StageMap = 1, StageState = 2, StageSize = 3, StageSettle = 4, StageShoot = 5, StageDone = 6;

    // The run's state inside Play mode (entering Play reloads the domain, so it starts fresh there; Run resets it too).
    static FrontRooms3DGame game;
    static int stage, stageFrame, stateIndex, viewIndex, shotNumber, settleFrames;
    static double stageAt;
    static bool stateEntered, stateSkipped;
    static Canvas canvas;
    static CanvasScaler scaler;
    static RenderMode canvasMode;
    static Camera canvasCamera, captureCamera;
    static float canvasPlane;
    static bool canvasSwitched, keyOverride;
    static RenderTexture captureTarget;
    static readonly StringBuilder report = new StringBuilder();
    static readonly List<string> findings = new List<string>();
    // Each piece's rect at 1920 x 1080 in the state being shot (px, y up), by its path: the later views compare with it.
    static readonly Dictionary<string, Rect> at1080 = new Dictionary<string, Rect>();
    static readonly object silenceOwner = new object();
    static readonly Vector3[] corners = new Vector3[4];

    // Entering and leaving Play reload the domain; this re-attaches the watcher while a capture runs.
    static FrontRoomsHudFrameCapture()
    {
        if (!SessionState.GetBool(ActiveKey, false)) return;
        EditorApplication.update -= Watch;
        EditorApplication.update += Watch;
    }

    [MenuItem("FrontRooms/Map/Capture HUD content frame")]
    public static void Run()
    {
        if (EditorApplication.isPlayingOrWillChangePlaymode)
        {
            Debug.LogError(Prefix + "leave Play mode first: the capture enters Play itself.");
            if (Application.isBatchMode) EditorApplication.Exit(1);
            return;
        }
        // The desktop HUD only: with the touch preview on, Play builds the handheld HUD, whose frame is the canvas itself.
        if (!Application.isBatchMode && FrontRoomsHandheld.EditorPreviewRequested)
        {
            Debug.LogError(Prefix + "turn off FrontRooms 3D/Mobile/Touch preview in Play Mode first: this capture checks the desktop HUD's frame.");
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
        stateIndex = 0;
        viewIndex = 0;
        shotNumber = 0;
        settleFrames = 0;
        stateEntered = stateSkipped = false;
        canvas = null;
        scaler = null;
        canvasCamera = captureCamera = null;
        canvasSwitched = keyOverride = false;
        captureTarget = null;
        report.Length = 0;
        findings.Clear();
        at1080.Clear();
    }

    static string OutDir => SessionState.GetString(OutKey, Path.Combine(Directory.GetParent(Application.dataPath).FullName, "Verification", "hud-frame"));

    // -captureOut DIR, else the project's Verification/hud-frame.
    static string OutArgument()
    {
        var args = Environment.GetCommandLineArgs();
        for (var i = 0; i < args.Length - 1; i++)
            if (string.Equals(args[i], "-captureOut", StringComparison.OrdinalIgnoreCase)) return Path.GetFullPath(args[i + 1]);
        return Path.Combine(Directory.GetParent(Application.dataPath).FullName, "Verification", "hud-frame");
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
                Fail("timed out in stage " + stage + " (" + States[Mathf.Min(stateIndex, States.Length - 1)] + ", view " + (viewIndex + 1) + ")");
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
            if (stage == StageDone) return;
        }
        if (stage == StageTitle) TitleStep();
        else if (stage == StageMap) MapStep();
        else if (stage == StageState) StateStep();
        else if (stage == StageSize) SizeStep();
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
        // The handheld layer draws its own HUD on the canvas itself (no frame): nothing to capture here.
        if (FrontRoomsHandheld.Active)
        {
            Fail("the handheld layer is on (the touch preview or a forced device): the handheld HUD has no content frame of its own");
            return;
        }
        // The events CSV's session number set here, so the run never reads or writes PlayerPrefs for it; the CSV itself goes to
        // the project's Temp folder (SaveEvents writes eventsFile), neither the player's data folder nor the output.
        var session = Field("eventsSession", true);
        if ((int)session.GetValue(null) <= 0) session.SetValue(null, 1);
        var temp = Path.Combine(Directory.GetParent(Application.dataPath).FullName, "Temp");
        Directory.CreateDirectory(temp);
        Set("eventsFile", Path.Combine(temp, "hud_frame_capture_events.csv"));
        if (FrontRoomsLanguage.Current != FrontRoomsLanguage.All[0]) FrontRoomsLanguage.PreviewForTest(FrontRoomsLanguage.All[0]);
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

    // Map play: a lost focus in batch mode can pause the game, so a pause is resumed; then the canvas goes to the capture and
    // the play state's own parts are set: a flash line for the whole run, and a key in the key panel.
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
        Call("Flash", FrontRoomsLanguage.T("GLASS BROKEN  /  WALK INTO THE FRAME TO CLIMB THROUGH"), 600f);
        // The key HUD's harness: a stair key held (its card in the key panel), and its own aim at nothing, so the prompt under
        // the crosshair is the map's line the picture sets (ForcePlayParts), never a line of its own over it.
        FrontRoomsKeyHud.EditorHeldStairId = FrontRoomsKeyHud.StubIdentity(new GridCoord(2, 3), 0);
        FrontRoomsKeyHud.EditorHeldStairShow = true;
        FrontRoomsKeyHud.EditorHeldDoorShow = false;
        FrontRoomsKeyHud.EditorHeldOverride = true;
        FrontRoomsKeyHud.EditorAim = FrontRoomsKeyHud.Aim.None;
        FrontRoomsKeyHud.EditorAimText = null;
        FrontRoomsKeyHud.EditorAimHaveKey = false;
        FrontRoomsKeyHud.EditorAimOverride = true;
        keyOverride = true;
        stateIndex = 0;
        stateEntered = false;
        Next(StageState);
    }

    // A state: entered once, then held until it is at rest; the views follow.
    static void StateStep()
    {
        var state = States[stateIndex];
        // English, whatever the run's settings dressed it to meanwhile (a preview: nothing is saved).
        if (FrontRoomsLanguage.Current != FrontRoomsLanguage.All[0]) FrontRoomsLanguage.PreviewForTest(FrontRoomsLanguage.All[0]);
        var phase = PhaseName();
        if (state == "play")
        {
            if (phase == "Paused")
            {
                Call("ResumeFromPause");
                return;
            }
            if (phase != "Playing" || Since() < 1.2d) return;
        }
        else if (state == "sheet")
        {
            if (!stateEntered)
            {
                stateEntered = true;
                stateSkipped = (Get("desktopSettings") as FrontRoomsDesktopSettingsView) == null;
                if (!stateSkipped && phase == "Playing") Call("SetPhase", PhaseValue("Paused"));
            }
            if (!stateSkipped)
            {
                if (PhaseName() != "Paused" || !(bool)Get("displaySettingsOpen"))
                {
                    if (Since() > 5d) Judge(false, "the pause did not open the desktop settings sheet in 5 s");
                    else return;
                }
                else if (Since() < 1.5d) return;
            }
        }
        else
        {
            if (!stateEntered)
            {
                // Back to play first (the pause's sheet closes with it), then the catch, filed with a three-line alarm log.
                if (phase == "Paused")
                {
                    Call("CloseSettings");
                    stageAt = EditorApplication.timeSinceStartup;
                    return;
                }
                if (phase != "Playing" || Since() < .6d) return;
                stateEntered = true;
                Set("caughtCause", Filed());
                Call("End");
                if (PhaseName() != "Caught")
                {
                    Fail("End() did not open the caught card (phase " + PhaseName() + ")");
                    return;
                }
                stageAt = EditorApplication.timeSinceStartup;
                return;
            }
            var rest = (bool)Get("cardAtRest");
            if (!(rest && Since() >= .8d) && Since() < 4d) return;
            if (!rest) Judge(false, "caught: the card's deal was not at rest after 4 s (captured anyway)");
        }
        viewIndex = 0;
        at1080.Clear();
        report.Append("\n== ").Append(state).Append(stateSkipped && state == "sheet" ? " (skipped: no desktop settings sheet)" : "").Append(" ==\n");
        if (state == "sheet" && stateSkipped) NextState();
        else Next(StageSize);
    }

    static void NextState()
    {
        stateIndex++;
        stateEntered = stateSkipped = false;
        if (stateIndex < States.Length) Next(StageState);
        else Done();
    }

    // A view: the target and the canvas's scale for it, the game's frames laid for it at once, the cards laid again.
    static void SizeStep()
    {
        var view = Views[viewIndex];
        UseTarget(view);
        Call("UpdateHudMatch");
        Canvas.ForceUpdateCanvases();
        Call("LayoutDesktopMenu");
        settleFrames = 0;
        Next(StageSettle);
    }

    // Three frames at least (the game's Update and LateUpdate lay the frame, the key HUD's card and the canvas for the size),
    // then until the canvas stands on the target's pixels (30 frames at most). An open settings sheet is laid again for the new
    // width then (in the game a new screen size does it; here the screen stays the batch Editor's) and given 0.6 s to settle.
    static void SettleStep()
    {
        // A lost focus in batch mode can pause the play state's run: back to play, and the view settles again.
        if (States[stateIndex] == "play" && PhaseName() == "Paused")
        {
            Call("ResumeFromPause");
            settleFrames = 0;
            Next(StageSettle);
            return;
        }
        if (Time.frameCount - stageFrame < 3 || Since() < .15d) return;
        var view = Views[viewIndex];
        var rect = ((RectTransform)canvas.transform).rect;
        var laid = Mathf.Abs(rect.width * canvas.scaleFactor - view.x) < .5f && Mathf.Abs(rect.height * canvas.scaleFactor - view.y) < .5f;
        if (!laid && Time.frameCount - stageFrame < 30) return;
        if (settleFrames == 0)
        {
            settleFrames = 1;
            if (!laid) Judge(false, States[stateIndex] + " " + view.x + "x" + view.y + ": the canvas is " + F(rect.width * canvas.scaleFactor) + " x "
                + F(rect.height * canvas.scaleFactor) + " px after 30 frames");
            var sheet = Get("desktopSettings") as FrontRoomsDesktopSettingsView;
            if (sheet != null && (bool)Get("displaySettingsOpen"))
            {
                Call("UpdateHudMatch");
                sheet.Refresh();
                settleFrames = 2;
                stageAt = EditorApplication.timeSinceStartup;
                return;
            }
        }
        if (settleFrames == 2 && Since() < .6d) return;
        // The play HUD fades in over 0.9 s after a pause (GameplayHudFadeSeconds): the picture waits for it (3 s at most).
        if (States[stateIndex] == "play" && (float)Get("gameplayHudAlpha") < 1f && Since() < 3d) return;
        Next(StageShoot);
    }

    static void ShootStep()
    {
        Shoot(States[stateIndex], Views[viewIndex]);
        viewIndex++;
        if (viewIndex < Views.Length) Next(StageSize);
        else NextState();
    }

    static FrontRoomsCaughtCause Filed()
    {
        var record = new FrontRoomsCaughtCause();
        record.BeginVisit(new FrontRoomsRelayCall(Vector3.zero, 0, FrontRoomsRelayCallCause.Device, true, false, 20f, null, FrontRoomsCaughtCause.GlassDeviceId));
        record.Catch(FrontRoomsCaughtHow.Sight, true);
        return record;
    }

    // ---------- the canvas through the capture camera ----------

    // The HUD canvas drawn by the capture camera (Screen Space - Camera), its scaler off: each view sets its target and scale.
    static bool SwitchCanvas()
    {
        canvas = (Canvas)Get("hudCanvas");
        if (canvas == null) return false;
        scaler = canvas.GetComponent<CanvasScaler>();
        canvasMode = canvas.renderMode;
        canvasCamera = canvas.worldCamera;
        canvasPlane = canvas.planeDistance;
        SweepLeftovers();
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
        captureCamera.backgroundColor = Ground;
        captureCamera.cullingMask = ~0;
        captureCamera.allowHDR = false;
        captureCamera.allowMSAA = false;
        captureCamera.depth = -100f;
        UseTarget(Views[0]);
        if (scaler != null) scaler.enabled = false;
        canvas.renderMode = RenderMode.ScreenSpaceCamera;
        canvas.worldCamera = captureCamera;
        canvas.planeDistance = 1f;
        canvas.scaleFactor = GameScale(Views[0]);
        canvasSwitched = true;
        foreach (var graphic in canvas.GetComponentsInChildren<Graphic>(true)) graphic.SetAllDirty();
        Canvas.ForceUpdateCanvases();
        return true;
    }

    // A new target of the view's size for the capture camera, and the canvas's scale for it.
    static void UseTarget(Vector2Int view)
    {
        var old = captureTarget;
        captureTarget = new RenderTexture(view.x, view.y, 24, RenderTextureFormat.ARGB32) { name = TargetName };
        captureTarget.Create();
        captureCamera.targetTexture = captureTarget;
        if (old != null)
        {
            old.Release();
            UnityEngine.Object.DestroyImmediate(old);
        }
        if (canvasSwitched)
        {
            canvas.scaleFactor = GameScale(view);
            canvas.worldCamera = captureCamera;
        }
    }

    // The scale the game's CanvasScaler gives a screen of the view (ScaleWithScreenSize, reference 1920 x 1080, match 1 above
    // 16:9 and 0.5 otherwise, as FrontRooms3DGame.UpdateHudMatch sets it): 2 ^ lerp(log2(w / 1920), log2(h / 1080), match).
    static float GameScale(Vector2Int view)
    {
        var match = (long)view.x * 9 > (long)view.y * 16 ? 1f : .5f;
        return Mathf.Pow(2f, Mathf.Lerp(Mathf.Log(view.x / 1920f, 2f), Mathf.Log(view.y / 1080f, 2f), match));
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
        // The game lays its frame for the screen again (the canvas's camera is gone).
        if (game != null) Call("UpdateHudMatch");
    }

    // The key HUD's harness overrides back off (the game passes the held keys and the aim again).
    static void RestoreKeyHud()
    {
        if (!keyOverride) return;
        keyOverride = false;
        FrontRoomsKeyHud.EditorHeldOverride = false;
        FrontRoomsKeyHud.EditorHeldStairShow = false;
        FrontRoomsKeyHud.EditorHeldDoorShow = false;
        FrontRoomsKeyHud.EditorHeldStairId = default(FrontRoomsKeyHud.Identity);
        FrontRoomsKeyHud.EditorHeldDoorId = default(FrontRoomsKeyHud.Identity);
        FrontRoomsKeyHud.EditorAimOverride = false;
        FrontRoomsKeyHud.EditorAim = FrontRoomsKeyHud.Aim.None;
        FrontRoomsKeyHud.EditorAimText = null;
        FrontRoomsKeyHud.EditorAimHaveKey = false;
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

    // ---------- the picture ----------

    // The play state's parts the game shows only on its own cue, set on the frame drawn (the game's next Update takes them back):
    // a prompt under the crosshair (the map's own line, a door's), the threat readout (off by default), one caption line.
    static List<string> ForcePlayParts()
    {
        var forced = new List<string>();
        var prompt = Get("promptText") as Text;
        if (prompt != null)
        {
            prompt.text = (string)CallR("DisplayPrompt", "E  " + Dot + "  OPEN DOOR");
            forced.Add("the prompt \"" + prompt.text + "\"");
        }
        var threat = Get("threatPanel") as GameObject;
        var state = Get("threatStateText") as Text;
        var distance = Get("distanceText") as Text;
        if (threat != null && state != null && distance != null)
        {
            state.text = "IT  /  HUNT";
            distance.text = "IT  23 M  /  TIER 2";
            threat.SetActive(true);
            forced.Add("the threat readout (off by default)");
        }
        var caption = Get("captionPanel") as GameObject;
        var captionText = Get("captionText") as Text;
        if (caption != null && captionText != null)
        {
            captionText.text = "<color=#F4F1E8FF>[DOOR BLOWS  " + Dot + "  LEFT]</color>";
            ((RectTransform)caption.transform).sizeDelta = new Vector2(920f, 48f);
            captionText.rectTransform.sizeDelta = new Vector2(880f, 108f);
            caption.SetActive(true);
            forced.Add("one caption line (CAPTIONS may be off)");
        }
        // The key in the key panel is the key HUD's card (its harness override); without the key HUD (no vector shader) the map's
        // own panel shows a key only outside the start rooms, so the picture has none.
        forced.Add((Get("keyHud") as FrontRoomsKeyHud) != null ? "a stair key in the key panel (the key HUD's harness)" : "no key HUD: no key in the panel");
        return forced;
    }

    static void Shoot(string state, Vector2Int view)
    {
        shotNumber++;
        var forced = state == "play" ? ForcePlayParts() : new List<string>();
        Canvas.ForceUpdateCanvases();
        // URP gives a game camera the pipeline asset's render scale and runs FSR or STP even at 100 %; a screen draws its overlay
        // canvas after both, at full size. So this render is made at scale 1 with no upscaler, and the asset put back at once.
        var urp = UnityEngine.Rendering.GraphicsSettings.currentRenderPipeline as UnityEngine.Rendering.Universal.UniversalRenderPipelineAsset;
        var scaleWas = urp != null ? urp.renderScale : 1f;
        var filterWas = urp != null ? urp.upscalingFilter : UnityEngine.Rendering.Universal.UpscalingFilterSelection.Auto;
        try
        {
            if (urp != null)
            {
                urp.renderScale = 1f;
                urp.upscalingFilter = UnityEngine.Rendering.Universal.UpscalingFilterSelection.Auto;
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
        var image = new Texture2D(view.x, view.y, TextureFormat.RGB24, false);
        image.ReadPixels(new Rect(0, 0, view.x, view.y), 0, 0);
        image.Apply();
        RenderTexture.active = previous;
        var stem = shotNumber.ToString("00", CultureInfo.InvariantCulture) + "_" + state + "_" + view.x + "x" + view.y;
        File.WriteAllBytes(Path.Combine(OutDir, stem + ".png"), image.EncodeToPNG());
        var frame = ScreenRect((RectTransform)Prop("HudContentFrame"));
        // The review copy in RGBA32 (SetPixels32's own format), every pixel opaque as read.
        var pixels = image.GetPixels32();
        UnityEngine.Object.Destroy(image);
        DashedFrame(pixels, view, frame);
        var copy = new Texture2D(view.x, view.y, TextureFormat.RGBA32, false);
        copy.SetPixels32(pixels);
        copy.Apply();
        File.WriteAllBytes(Path.Combine(OutDir, stem + "_frame.png"), copy.EncodeToPNG());
        UnityEngine.Object.Destroy(copy);
        List(state, view, stem, frame, forced);
        WriteReport("RUNNING: " + shotNumber + " of " + (States.Length * Views.Length) + " pictures");
    }

    // The frame's outline in the copy: 2 px inside each edge, dashed, so the edge pixels it marks stay the frame's.
    static void DashedFrame(Color32[] pixels, Vector2Int view, Rect frame)
    {
        var x0 = Mathf.Clamp(Mathf.RoundToInt(frame.xMin), 0, view.x - 1);
        var x1 = Mathf.Clamp(Mathf.RoundToInt(frame.xMax) - 1, 0, view.x - 1);
        var y0 = Mathf.Clamp(Mathf.RoundToInt(frame.yMin), 0, view.y - 1);
        var y1 = Mathf.Clamp(Mathf.RoundToInt(frame.yMax) - 1, 0, view.y - 1);
        for (var k = 0; k < OutlineWidth; k++)
        {
            for (var y = y0; y <= y1; y++)
            {
                if ((y - y0) % (DashOn + DashOff) >= DashOn) continue;
                Mark(pixels, view, x0 + k, y);
                Mark(pixels, view, x1 - k, y);
            }
            for (var x = x0; x <= x1; x++)
            {
                if ((x - x0) % (DashOn + DashOff) >= DashOn) continue;
                Mark(pixels, view, x, y0 + k);
                Mark(pixels, view, x, y1 - k);
            }
        }
    }

    // GetPixels32's rows start at the bottom, as the canvas's px do (y up).
    static void Mark(Color32[] pixels, Vector2Int view, int x, int y)
    {
        if (x < 0 || y < 0 || x >= view.x || y >= view.y) return;
        pixels[y * view.x + x] = Outline;
    }

    // ---------- the listing and the checks ----------

    static void List(string state, Vector2Int view, string stem, Rect frame, List<string> forced)
    {
        var whole = new Rect(0f, 0f, view.x, view.y);
        var rule = FrontRooms3DGame.HudFramePixels(view.x, view.y);
        var name = state + " " + view.x + "x" + view.y;
        report.Append("\n").Append(stem).Append(".png (and _frame.png, the frame dashed in cyan): canvas scale ").Append(canvas.scaleFactor.ToString("0.####", CultureInfo.InvariantCulture))
            .Append(", ").Append(F(((RectTransform)canvas.transform).rect.width)).Append(" x ").Append(F(((RectTransform)canvas.transform).rect.height)).Append(" units\n");
        if (forced.Count > 0) report.Append("  set for the picture: ").Append(string.Join(", ", forced.ToArray())).Append('\n');
        // The frame: the rule's pixels, the phone's own right edge, the whole picture at 16:9 and 16:10.
        var onRule = Near(frame.xMin, rule.xMin, FrameTolerance) && Near(frame.xMax, rule.xMax, FrameTolerance) && Near(frame.yMin, 0f, FrameTolerance)
            && Near(frame.yMax, view.y, FrameTolerance);
        report.Append("  frame ").Append(Px(frame, view)).Append("  [HudFramePixels ").Append(rule.xMin).Append("-").Append(rule.xMax).Append(": ").Append(Verdict(onRule)).Append("]");
        Judge(onRule, name + ": the frame " + Px(frame, view) + " is not on HudFramePixels' " + rule.xMin + "-" + rule.xMax);
        var deskRight = typeof(FrontRoomsPhoneView).GetMethod("DeskRight", Statics);
        if (deskRight != null)
        {
            var phone = (float)deskRight.Invoke(null, new object[] { new Vector2(view.x, view.y), new Rect(0f, 0f, view.x, view.y) });
            var withPhone = Near(frame.xMax, phone, FrameTolerance);
            report.Append("  [the raised phone's right edge ").Append(F(phone)).Append(": ").Append(Verdict(withPhone)).Append("]");
            Judge(withPhone, name + ": the frame's right edge " + F(frame.xMax) + " is not the phone's " + F(phone));
        }
        else report.Append("  [FrontRoomsPhoneView.DeskRight not found: the phone's edge not compared]");
        report.Append('\n');
        if (rule.xMin == 0)
        {
            var isWhole = SameRect(frame, whole, FrameTolerance);
            report.Append("  16:9 or narrower: the frame is the whole picture  [").Append(Verdict(isWhole)).Append("]\n");
            Judge(isWhole, name + ": the frame is not the whole picture");
        }
        var menuFrame = Get("menuFrame") as RectTransform;
        if (menuFrame != null)
        {
            var twin = SameRect(ScreenRect(menuFrame), frame, FrameTolerance);
            report.Append("  'Menu content frame' ").Append(Px(ScreenRect(menuFrame), view)).Append("  [the frame's rect: ").Append(Verdict(twin)).Append("]\n");
            Judge(twin, name + ": 'Menu content frame' is not the frame's rect");
        }
        // The pieces: each child of the frame and of its twin, the key HUD's card, a few inner lines.
        var hudFrame = (RectTransform)Prop("HudContentFrame");
        report.Append("  in the frame (x from the left, y down from the top, w x h; * hidden now):\n");
        var compare = view.y == 1080 && view.x != 1920;
        for (var i = 0; i < hudFrame.childCount; i++) Piece(name, view, frame, hudFrame.GetChild(i) as RectTransform, compare);
        // Inner lines by their names, one level at a time (the HUD's names hold " / ", which Transform.Find reads as a path).
        Piece(name, view, frame, Child(hudFrame, "HUD / Crosshair", "Key prompt"), compare);
        Piece(name, view, frame, Child(hudFrame, "HUD / Crosshair", "KeyHud / Crosshair"), compare);
        Piece(name, view, frame, Child(hudFrame, "Context panel", "Context"), compare);
        Piece(name, view, frame, Child(hudFrame, "Threat typography", "Threat state"), compare);
        Piece(name, view, frame, Child(hudFrame, "HUD / Captions", "Captions"), compare);
        var root = canvas.transform;
        Piece(name, view, frame, Child(root, "KeyHud / Panel", "Content"), compare);
        Piece(name, view, frame, Child(root, "KeyHud / Panel", "Glyph"), compare);
        if (menuFrame != null)
            for (var i = 0; i < menuFrame.childCount; i++) Piece(name, view, frame, menuFrame.GetChild(i) as RectTransform, compare);
        // The full-screen layers: they stay on the canvas and cover the picture.
        report.Append("  on the canvas (full-screen):\n");
        foreach (var path in new[] { "Menu", "KeyHud / Panel" })
        {
            var layer = Child(root, path);
            if (layer == null) continue;
            var r = ScreenRect(layer);
            var covers = SameRect(r, whole, FrameTolerance);
            report.Append("    ").Append(Label(layer, path)).Append(' ').Append(Px(r, view)).Append("  [the whole picture: ").Append(Verdict(covers)).Append("]\n");
            Judge(covers, name + ": " + path + " does not cover the picture (" + Px(r, view) + ")");
        }
        var sheetRoot = Child(root, "Settings sheet (desktop)");
        if (sheetRoot != null)
            report.Append("    ").Append(Label(sheetRoot, "Settings sheet (desktop)")).Append(' ').Append(Px(ScreenRect(sheetRoot), view))
                .Append("  (the settings menu line's: its root stands in the frame, its frost, veil and backing reach the edges)\n");
    }

    // One piece: its rect, inside the frame, and on 21:9 and 32:9 where 1920 x 1080 had it, moved by the frame's left edge.
    static void Piece(string name, Vector2Int view, Rect frame, RectTransform rt, bool compare)
    {
        if (rt == null) return;
        var path = PathUnder(rt);
        var r = ScreenRect(rt);
        var inside = Inside(r, frame, PieceTolerance);
        report.Append("    ").Append(Label(rt, path)).Append(' ').Append(Px(r, view)).Append("  [in the frame: ").Append(Verdict(inside)).Append(']');
        Judge(inside, name + ": " + path + " " + Px(r, view) + " stands outside the frame " + Px(frame, view));
        if (view.x == 1920 && view.y == 1080) at1080[path] = r;
        else if (compare)
        {
            Rect was;
            if (at1080.TryGetValue(path, out was))
            {
                var moved = new Rect(was.x + frame.xMin, was.y, was.width, was.height);
                var same = SameRect(r, moved, PieceTolerance);
                report.Append("  [1920 x 1080's place + ").Append(F(frame.xMin)).Append(": ").Append(Verdict(same)).Append(']');
                Judge(same, name + ": " + path + " " + Px(r, view) + " is not 1920 x 1080's " + Px(was, Views[0]) + " moved by " + F(frame.xMin));
            }
        }
        report.Append('\n');
    }

    // A descendant by its exact names, one level each (null when one is missing).
    static RectTransform Child(Transform t, params string[] names)
    {
        foreach (var name in names)
        {
            Transform found = null;
            for (var i = 0; t != null && i < t.childCount && found == null; i++)
                if (t.GetChild(i).name == name) found = t.GetChild(i);
            t = found;
        }
        return t as RectTransform;
    }

    // A piece's path under the canvas, the frames' names included (the same piece's key in every view).
    static string PathUnder(Transform t)
    {
        var path = t.name;
        for (var p = t.parent; p != null && canvas != null && p != canvas.transform; p = p.parent)
            path = p.name + "/" + path;
        return path;
    }

    static string Label(RectTransform rt, string path) => (rt.gameObject.activeInHierarchy ? "" : "*") + path;

    // A RectTransform's rect in the capture's px (y up from the bottom-left corner).
    static Rect ScreenRect(RectTransform rt)
    {
        rt.GetWorldCorners(corners);
        var a = RectTransformUtility.WorldToScreenPoint(captureCamera, corners[0]);
        var b = RectTransformUtility.WorldToScreenPoint(captureCamera, corners[2]);
        return Rect.MinMaxRect(Mathf.Min(a.x, b.x), Mathf.Min(a.y, b.y), Mathf.Max(a.x, b.x), Mathf.Max(a.y, b.y));
    }

    static bool Near(float value, float target, float tolerance) => Mathf.Abs(value - target) <= tolerance;

    static bool SameRect(Rect a, Rect b, float tolerance) =>
        Near(a.xMin, b.xMin, tolerance) && Near(a.xMax, b.xMax, tolerance) && Near(a.yMin, b.yMin, tolerance) && Near(a.yMax, b.yMax, tolerance);

    static bool Inside(Rect a, Rect outer, float tolerance) =>
        a.xMin >= outer.xMin - tolerance && a.xMax <= outer.xMax + tolerance && a.yMin >= outer.yMin - tolerance && a.yMax <= outer.yMax + tolerance;

    // x, y (from the top) and the size, in px.
    static string Px(Rect r, Vector2Int view) => F(r.xMin) + ", " + F(view.y - r.yMax) + "  " + F(r.width) + " x " + F(r.height);

    // ---------- the report and the end ----------

    static void Header()
    {
        report.Length = 0;
        report.Append("HUD content frame capture (FrontRooms3DGame.HudContentFrame, Red 2026-12-11: a centred content container on wide views)\n");
        report.Append("when ").Append(DateTime.Now.ToString("yyyy-MM-dd HH:mm:ss", CultureInfo.InvariantCulture)).Append(", Unity ").Append(Application.unityVersion)
            .Append(", ").Append(ScenePath).Append(", language ").Append(FrontRoomsLanguage.Current != null ? FrontRoomsLanguage.Current.Code : "?").Append('\n');
        report.Append("views: ");
        foreach (var v in Views) report.Append(v.x).Append(" x ").Append(v.y).Append(" (frame ").Append(FrontRooms3DGame.HudFramePixels(v.x, v.y).xMin).Append("-")
            .Append(FrontRooms3DGame.HudFramePixels(v.x, v.y).xMax).Append(", canvas scale ").Append(GameScale(v).ToString("0.####", CultureInfo.InvariantCulture)).Append(")  ");
        report.Append('\n');
        report.Append("rule: the whole view at 16:9 and narrower; wider, the centred 16:9 of the height, right edge min(w, floor((9 w + 16 h) / 18)) as the raised phone's, ")
            .Append("left edge w - right (PHONE_SCREEN_SPEC section 3.3)\n");
        report.Append("checks: the frame on the rule to ").Append(F(FrameTolerance)).Append(" px; every piece inside the frame and, at 2560 x 1080 and 3840 x 1080, where ")
            .Append("1920 x 1080 has it moved by the frame's left edge, to ").Append(F(PieceTolerance)).Append(" px; 'Menu' and the key HUD's panel on the whole picture\n");
        report.Append("render: each picture at URP render scale 1 with no upscaler (as a screen draws its overlay canvas), the pipeline asset put back after it\n");
    }

    static void Done()
    {
        var verdict = findings.Count == 0
            ? "PASS: " + shotNumber + " pictures, every check holds"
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

    // The end inside Play: the report written, the verdict kept for after the domain reload, the canvas and the key HUD back,
    // Play left.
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
                RestoreKeyHud();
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
        // A run cut short in Play (a script reload) lost keyOverride: the harness switches go off here whatever it says.
        keyOverride = true;
        RestoreKeyHud();
        EditorUtility.audioMasterMute = SessionState.GetBool(MutedKey, false);
        var outDir = OutDir;
        SessionState.EraseBool(ActiveKey);
        SessionState.EraseString(OutKey);
        SessionState.EraseFloat(DeadlineKey);
        SessionState.EraseBool(PlayedKey);
        SessionState.EraseString(VerdictKey);
        SessionState.EraseBool(MutedKey);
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

    static string F(float v) => v.ToString("0.0#", CultureInfo.InvariantCulture);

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

    static void Call(string name, params object[] args) => CallR(name, args);

    static object CallR(string name, params object[] args)
    {
        var method = typeof(FrontRooms3DGame).GetMethod(name, Members);
        if (method == null) throw new MissingMemberException("FrontRooms3DGame", name);
        return method.Invoke(game, args.Length == 0 ? null : args);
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
