using System;
using System.Collections;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.IO.Compression;
using System.Runtime.InteropServices;
using System.Text;
using UnityEngine;
using UnityEngine.Networking;

/// <summary>
/// The player's side of the run log (Red 2026-12-09: D1 automatic upload, D2 3+1 questions after a run, D5 TestFlight only
/// with a consent card). Only a TestFlight build collects: on iOS the App Store receipt is a sandbox receipt; on the Mac
/// the build clone sets playtest=1 in Resources/FrontRoomsRunLogConfig.txt. Nothing is sent before the player agrees,
/// nothing at all when the config's endpoint is empty, and nothing from the Editor.
/// The cards are drawn by the UI lines (interaction design on handhelds, settings and quality presets on the desktop; strings narrative design, layout
/// graphic design (information)); they call ConsentNeeded / SetConsent, IntroNeeded / SubmitIntro, SurveyWanted / SubmitSurvey /
/// SkipSurvey (CONTRACT.md).
/// A finished run is sent as one gzipped container (FRRUN1: name TAB length LF bytes LF, per file) to the line's
/// Cloudflare Worker (Tools/runlog/worker), at the run's end once its survey is answered or skipped, at the next run's
/// start, and 5 s after launch. Markers in the run folder: end, consent, ready, uploaded, attempts.
/// </summary>
public static partial class FrontRoomsRunLog
{
    /// <summary>The consent card's text version: a new version asks again.</summary>
    public const int ConsentVersion = 1;
    /// <summary>The largest upload (bytes, after gzip).</summary>
    public const int MaxUploadBytes = 4 * 1024 * 1024;

    const string KeyConsent = "FrontRooms.RunLog.Consent";
    const string KeyConsentVersion = "FrontRooms.RunLog.ConsentVersion";
    const string KeyConsentAt = "FrontRooms.RunLog.ConsentAt";
    const string KeyInstall = "FrontRooms.RunLog.Install";
    const string KeyIntro = "FrontRooms.RunLog.Intro";

    static readonly string[] PackFiles = { "run.json", "survey.json", "events.csv", "trace.csv", "v1_events.csv" };

    static Dictionary<string, string> config;
    static string surveyFolder;
    static bool uploading;
#if UNITY_IOS && !UNITY_EDITOR
    static int testFlight = -1;
#endif
    static string bundleNumber;

    // ---------- the cards' API ----------

    /// <summary>A random id for this install (32 hex), kept in PlayerPrefs; ResetInstallId makes a new one.</summary>
    public static string InstallId { get; private set; } = "";
    /// <summary>Its first 8 characters: what a player quotes to have their runs deleted.</summary>
    public static string InstallIdShort => InstallId.Length >= 8 ? InstallId.Substring(0, 8) : InstallId;

    /// <summary>True only in a TestFlight build (iOS: sandbox receipt; Mac: playtest=1 in the config). Never in the Editor.</summary>
    public static bool PlaytestBuild
    {
        get
        {
#if UNITY_EDITOR
            return false;
#elif UNITY_IOS
            if (testFlight < 0)
            {
                testFlight = 0;
                try { testFlight = FRRunLogIsTestFlight() != 0 ? 1 : 0; } catch (Exception) { testFlight = 0; }
            }
            return testFlight == 1;
#elif UNITY_STANDALONE_OSX
            return Cfg("playtest") == "1";
#else
            return false;
#endif
        }
    }

    /// <summary>0 not asked (or asked for an older card), 1 agreed, 2 declined.</summary>
    public static int ConsentState
    {
        get
        {
            try { return PlayerPrefs.GetInt(KeyConsentVersion, 0) == ConsentVersion ? PlayerPrefs.GetInt(KeyConsent, 0) : 0; }
            catch (Exception) { return 0; }
        }
    }

    /// <summary>Show the consent card (before the first run of a TestFlight build).</summary>
    public static bool ConsentNeeded => !broken && PlaytestBuild && ConsentState == 0;

