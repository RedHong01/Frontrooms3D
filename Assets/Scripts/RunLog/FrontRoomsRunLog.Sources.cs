using System;
using System.Collections.Generic;
using FrontRooms.Map;
using UnityEngine;
using UnityEngine.InputSystem;
using UnityEngine.SceneManagement;

/// <summary>
/// What the run log reads, all through public events and getters of other lines (nothing of theirs is edited):
/// FrontRooms3DGame (run start and end, floors, pause, close-ups, lamp bursts, gait), FrontRoomsMapWorld (the player, the
/// cell and its zone), FrontRoomsMapHunter (the Relay's state, distance and warning stage), FrontRoomsLostWatch (the
/// route metres, the best, the lost metres, the stage, counting), FrontRoomsPhone / FrontRoomsPhoneLink (raise, lower,
/// pages, charge), FrontRoomsSettings / FrontRoomsQuality / FrontRoomsLanguage (the settings), the Input System (the
/// device in use) and the interaction bus (the catch). The 31 built-in trace columns are registered here; level design adds
/// arrows, vis, lamps_lit and lamps_dim (CONTRACT.md).
/// </summary>
public static partial class FrontRoomsRunLog
{
    static FrontRoomsMapWorld world;
    static FrontRoomsMapHunter relay;
    static Transform player;
    static Camera cam;
    static FrontRoomsRunLogHost host;
    static int floor = 1;
    static bool paused, readerOpen, caughtRowWritten, hooked, quitting, builtinsRegistered;
    static FrontRoomsPhonePage page = FrontRoomsPhonePage.Map;
    static double sceneRt = -1, bootRt, firstInputRt = -1, lastInputCheckRt, inspectOpenRt = -1, raiseRt = -1,
        lastHitchRowRt, lastSlowRt;
    static float lastYaw, yawRateMax, ftMax, lastSampleGameT;
    static int frames, hitches;
    static Vector3 lastPos;
    static bool hasLastPos, hasCell;
    static GridCoord lastCell;
    static string cellZone = "";

    // The last sample's values, read by the built-in columns.
    static float sSpeed, sYawRate, sFps, sFtMax;
    static int sHitch, sThermal = -1, sAudioRoute = -1;
    static float sVolume = -1f;
    static char sInput = 'k';
    static string sZone = "";

