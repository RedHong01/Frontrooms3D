using System;
using System.Collections.Generic;
using FrontRooms.Map;
using UnityEngine;

/// <summary>
/// The run log's run.json (10_design.md section 3.5): floors with their milestones, legs with route metres, walked metres,
/// efficiency and lostness (Smith 1996 on cells), the Relay, the phone, frame rates, settings, input and gait seconds.
/// A leg is one goal on one floor: the lost watch's goal (the station TV until the floor key is taken, then the EXIT).
/// </summary>
public static partial class FrontRoomsRunLog
{
    /// <summary>Metres per map cell (the lost watch's ProgressMetres of 6 m is two cells).</summary>
    const float CellMetres = 3f;

    // the open leg
    static int legIndex, legFloor, legEntries, legLostMax;
    static bool legOpen, legStation, legHold;
    static GridCoord legGoal;
    static float legStartT, legRouteStart = float.PositiveInfinity, legWalked, legWarnS;
    static readonly float[] legLostS = new float[4];
    static readonly HashSet<long> legCells = new HashSet<long>();
    static readonly List<object> legsDone = new List<object>();

    // the open floor
    static readonly List<object> floorsDone = new List<object>();
    static float floorStartT, floorKeyT = -1f, floorFirstRaiseT = -1f, firstWarnFloorT = -1f;
    static int floorMax = 1;
    static bool floorOpen;

    // the run
    static readonly float[] gaitS = new float[4];
    static float touchS, padS, keysS, raisedS, raisedDangerS, firstRaiseT = -1f, firstWarnT = -1f, firstReleaseT = -1f;
    static int phoneRaises, chases, catches, lockOns, hitch100, chargeStart = -1;
    static readonly List<float> fpsSamples = new List<float>(4096);
    static float brightStart = -1f, brightMin = 2f, volStart = -1f, volMin = 2f;
    static string routeStart = "";
    static Dictionary<string, string> settingsSnap;
    static Dictionary<string, object> surveyMem;
    static float titleStartS = -1f;

    static void ResetRunSummary()
    {
        legIndex = 0;
        legOpen = legHold = false;
        legCells.Clear();
        legsDone.Clear();
        floorsDone.Clear();
        floorOpen = false;
        floorMax = floor;
        for (int i = 0; i < gaitS.Length; i++) gaitS[i] = 0f;
        touchS = padS = keysS = raisedS = raisedDangerS = 0f;
        firstRaiseT = firstWarnT = firstReleaseT = -1f;
        phoneRaises = chases = catches = lockOns = hitch100 = 0;
        chargeStart = FrontRoomsPhoneLink.Present ? Mathf.RoundToInt(FrontRoomsPhoneLink.Charge01 * 100f) : -1;
        fpsSamples.Clear();
        brightStart = -1f;
        brightMin = 2f;
        volStart = -1f;
        volMin = 2f;
        routeStart = "";
        sAudioRoute = -1;
        lastSlowRt = 0;
        settingsSnap = SettingsNow();
        surveyMem = null;
        OpenFloor();
        ResetRelaySummary();
    }

    // ---------- floors ----------

    static void OpenFloor()
    {
        floorOpen = true;
        floorStartT = gameT;
        floorKeyT = floorFirstRaiseT = firstWarnFloorT = -1f;
        if (floor > floorMax) floorMax = floor;
    }

    static void CloseFloor(string end)
    {
        if (!floorOpen) return;
        floorOpen = false;
        floorsDone.Add(FloorEntry(end));
    }

    static Dictionary<string, object> FloorEntry(string end)
    {
        var d = new Dictionary<string, object>();
        d["floor"] = floor;
        d["start_s"] = R1(floorStartT);
        d["s"] = R1(gameT - floorStartT);
        d["key_s"] = floorKeyT >= 0f ? (object)R1(floorKeyT - floorStartT) : null;
        d["first_raise_s"] = floorFirstRaiseT >= 0f ? (object)R1(floorFirstRaiseT - floorStartT) : null;
        d["first_warn_s"] = firstWarnFloorT >= 0f ? (object)R1(firstWarnFloorT - floorStartT) : null;
        d["end"] = end ?? "";
        return d;
    }

    // ---------- legs ----------

    static void OpenLeg(FrontRoomsLostWatch w)
    {
        legIndex++;
        legOpen = true;
        legFloor = floor;
        legGoal = w.Goal;
        legStation = w.GoalIsStation;
        legHold = w.GoalNear;
        legStartT = gameT;
        legRouteStart = w.Metres;
        legWalked = legWarnS = 0f;
        legLostMax = w.Stage;
        for (int i = 0; i < legLostS.Length; i++) legLostS[i] = 0f;
        legCells.Clear();
        legEntries = 0;
        if (hasCell)
        {
            legCells.Add(((long)lastCell.x << 32) ^ (uint)lastCell.y);
            legEntries = 1;
        }
        Row("leg start", (legStation ? "station" : "exit") + ", route " + F1(legRouteStart) + " m");
    }