    /// <summary>The player's answer on the consent card, or a change in settings. Declining stops all sending; the run
    /// files stay on the device as v1's log always has.</summary>
    public static void SetConsent(bool yes)
    {
        try
        {
            PlayerPrefs.SetInt(KeyConsent, yes ? 1 : 2);
            PlayerPrefs.SetInt(KeyConsentVersion, ConsentVersion);
            PlayerPrefs.SetString(KeyConsentAt, DateTime.Now.ToString("yyyy-MM-ddTHH:mm:sszzz", CultureInfo.InvariantCulture));
            PlayerPrefs.Save();
        }
        catch (Exception e) { Fail("consent", e); }
        Row("consent", yes ? "yes" : "no");
        if (yes) KickUpload();
    }

    /// <summary>Show the two first questions (once per build version, after consent).</summary>
    public static bool IntroNeeded
    {
        get
        {
            if (broken || !PlaytestBuild || ConsentState != 1) return false;
            var s = PlayerPrefs.GetString(KeyIntro, "");
            int bar = s.IndexOf('|');
            return bar < 0 || s.Substring(0, bar) != Application.version;
        }
    }

    /// <summary>playedBefore: 0 skipped, 1 never, 2 once, 3 several times. hearing: 0 skipped, 1 headphones, 2 speaker,
    /// 3 muted.</summary>
    public static void SubmitIntro(int playedBefore, int hearing)
    {
        try
        {
            PlayerPrefs.SetString(KeyIntro, Application.version + "|" + playedBefore.ToString(CultureInfo.InvariantCulture) + "|" + hearing.ToString(CultureInfo.InvariantCulture));
            PlayerPrefs.Save();
        }
        catch (Exception e) { Fail("intro", e); }
        Row("intro", "played before " + playedBefore.ToString(CultureInfo.InvariantCulture) + ", hearing " + hearing.ToString(CultureInfo.InvariantCulture));
    }

    /// <summary>True from a run's end (RunEnded) until its card is answered or skipped, in a TestFlight build after consent.</summary>
    public static bool SurveyWanted => !broken && surveyFolder != null;

    /// <summary>This build's rotating question (the config's rotating=, 10_design.md section 4.2).</summary>
    public static string RotatingQuestionId => Cfg("rotating");

    /// <summary>The privacy notice the consent card links to (the config's privacy=).</summary>
    public static string PrivacyUrl => Cfg("privacy");

    /// <summary>The post-run card's answers for the run that just ended.</summary>
    public static void SubmitSurvey(FrontRoomsRunSurvey answers)
    {
        if (surveyFolder == null || answers == null) return;
        var d = new Dictionary<string, object>();
        d["skipped"] = false;
        d["lost"] = answers.lost;
        d["scared"] = answers.scared;
        d["warned_by"] = WarnedBy(answers.warnedBy);
        var rot = new Dictionary<string, object>();
        rot["id"] = string.IsNullOrEmpty(answers.rotatingId) ? RotatingQuestionId : answers.rotatingId;
        rot["answer"] = answers.rotatingAnswer ?? "";
        d["rotating"] = rot;
        d["note"] = answers.note ?? "";
        FinishSurvey(d);
    }

    /// <summary>The post-run card closed without answers.</summary>
    public static void SkipSurvey()
    {
        if (surveyFolder == null) return;
        var d = new Dictionary<string, object>();
        d["skipped"] = true;
        FinishSurvey(d);
    }

    /// <summary>A new install id (a settings row; a player who wants a fresh start).</summary>
    public static void ResetInstallId()
    {
        try { PlayerPrefs.DeleteKey(KeyInstall); } catch (Exception) { }
        LoadInstall();
    }

    // ---------- inside ----------