    // ---------- boot ----------

    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.SubsystemRegistration)]
    static void ResetStatics()
    {
        Unhook();
        UnhookRelay();
        CloseFiles();
        Running = false;
        broken = false;
        failures = 0;
        quitting = false;
        uploading = false;
        builtinsRegistered = false;
        cols.Clear();
        blocks.Clear();
        surveyFolder = null;
        surveyMem = null;
        config = null;
        RunStarted = null;
        RunEnded = null;
        host = null;
        world = null;
        player = null;
        cam = null;
        sceneRt = -1;
        firstInputRt = -1;
    }

    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.BeforeSceneLoad)]
    static void Boot()
    {
#if UNITY_WEBGL && !UNITY_EDITOR
        return;
#else
        if (hooked) return;
        try
        {
            bootRt = Time.realtimeSinceStartupAsDouble;
            var go = new GameObject("FrontRoomsRunLog");
            go.hideFlags = HideFlags.HideInHierarchy;
            UnityEngine.Object.DontDestroyOnLoad(go);
            host = go.AddComponent<FrontRoomsRunLogHost>();
            Hook();
            RegisterBuiltins();
            LoadInstall();
            sInput = FrontRoomsHandheld.Active ? 't' : 'k';
            PrepareStoredRuns();
            host.StartCoroutine(KickLater(5f));
        }
        catch (Exception e) { Fail("boot", e); }
#endif
    }

    static void Hook()
    {
        if (hooked) return;
        hooked = true;
        FrontRooms3DGame.MapRunStarted += OnMapRunStarted;
        FrontRooms3DGame.MapRunEnded += OnMapRunEnded;
        FrontRooms3DGame.FloorChanged += OnFloorChanged;
        FrontRooms3DGame.Paused += OnPaused;
        FrontRooms3DGame.Inspecting += OnInspecting;
        FrontRooms3DGame.WarnBurst += OnWarnBurst;
        FrontRoomsPhone.RaiseStarted += OnPhoneRaise;
        FrontRoomsPhone.Lowered += OnPhoneLowered;
        FrontRoomsPhone.AsideDragStarted += OnAsideStarted;
        FrontRoomsPhone.AsideDragCancelled += OnAsideCancelled;
        FrontRoomsPhone.ScreenChanged += OnPhoneScreen;
        FrontRoomsPhone.ReaderChanged += OnReader;
        FrontRoomsLostWatch.StageChanged += OnLostStage;
        FrontRoomsSettings.Changed += OnSettingsChanged;
        FrontRoomsQuality.Changed += OnSettingsChanged;
        FrontRoomsLanguage.Changed += OnSettingsChanged;
        FrontRoomsMobileInteractionEvents.Raised += OnInteraction;
        SceneManager.sceneLoaded += OnSceneLoaded;
    }

    static void Unhook()
    {
        if (!hooked) return;
        hooked = false;
        FrontRooms3DGame.MapRunStarted -= OnMapRunStarted;
        FrontRooms3DGame.MapRunEnded -= OnMapRunEnded;
        FrontRooms3DGame.FloorChanged -= OnFloorChanged;
        FrontRooms3DGame.Paused -= OnPaused;
        FrontRooms3DGame.Inspecting -= OnInspecting;
        FrontRooms3DGame.WarnBurst -= OnWarnBurst;
        FrontRoomsPhone.RaiseStarted -= OnPhoneRaise;
        FrontRoomsPhone.Lowered -= OnPhoneLowered;
        FrontRoomsPhone.AsideDragStarted -= OnAsideStarted;
        FrontRoomsPhone.AsideDragCancelled -= OnAsideCancelled;
        FrontRoomsPhone.ScreenChanged -= OnPhoneScreen;
        FrontRoomsPhone.ReaderChanged -= OnReader;
        FrontRoomsLostWatch.StageChanged -= OnLostStage;
        FrontRoomsSettings.Changed -= OnSettingsChanged;
        FrontRoomsQuality.Changed -= OnSettingsChanged;
        FrontRoomsLanguage.Changed -= OnSettingsChanged;
        FrontRoomsMobileInteractionEvents.Raised -= OnInteraction;
        SceneManager.sceneLoaded -= OnSceneLoaded;
    }

    static void HookRelay(FrontRoomsMapHunter h)
    {
        if (h == relay) return;
        UnhookRelay();
        relay = h;
        if (relay == null) return;
        relay.StateChanged += OnRelayState;
        relay.WarnStageChanged += OnRelayWarn;
        HookRelayLamp(relay);
    }

    static void UnhookRelay()
    {
        if (relay == null) return;
        relay.StateChanged -= OnRelayState;
        relay.WarnStageChanged -= OnRelayWarn;
        UnhookRelayLamp(relay);
        relay = null;
    }

    // ---------- the game's events ----------

    static void OnSceneLoaded(Scene scene, LoadSceneMode mode)
    {
        // A retry run starts inside the new scene's Awake, before this: its clock already started at the old run's end.
        if (mode != LoadSceneMode.Single || Running) return;
        sceneRt = Time.realtimeSinceStartupAsDouble;
        firstInputRt = -1;
    }

    static void OnMapRunStarted(FrontRoomsMapWorld w, FrontRoomsMapHunter h)
    {
        if (Running) EndRun("ended");   // MapRunEnded was missed: close that run before touching anything of this one
        try
        {
            world = w;
            player = w != null ? w.Player : null;
            cam = player != null ? player.GetComponentInChildren<Camera>() : null;
            if (cam == null) cam = Camera.main;
            if (cam == null)
            {
                var go = GameObject.Find("First-person camera");
                if (go != null) cam = go.GetComponent<Camera>();
            }
            if (cam != null) lastYaw = cam.transform.eulerAngles.y;
            floor = 1;
            paused = readerOpen = caughtRowWritten = false;
            hasLastPos = hasCell = false;
            inspectOpenRt = raiseRt = -1;
            if (sceneRt < 0) sceneRt = Time.realtimeSinceStartupAsDouble;
            HookRelay(h);
        }
        catch (Exception e) { Fail("run start", e); }
        StartRun();
    }

    static void OnMapRunEnded()
    {
        EndRun(quitting ? "quit" : "ended");
        world = null;
        player = null;
        cam = null;
        sceneRt = Time.realtimeSinceStartupAsDouble;
        firstInputRt = -1;
    }

    static void OnFloorChanged(FrontRoomsMapWorld w, FrontRoomsMapHunter h, int f)
    {
        if (w != null) { world = w; if (w.Player != null) player = w.Player; }
        HookRelay(h);
        if (!Running) { floor = f; return; }
        CloseLeg("new floor");
        CloseFloor("next floor");
        probes.Clear();
        floor = f;
        hasLastPos = hasCell = false;
        OpenFloor();
    }

    static void OnPaused(bool p)
    {
        paused = p;
        Row("pause", p ? "open" : "close");
    }

    static void OnInspecting(bool open)
    {
        double now = Time.realtimeSinceStartupAsDouble;
        if (open) { inspectOpenRt = now; return; }
        if (inspectOpenRt >= 0) Row("inspect end", ((float)(now - inspectOpenRt)).ToString("0.0", Inv) + " s");
        inspectOpenRt = -1;
    }

    static void OnWarnBurst(Vector3 centre, int lamps)
    {
        if (!Running) return;
        ProbeBurst(centre);
        string where = "";
        if (player != null)
        {
            var p = player.position;
            where = ", " + new Vector2(centre.x - p.x, centre.z - p.z).magnitude.ToString("0.0", Inv) + " m from the player";
        }
        Row("w1 burst", lamps.ToString(Inv) + " lamps" + where + ", reduce flashing " + (FrontRoomsSettings.ReduceFlashing ? "on" : "off"));
    }

    static void OnPhoneRaise()
    {
        if (!Running) return;
        raiseRt = Time.realtimeSinceStartupAsDouble;
        phoneRaises++;
        if (firstRaiseT < 0f) firstRaiseT = gameT;
        if (floorFirstRaiseT < 0f) floorFirstRaiseT = gameT;
        Row("phone raise", ChargeText() + ", warn " + WarnStage().ToString(Inv) + ", relay " + F1(RelayMetres()) + " m");
    }

    static void OnPhoneLowered()
    {
        if (!Running) return;
        string held = raiseRt >= 0 ? ((float)(Time.realtimeSinceStartupAsDouble - raiseRt)).ToString("0.0", Inv) + " s" : "?";
        raiseRt = -1;
        Row("phone lower", "after " + held + ", " + ChargeText());
    }

    static void OnAsideStarted() => Row("phone aside", "drag started");
    static void OnAsideCancelled() => Row("phone aside", "drag cancelled");

    static void OnPhoneScreen(FrontRoomsPhonePage p)
    {
        page = p;
        Row("phone page", PageName(p));
    }

    static void OnReader(bool open)
    {
        readerOpen = open;
        Row("phone page", open ? "reader" : "reader shut");
    }

    static void OnLostStage(int stage)
    {
        if (!Running) return;
        if (stage > legLostMax) legLostMax = stage;
        var w = FrontRoomsLostWatch.Current;
        string detail = "stage " + stage.ToString(Inv);
        if (w != null) detail += ", route " + F1(w.Metres) + " m, best " + F1(w.Best) + " m, lost " + F1(w.LostMetres) + " m";
        Row("lost stage", detail);
    }

    static void OnSettingsChanged()
    {
        try
        {
            var now = SettingsNow();
            if (Running && settingsSnap != null)
                foreach (var kv in now)
                {
                    string old;
                    if (!settingsSnap.TryGetValue(kv.Key, out old) || old != kv.Value) Row("settings", kv.Key + "=" + kv.Value);
                }
            settingsSnap = now;
        }
        catch (Exception e) { Fail("settings", e); }
    }

    static void OnInteraction(FrontRoomsMobileInteractionEvents.Kind kind, bool state, float value)
    {
        if (!Running) return;
        if (kind == FrontRoomsMobileInteractionEvents.Kind.LockOn && !lockOnHooked) lockOns++;
        if (kind != FrontRoomsMobileInteractionEvents.Kind.Caught || caughtRowWritten) return;
        EvaluateCatch();
        catches++;
        outcome = "caught";
        string since = firstWarnFloorT >= 0f ? (gameT - firstWarnFloorT).ToString("0.0", Inv) + " s after this floor's first warning" : "no warning on this floor";
        Row("outcome", "caught, " + since + ", phone " + (FrontRoomsPhoneLink.Raised ? "raised" : "down"));
        caughtRowWritten = true;
        CloseLeg("caught");
        RaiseEnded("caught");
    }

    static void OnRelayState(HunterState s)
    {
        if (!Running) return;
        if (s == HunterState.Chase)
        {
            chases++;
            if (!lockOnHooked) NoteLockOn(false, RelayMetres());
        }
        if (firstReleaseT < 0f && relay != null && relay.Released) firstReleaseT = gameT;
    }

    static void OnRelayWarn(int stage)
    {
        if (!Running) return;
        OnStage(stage);
        if (stage > 0)
        {
            if (firstWarnT < 0f) firstWarnT = gameT;
            if (firstWarnFloorT < 0f) firstWarnFloorT = gameT;
        }
    }

    // ---------- per frame and per sample ----------

    internal static void Tick()
    {
        if (broken) return;
        double now = Time.realtimeSinceStartupAsDouble;
        float dt = Time.unscaledDeltaTime;
        frames++;
        if (dt > ftMax) ftMax = dt;
        if (dt >= 0.05f) hitches++;
        if (!Running)
        {
            if (firstInputRt < 0 && sceneRt >= 0 && now - lastInputCheckRt >= 0.25)
            {
                lastInputCheckRt = now;
                if (AnyInputAfter(sceneRt + 0.25)) firstInputRt = now - sceneRt;
            }
            return;
        }
        if (!paused && !caughtRowWritten) gameT += Mathf.Min(Time.deltaTime, 0.1f);
        if (dt * 1000f >= HitchRowMs && now - lastHitchRowRt >= 1.0)
        {
            lastHitchRowRt = now;
            hitch100++;
            Row("hitch", Mathf.RoundToInt(dt * 1000f).ToString(Inv) + " ms");
        }
        if (cam != null && dt > 0f)
        {
            float yaw = cam.transform.eulerAngles.y;
            float rate = Mathf.Abs(Mathf.DeltaAngle(lastYaw, yaw)) / dt;
            lastYaw = yaw;
            if (rate < 3000f && rate > yawRateMax) yawRateMax = rate;
        }
        RelayTick();
        if (now - lastSampleRt >= SampleSeconds) SampleTick(now);
        if (now - lastFlushRt >= FlushSeconds) Flush();
    }

    static void SampleTick(double now)
    {
        float window = (float)(now - lastSampleRt);
        if (window <= 0f || window > 5f) window = SampleSeconds;
        lastSampleRt = now;
        sSpeed = 0f;
        try
        {
            if (player != null)
            {
                var p = player.position;
                if (hasLastPos)
                {
                    float d = new Vector2(p.x - lastPos.x, p.z - lastPos.z).magnitude;
                    if (d < 20f)
                    {
                        sSpeed = d / window;
                        if (!paused && !caughtRowWritten) legWalked += d;
                    }
                }
                lastPos = p;
                hasLastPos = true;
                TrackCell(p);
            }
        }
        catch (Exception e) { Fail("movement", e); }
        sYawRate = yawRateMax;
        yawRateMax = 0f;
        sFps = frames / window;
        sFtMax = ftMax * 1000f;
        sHitch = hitches;
        frames = 0;
        ftMax = 0f;
        hitches = 0;
        fpsSamples.Add(sFps);
        var input = CurrentInput();
        if (input != sInput) Row("input", InputName(input));
        sInput = input;
        if (now - lastSlowRt >= 10.0) SlowTick(now);
        SampleLamps();
        float gameWindow = gameT - lastSampleGameT;
        lastSampleGameT = gameT;
        Accumulate(gameWindow);
        Sample(now);
    }

    /// <summary>Every 10 s: the iOS thermal state, the audio route and volume, the screen brightness.</summary>
    static void SlowTick(double now)
    {
        lastSlowRt = now;
        try
        {
            sThermal = NativeThermal();
            int route = NativeAudioRoute();
            float vol = NativeVolume();
            if (route >= 0 && route != sAudioRoute)
            {
                if (sAudioRoute >= 0 || routeStart == "") Row("audio", RouteName(route) + ", volume " + (vol >= 0f ? vol.ToString("0.00", Inv) : "?"));
                if (routeStart == "") routeStart = RouteName(route);
            }
            sAudioRoute = route;
            sVolume = vol;
            if (vol >= 0f)
            {
                if (volStart < 0f) volStart = vol;
                if (vol < volMin) volMin = vol;
            }
            float b = Screen.brightness;
            if (b >= 0f && b <= 1f)
            {
                if (brightStart < 0f) brightStart = b;
                if (b < brightMin) brightMin = b;
            }
        }
        catch (Exception e) { Fail("slow tick", e); }
    }

    static void TrackCell(Vector3 p)
    {
        if (world == null) return;
        var c = world.CellOf(p);
        if (hasCell && c.Equals(lastCell)) { sZone = cellZone; return; }
        lastCell = c;
        hasCell = true;
        legCells.Add(((long)c.x << 32) ^ (uint)c.y);
        legEntries++;
        try { cellZone = world.ZoneOf(c).theme.ToString(); } catch (Exception) { cellZone = ""; }
        sZone = cellZone;
    }

    /// <summary>Seconds by gait, input, phone and danger; legs opened when the lost watch's goal changes.</summary>
    static void Accumulate(float window)
    {
        if (paused || caughtRowWritten) return;
        int g = (int)FrontRooms3DGame.PlayerGait;
        if (g >= 0 && g < gaitS.Length) gaitS[g] += window;
        if (sInput == 't') touchS += window; else if (sInput == 'p') padS += window; else keysS += window;
        bool danger = IsDanger();
        RelayAccumulate(window);
        if (FrontRoomsPhoneLink.Raised)
        {
            raisedS += window;
            if (danger) raisedDangerS += window;
        }
        if (WarnStage() > 0) legWarnS += window;
        int stage = LostStage();
        if (stage > 0 && stage < legLostS.Length) legLostS[stage] += window;
        if (stage > legLostMax) legLostMax = stage;
        var w = FrontRoomsLostWatch.Current;
        if (w != null && w.HasGoal)
        {
            bool fresh = !legOpen || legFloor != floor || !w.Goal.Equals(legGoal) || w.GoalIsStation != legStation;
            if (fresh)
            {
                bool keyTaken = legOpen && legFloor == floor && legStation && !w.GoalIsStation;
                CloseLeg(keyTaken ? "key taken" : "new goal");
                if (keyTaken && floorKeyT < 0f) floorKeyT = gameT;
                OpenLeg(w);
            }
            else if (float.IsInfinity(legRouteStart) && !float.IsInfinity(w.Metres)) legRouteStart = w.Metres;
            if (w.GoalNear != legHold)
            {
                legHold = w.GoalNear;
                Row(legHold ? "lost hold" : "lost hold end", "route " + F1(w.Metres) + " m");
            }
        }
    }

    // ---------- the built-in columns ----------

    static void RegisterBuiltins()
    {
        if (builtinsRegistered) return;
        builtinsRegistered = true;
        builtinPhase = true;
        Column("t", () => gameT.ToString("0.0", Inv));
        Column("rt", () => RealT().ToString("0.0", Inv));
        Column("phase", PhaseCode);
        Column("floor", () => floor.ToString(Inv));
        Column("x", () => player != null ? player.position.x.ToString("0.0", Inv) : "");
        Column("z", () => player != null ? player.position.z.ToString("0.0", Inv) : "");
        Column("y", () => player != null ? player.position.y.ToString("0.00", Inv) : "");
        Column("yaw", () => cam != null ? Mathf.RoundToInt(cam.transform.eulerAngles.y).ToString(Inv) : "");
        Column("pitch", () => cam != null ? Mathf.RoundToInt(-Mathf.DeltaAngle(0f, cam.transform.eulerAngles.x)).ToString(Inv) : "");
        Column("yaw_rate", () => Mathf.RoundToInt(sYawRate).ToString(Inv));
        Column("speed", () => F1(sSpeed));
        Column("gait", GaitCode);
        Column("input", () => sInput.ToString());
        Column("zone", () => sZone);
        Column("leg", () => legIndex.ToString(Inv));
        Column("route_m", () => { var w = FrontRoomsLostWatch.Current; return w != null ? F1(w.Metres) : ""; });
        Column("best_m", () => { var w = FrontRoomsLostWatch.Current; return w != null ? F1(w.Best) : ""; });
        Column("lost_m", () => { var w = FrontRoomsLostWatch.Current; return w != null ? F1(w.LostMetres) : ""; });
        Column("lost", () => LostStage().ToString(Inv));
        Column("lost_on", () => { var w = FrontRoomsLostWatch.Current; return w != null && w.Counting ? "1" : "0"; });
        Column("lost_why", LostWhy);
        Column("relay", () => relay != null ? ((int)relay.State).ToString(Inv) : "");
        Column("relay_m", () => F1(RelayMetres()));
        Column("warn", () => WarnStage().ToString(Inv));
        Column("phone", () => PhoneState().ToString(Inv));
        Column("page", PageCode);
        Column("charge", () => FrontRoomsPhoneLink.Present ? Mathf.RoundToInt(FrontRoomsPhoneLink.Charge01 * 100f).ToString(Inv) : "");
        Column("fps", () => F1(sFps));
        Column("ft_max", () => F1(sFtMax));
        Column("hitch", () => sHitch.ToString(Inv));
        Column("thermal", () => sThermal >= 0 ? sThermal.ToString(Inv) : "");
        RegisterLampColumns();
        builtinPhase = false;
    }

    static string PhaseCode()
    {
        if (caughtRowWritten) return "C";
        if (paused) return "Z";
        if (readerOpen) return "R";
        if (FrontRooms3DGame.InspectingNow) return "I";
        return "P";
    }

    static string GaitCode()
    {
        switch (FrontRooms3DGame.PlayerGait)
        {
            case FrontRoomsGait.Still: return "0";
            case FrontRoomsGait.Slow: return "s";
            case FrontRoomsGait.Walk: return "w";
            case FrontRoomsGait.Run: return "r";
        }
        return "";
    }

    static string PageCode()
    {
        if (!FrontRoomsPhoneLink.Raised) return "";
        if (readerOpen) return "reader";
        return PageName(page);
    }

    static string PageName(FrontRoomsPhonePage p)
    {
        switch (p)
        {
            case FrontRoomsPhonePage.Map: return "map";
            case FrontRoomsPhonePage.Notes: return "notes";
            case FrontRoomsPhonePage.Documents: return "docs";
        }
        return p.ToString().ToLowerInvariant();
    }

    static string LostWhy()
    {
        var w = FrontRoomsLostWatch.Current;
        if (w == null || w.Counting) return "";
        if (w.GoalNear) return "g";
        if (FrontRooms3DGame.InspectingNow) return "c";
        if (WarnStage() > 0) return "w";
        if (relay != null && relay.State == HunterState.Chase) return "h";
        return "n";
    }

    static float RelayMetres()
    {
        if (relay == null || player == null || !relay.Released) return -1f;
        var a = player.position;
        var b = relay.Position;
        return new Vector2(a.x - b.x, a.z - b.z).magnitude;
    }

    static int WarnStage() => relay != null ? relay.WarnStage : 0;
    static int LostStage() { var w = FrontRoomsLostWatch.Current; return w != null ? w.Stage : 0; }
    static int PhoneState() => FrontRoomsPhoneLink.Raised ? 1 : 0;

    static string ChargeText() => FrontRoomsPhoneLink.Present ? Mathf.RoundToInt(FrontRoomsPhoneLink.Charge01 * 100f).ToString(Inv) + " %" : "no phone";

    /// <summary>t touch, p pad, k keys and mouse: the device with the newest input.</summary>
    static char CurrentInput()
    {
        double best = 0;
        char c = sInput;
        var touch = Touchscreen.current;
        if (touch != null && touch.lastUpdateTime > best) { best = touch.lastUpdateTime; c = 't'; }
        var pad = Gamepad.current;
        if (pad != null && pad.lastUpdateTime > best) { best = pad.lastUpdateTime; c = 'p'; }
        var keys = Keyboard.current;
        if (keys != null && keys.lastUpdateTime > best) { best = keys.lastUpdateTime; c = 'k'; }
        var mouse = Mouse.current;
        if (mouse != null && mouse.lastUpdateTime > best) { best = mouse.lastUpdateTime; c = 'k'; }
        return c;
    }

    static bool AnyInputAfter(double t)
    {
        var touch = Touchscreen.current;
        if (touch != null && touch.lastUpdateTime > t) return true;
        var pad = Gamepad.current;
        if (pad != null && pad.lastUpdateTime > t) return true;
        var keys = Keyboard.current;
        if (keys != null && keys.lastUpdateTime > t) return true;
        return false;
    }

    static string InputName(char c) => c == 't' ? "touch" : c == 'p' ? "pad" : "keys";

    static string RouteName(int r)
    {
        switch (r)
        {
            case 1: return "speaker";
            case 2: return "headphones";
            case 3: return "bluetooth";
            case 4: return "other";
        }
        return "unknown";
    }

    static string LangCode()
    {
        var l = FrontRoomsLanguage.Current;
        return l != null ? l.Code : "";
    }

    static string B(bool v) => v ? "1" : "0";

    static Dictionary<string, string> SettingsNow()
    {
        var s = new Dictionary<string, string>();
        s["quality"] = FrontRoomsQuality.CurrentPreset.ToString();
        s["fps"] = FrontRoomsQuality.FrameRate.ToString(Inv);
        s["render_scale"] = FrontRoomsQuality.RenderScalePercent.ToString(Inv);
        s["resolution"] = FrontRoomsQuality.Resolution.ToString(Inv);
        s["upscaling"] = FrontRoomsQuality.Upscaling.ToString(Inv);
        s["aa"] = FrontRoomsQuality.AntiAliasing.ToString(Inv);
        s["lang"] = LangCode();
        s["captions"] = B(FrontRoomsSettings.Captions);
        s["reduce_flashing"] = B(FrontRoomsSettings.ReduceFlashing);
        s["camera_motion"] = FrontRoomsSettings.CameraMotionPercent.ToString(Inv);
        s["relay_readout"] = B(FrontRoomsSettings.RelayReadout);
        s["tap_to_break"] = B(FrontRoomsSettings.TapToBreak);
        s["touch_scale"] = FrontRoomsSettings.TouchControlsScalePercent.ToString(Inv);
        s["touch_opacity"] = FrontRoomsSettings.TouchOpacityPercent.ToString(Inv);
        s["touch_look"] = FrontRoomsSettings.TouchLookSpeedPercent.ToString(Inv);
        s["touch_invert"] = B(FrontRoomsSettings.TouchInvertLook);
        s["touch_gyro"] = FrontRoomsSettings.TouchGyroMode.ToString(Inv);
        s["touch_floating_stick"] = B(FrontRoomsSettings.TouchFloatingStick);
        s["touch_haptics"] = B(FrontRoomsSettings.TouchHaptics);
        s["phone_by_tap"] = B(FrontRoomsSettings.TouchPhoneByTap);
        s["phone_text"] = FrontRoomsSettings.PhoneTextPercent.ToString(Inv);
        s["phone_screen"] = FrontRoomsSettings.PhoneScreen.ToString();
        s["phone_reduce_effects"] = B(FrontRoomsSettings.PhoneReduceEffects);
        s["phone_hold_to_raise"] = B(FrontRoomsSettings.PhoneHoldToRaise);
        s["phone_map_arrow"] = B(FrontRoomsSettings.PhoneMapArrow);
        return s;
    }
}