    static void CloseLeg(string end)
    {
        if (!legOpen) return;
        legOpen = false;
        legsDone.Add(LegEntry(end));
        Row("leg end", end + ", walked " + F1(legWalked) + " m, route at start " + F1(legRouteStart) + " m, lost max " + legLostMax.ToString(Inv));
    }

    static void CloseLegAndFloor(string end)
    {
        CloseLeg(end);
        CloseFloor(end);
    }

    static Dictionary<string, object> LegEntry(string end)
    {
        bool hasRoute = !float.IsInfinity(legRouteStart) && !float.IsNaN(legRouteStart) && legRouteStart > 0f;
        var d = new Dictionary<string, object>();
        d["leg"] = legIndex;
        d["floor"] = legFloor;
        d["goal"] = legStation ? "station" : "exit";
        d["start_s"] = R1(legStartT);
        d["end_s"] = R1(gameT);
        d["end"] = end ?? "";
        d["route_m_start"] = hasRoute ? (object)R1(legRouteStart) : null;
        d["walked_m"] = R1(legWalked);
        d["efficiency"] = hasRoute ? (object)R2(legWalked / legRouteStart) : null;
        d["cells"] = legCells.Count;
        d["cell_entries"] = legEntries;
        d["lostness"] = Lostness(hasRoute);
        d["lost_max"] = legLostMax;
        d["lost_s"] = new List<object> { R1(legLostS[1]), R1(legLostS[2]), R1(legLostS[3]) };
        d["warn_s"] = R1(legWarnS);
        return d;
    }

    /// <summary>Smith (1996) on cells: N distinct cells, S cell entries, R cells on the shortest route at the leg's start.
    /// 0 is straight there; no standard cut-off (calibrate on our own runs).</summary>
    static object Lostness(bool hasRoute)
    {
        int n = legCells.Count, s = legEntries;
        if (!hasRoute || n == 0 || s == 0) return null;
        float r = Mathf.Max(1f, Mathf.Round(legRouteStart / CellMetres));
        float a = (float)n / s - 1f;
        float b = r / n - 1f;
        return R2(Mathf.Sqrt(a * a + b * b));
    }

    // ---------- the run ----------