    static void FinishSurvey(Dictionary<string, object> d)
    {
        var folder = surveyFolder;
        surveyFolder = null;
        d["outcome"] = outcome ?? "";
        d["floor"] = floor;
        d["answered_local"] = DateTime.Now.ToString("yyyy-MM-ddTHH:mm:sszzz", CultureInfo.InvariantCulture);
        try { WriteAtomic(Path.Combine(folder, "survey.json"), FrontRoomsRunLogJson.Write(d)); }
        catch (Exception e) { Fail("survey", e); }
        if (Running && folder == RunFolder)
        {
            surveyMem = d;
            Row("survey", FrontRoomsRunLogJson.Write(d));
            SaveRunJson();
        }
        if (HasMarker(folder, "end"))
        {
            WriteMarker(folder, "ready", "survey");
            KickUpload();
        }
    }

    static List<object> WarnedBy(int bits)
    {
        var l = new List<object>();
        if ((bits & 1) != 0) l.Add("lights");
        if ((bits & 2) != 0) l.Add("sound");
        if ((bits & 4) != 0) l.Add("arrows");
        if ((bits & 8) != 0) l.Add("phone");
        if ((bits & 16) != 0) l.Add("saw_it");
        if ((bits & 32) != 0) l.Add("nothing");
        if ((bits & 64) != 0) l.Add("never_came");
        return l;
    }

    static Dictionary<string, object> IntroAnswers()
    {
        string s;
        try { s = PlayerPrefs.GetString(KeyIntro, ""); } catch (Exception) { return null; }
        var p = s.Split('|');
        if (p.Length < 3) return null;
        var d = new Dictionary<string, object>();
        d["version"] = p[0];
        d["played_before"] = p[1];
        d["hearing"] = p[2];
        return d;
    }

    static void LoadInstall()
    {
        try
        {
            var id = PlayerPrefs.GetString(KeyInstall, "");
            if (id.Length != 32)
            {
                id = Guid.NewGuid().ToString("N");
                PlayerPrefs.SetString(KeyInstall, id);
                PlayerPrefs.Save();
            }
            InstallId = id;
        }
        catch (Exception e) { Fail("install id", e); }
    }

    static string Cfg(string key)
    {
        if (config == null)
        {
            config = new Dictionary<string, string>();
            try
            {
                var asset = Resources.Load<TextAsset>("FrontRoomsRunLogConfig");
                if (asset != null)
                    foreach (var raw in asset.text.Split('\n'))
                    {
                        var l = raw.Trim();
                        if (l.Length == 0 || l[0] == '#') continue;
                        int eq = l.IndexOf('=');
                        if (eq <= 0) continue;
                        config[l.Substring(0, eq).Trim()] = l.Substring(eq + 1).Trim();
                    }
            }
            catch (Exception e) { Fail("config", e); }
        }
        string v;
        return config.TryGetValue(key, out v) ? v : "";
    }

    static string BundleNumberCached()
    {
        if (bundleNumber != null) return bundleNumber;
        bundleNumber = "";
#if UNITY_IOS && !UNITY_EDITOR
        try { bundleNumber = FRRunLogBundleVersion() ?? ""; } catch (Exception) { bundleNumber = ""; }
#endif
        if (bundleNumber.Length == 0) bundleNumber = Cfg("build_number");
        return bundleNumber;
    }

    // ---------- iOS ----------

#if UNITY_IOS && !UNITY_EDITOR
    [DllImport("__Internal")] static extern int FRRunLogIsTestFlight();
    [DllImport("__Internal")] static extern int FRRunLogThermalState();
    [DllImport("__Internal")] static extern int FRRunLogAudioRoute();
    [DllImport("__Internal")] static extern float FRRunLogOutputVolume();
    [DllImport("__Internal")] static extern string FRRunLogBundleVersion();
#endif

    static int NativeThermal()
    {
#if UNITY_IOS && !UNITY_EDITOR
        try { return FRRunLogThermalState(); } catch (Exception) { return -1; }
#else
        return -1;
#endif
    }

    static int NativeAudioRoute()
    {
#if UNITY_IOS && !UNITY_EDITOR
        try { return FRRunLogAudioRoute(); } catch (Exception) { return -1; }
#else
        return -1;
#endif
    }

    static float NativeVolume()
    {
#if UNITY_IOS && !UNITY_EDITOR
        try { return FRRunLogOutputVolume(); } catch (Exception) { return -1f; }
#else
        return -1f;
#endif
    }

    // ---------- the app ----------

    internal static void AppPaused(bool background)
    {
        if (Running)
        {
            Row("app", background ? "background" : "foreground");
            if (background) Flush();
        }
        if (!background) KickUpload();
    }

    /// <summary>The app is closing. The run is ended as "quit" by MapRunEnded, which the game raises in its OnDestroy after
    /// saving v1's file; here only the files are flushed, and a run with no map left is closed at once.</summary>
    internal static void AppQuitting()
    {
        quitting = true;
        if (!Running) return;
        if (world == null) EndRun("quit");
        else Flush();
    }

    /// <summary>At launch: a run with no end marker was killed (the app closed in the background); every finished run
    /// becomes ready; the oldest folders beyond KeepRuns go when they are sent or never will be.</summary>
    static void PrepareStoredRuns()
    {
        string[] dirs;
        try
        {
            var root = RunsRoot();
            if (!Directory.Exists(root)) return;
            dirs = Directory.GetDirectories(root);
        }
        catch (Exception e) { Fail("scan", e); return; }
        Array.Sort(dirs, StringComparer.Ordinal);
        foreach (var d in dirs)
        {
            if (!HasMarker(d, "end"))
            {
                WriteMarker(d, "end", "killed");
                if (PlaytestBuild && ConsentState == 1) WriteMarker(d, "consent", ConsentVersion.ToString(CultureInfo.InvariantCulture));
            }
            if (!HasMarker(d, "ready")) WriteMarker(d, "ready", "launch");
        }
        int extra = dirs.Length - KeepRuns;
        for (int i = 0; i < dirs.Length && extra > 0; i++)
        {
            var d = dirs[i];
            if (!HasMarker(d, "uploaded") && HasMarker(d, "consent")) continue;
            try { Directory.Delete(d, true); extra--; }
            catch (Exception e) { Fail("cleanup", e); }
        }
    }

    static IEnumerator KickLater(float seconds)
    {
        yield return new WaitForSecondsRealtime(seconds);
        KickUpload();
    }

    static void KickUpload()
    {
        if (host == null || uploading || broken) return;
        if (!PlaytestBuild || ConsentState != 1 || string.IsNullOrEmpty(Cfg("endpoint"))) return;
        if (Application.internetReachability == NetworkReachability.NotReachable) return;
        try { host.StartCoroutine(UploadPending()); }
        catch (Exception e) { Fail("upload start", e); }
    }

    static IEnumerator UploadPending()
    {
        uploading = true;
        string[] dirs = null;
        try
        {
            var root = RunsRoot();
            if (Directory.Exists(root))
            {
                dirs = Directory.GetDirectories(root);
                Array.Sort(dirs, StringComparer.Ordinal);
            }
        }
        catch (Exception e) { Fail("upload scan", e); }
        int sent = 0;
        if (dirs != null)
            for (int i = 0; i < dirs.Length && sent < 5; i++)
            {
                var d = dirs[i];
                if (Running && d == RunFolder) continue;
                if (!HasMarker(d, "end") || !HasMarker(d, "ready") || !HasMarker(d, "consent") || HasMarker(d, "uploaded")) continue;
                byte[] body;
                bool gz;
                if (!Pack(d, out body, out gz)) { WriteMarker(d, "uploaded", "not sent: unreadable or too large"); continue; }
                var req = MakeRequest(d, body, gz);
                if (req == null) break;
                yield return req.SendWebRequest();
                bool ok = req.result == UnityWebRequest.Result.Success && req.responseCode >= 200 && req.responseCode < 300;
                long code = req.responseCode;
                req.Dispose();
                sent++;
                if (ok) WriteMarker(d, "uploaded", DateTime.Now.ToString("yyyy-MM-ddTHH:mm:sszzz", CultureInfo.InvariantCulture) + " " + code.ToString(CultureInfo.InvariantCulture));
                else { BumpAttempts(d); break; }
            }
        uploading = false;
    }