    static Dictionary<string, object> RunSummary()
    {
        var d = new Dictionary<string, object>();
        d["schema"] = Schema;
        d["run_id"] = RunId;
        d["install_id"] = InstallId;
        d["session"] = session;
        var build = new Dictionary<string, object>();
        build["version"] = Application.version;
        build["number"] = BundleNumberCached();
        build["unity"] = Application.unityVersion;
        build["guid"] = Application.buildGUID;
        build["sha"] = Cfg("sha");
        d["build"] = build;
        d["platform"] = Application.platform.ToString();
        d["os"] = SystemInfo.operatingSystem;
        d["device"] = SystemInfo.deviceModel;
        d["handheld"] = FrontRoomsHandheld.Active;
        d["playtest_build"] = PlaytestBuild;
        d["harness"] = Application.isBatchMode;
        var screen = new Dictionary<string, object>();
        screen["w"] = Screen.width;
        screen["h"] = Screen.height;
        screen["dpi"] = R1(Screen.dpi);
        screen["brightness_start"] = brightStart >= 0f ? (object)R2(brightStart) : null;
        screen["brightness_min"] = brightMin <= 1f ? (object)R2(brightMin) : null;
        d["screen"] = screen;
        d["start_local"] = runStartLocal.ToString("yyyy-MM-ddTHH:mm:sszzz", Inv);
        d["lang"] = LangCode();
        d["settings"] = ToObjects(settingsSnap);
        var title = new Dictionary<string, object>();
        title["boot_s"] = R1((float)bootRt);
        title["scene_s"] = sceneRt >= 0 ? (object)R1((float)sceneRt) : null;
        title["first_input_s"] = firstInputRt >= 0 ? (object)R1((float)firstInputRt) : null;
        title["start_s"] = titleStartS >= 0f ? (object)R1(titleStartS) : null;
        d["title"] = title;
        var input = new Dictionary<string, object>();
        input["touch"] = R1(touchS);
        input["pad"] = R1(padS);
        input["keys"] = R1(keysS);
        d["input_s"] = input;
        var gait = new Dictionary<string, object>();
        gait["still"] = R1(gaitS[0]);
        gait["slow"] = R1(gaitS[1]);
        gait["walk"] = R1(gaitS[2]);
        gait["run"] = R1(gaitS[3]);
        d["gait_s"] = gait;
        if (routeStart != "")
        {
            var audio = new Dictionary<string, object>();
            audio["route_start"] = routeStart;
            audio["route_now"] = RouteName(sAudioRoute);
            audio["volume_start"] = volStart >= 0f ? (object)R2(volStart) : null;
            audio["volume_min"] = volMin <= 1f ? (object)R2(volMin) : null;
            d["audio"] = audio;
        }
        d["outcome"] = outcome ?? (Running ? "running" : "");
        d["floor_max"] = floorMax;
        d["game_s"] = R1(gameT);
        d["real_s"] = R1((float)(Time.realtimeSinceStartupAsDouble - runStartRt));
        var floors = new List<object>(floorsDone);
        if (floorOpen) floors.Add(FloorEntry(Running ? "open" : outcome));
        d["floors"] = floors;
        var legs = new List<object>(legsDone);
        if (legOpen) legs.Add(LegEntry("open"));
        d["legs"] = legs;
        var r = new Dictionary<string, object>();
        r["first_release_s"] = firstReleaseT >= 0f ? (object)R1(firstReleaseT) : null;
        r["first_warn_s"] = firstWarnT >= 0f ? (object)R1(firstWarnT) : null;
        r["chases"] = chases;
        r["catches"] = catches;
        r["lock_ons"] = lockOns;
        d["relay"] = r;
        d["danger"] = DangerBlock();
        d["probes"] = ProbesBlock();
        d["catches"] = new List<object>(catchesDone);
        var ph = new Dictionary<string, object>();
        ph["raises"] = phoneRaises;
        ph["raised_s"] = R1(raisedS);
        ph["raised_in_danger_s"] = R1(raisedDangerS);
        ph["first_raise_s"] = firstRaiseT >= 0f ? (object)R1(firstRaiseT) : null;
        ph["charge_start"] = chargeStart >= 0 ? (object)chargeStart : null;
        ph["charge_end"] = FrontRoomsPhoneLink.Present ? (object)Mathf.RoundToInt(FrontRoomsPhoneLink.Charge01 * 100f) : null;
        d["phone"] = ph;
        var perf = new Dictionary<string, object>();
        perf["fps_p5"] = Percentile(0.05f);
        perf["fps_median"] = Percentile(0.5f);
        perf["hitches_100ms"] = hitch100;
        perf["samples"] = fpsSamples.Count;
        d["perf"] = perf;
        var consent = new Dictionary<string, object>();
        consent["version"] = ConsentVersion;
        consent["state"] = ConsentState;
        d["consent"] = consent;
        var intro = IntroAnswers();
        if (intro != null) d["intro"] = intro;
        if (surveyMem != null) d["survey"] = surveyMem;
        return d;
    }

    static string RunMeta()
    {
        return "schema=" + Schema.ToString(Inv) + ";run=" + RunId + ";install=" + InstallIdShort
            + ";build=" + Application.version + " (" + BundleNumberCached() + ");platform=" + Application.platform
            + ";device=" + SystemInfo.deviceModel + ";lang=" + LangCode() + ";quality=" + FrontRoomsQuality.CurrentPreset
            + ";fps=" + FrontRoomsQuality.FrameRate.ToString(Inv) + ";input=" + InputName(sInput)
            + ";playtest=" + (PlaytestBuild ? "1" : "0") + ";consent=" + ConsentState.ToString(Inv);
    }

    static void TitleRows()
    {
        titleStartS = sceneRt >= 0 ? (float)(runStartRt - sceneRt) : -1f;
        string first = firstInputRt >= 0 ? ((float)firstInputRt).ToString("0.0", Inv) + " s" : "none";
        Row("title", "boot " + ((float)bootRt).ToString("0.0", Inv) + " s, scene " + (sceneRt >= 0 ? ((float)sceneRt).ToString("0.0", Inv) : "?")
            + " s, first input " + first + ", start " + F1(titleStartS) + " s after the scene");
    }

    static object Percentile(float q)
    {
        int n = fpsSamples.Count;
        if (n == 0) return null;
        var a = fpsSamples.ToArray();
        Array.Sort(a);
        int i = Mathf.Clamp(Mathf.FloorToInt(q * (n - 1)), 0, n - 1);
        return R1(a[i]);
    }

    static Dictionary<string, object> ToObjects(Dictionary<string, string> s)
    {
        var d = new Dictionary<string, object>();
        if (s != null) foreach (var kv in s) d[kv.Key] = kv.Value;
        return d;
    }

    static float R1(float v) => float.IsNaN(v) || float.IsInfinity(v) ? 0f : (float)Math.Round(v, 1);
    static float R2(float v) => float.IsNaN(v) || float.IsInfinity(v) ? 0f : (float)Math.Round(v, 2);
}