    static UnityWebRequest MakeRequest(string folder, byte[] body, bool gz)
    {
        try
        {
            var req = new UnityWebRequest(Cfg("endpoint").TrimEnd('/') + "/v1/runs", UnityWebRequest.kHttpVerbPOST);
            req.uploadHandler = new UploadHandlerRaw(body);
            req.uploadHandler.contentType = "application/octet-stream";
            req.downloadHandler = new DownloadHandlerBuffer();
            req.timeout = 30;
            req.SetRequestHeader("X-FR-App", "frontrooms");
            req.SetRequestHeader("X-FR-Schema", Schema.ToString(CultureInfo.InvariantCulture));
            req.SetRequestHeader("X-FR-Run", Path.GetFileName(folder));
            req.SetRequestHeader("X-FR-Install", InstallId);
            req.SetRequestHeader("X-FR-Build", Application.version + " (" + BundleNumberCached() + ")");
            req.SetRequestHeader("X-FR-Platform", Application.platform.ToString());
            req.SetRequestHeader("X-FR-Enc", gz ? "gzip" : "identity");
            return req;
        }
        catch (Exception e) { Fail("request", e); return null; }
    }

    static void BumpAttempts(string folder)
    {
        int n = 0;
        try
        {
            var p = Path.Combine(folder, "attempts");
            if (File.Exists(p)) int.TryParse(File.ReadAllText(p).Trim(), out n);
        }
        catch (Exception) { n = 0; }
        n++;
        WriteMarker(folder, "attempts", n.ToString(CultureInfo.InvariantCulture));
        if (n >= 20) WriteMarker(folder, "uploaded", "not sent: gave up after 20 tries");
    }

    /// <summary>The run folder's files in one container, gzipped (identity if gzip is unavailable).</summary>
    static bool Pack(string folder, out byte[] body, out bool gzipped)
    {
        body = null;
        gzipped = false;
        try
        {
            byte[] plain;
            using (var raw = new MemoryStream())
            {
                var head = Encoding.ASCII.GetBytes("FRRUN1\n");
                raw.Write(head, 0, head.Length);
                foreach (var name in PackFiles)
                {
                    var p = Path.Combine(folder, name);
                    if (!File.Exists(p)) continue;
                    var bytes = File.ReadAllBytes(p);
                    var h = Encoding.ASCII.GetBytes(name + "\t" + bytes.Length.ToString(CultureInfo.InvariantCulture) + "\n");
                    raw.Write(h, 0, h.Length);
                    raw.Write(bytes, 0, bytes.Length);
                    raw.WriteByte((byte)'\n');
                }
                plain = raw.ToArray();
            }
            try
            {
                using (var zipped = new MemoryStream())
                {
                    using (var gz = new GZipStream(zipped, System.IO.Compression.CompressionLevel.Optimal, true))
                        gz.Write(plain, 0, plain.Length);
                    body = zipped.ToArray();
                    gzipped = true;
                }
            }
            catch (Exception)
            {
                body = plain;
                gzipped = false;
            }
            return body != null && body.Length <= MaxUploadBytes;
        }
        catch (Exception e)
        {
            Fail("pack", e);
            return false;
        }
    }
}

/// <summary>The post-run card's answers (FrontRoomsRunLog.SubmitSurvey). 0 means skipped.</summary>
[Serializable]
public sealed class FrontRoomsRunSurvey
{
    /// <summary>"How lost did you feel?" 1 never - 5 always.</summary>
    public int lost;
    /// <summary>"How scared were you?" 1 not at all - 5 very.</summary>
    public int scared;
    /// <summary>"What warned you?" bits: 1 lights, 2 sound, 4 wall arrows, 8 phone, 16 saw it, 32 nothing, 64 nothing came.</summary>
    public int warnedBy;
    /// <summary>The rotating question's id (FrontRoomsRunLog.RotatingQuestionId when empty) and its answer.</summary>
    public string rotatingId;
    public string rotatingAnswer;
    /// <summary>"One thing you would change" (optional free text).</summary>
    public string note;
}
