using System;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.Text;
using UnityEngine;

/// <summary>
/// Run log v2 (line telemetry, player data and telemetry research; Red 2026-12-09, decisions D1-D6 in that line's chat). A richer record of
/// each run for the designers, sent from TestFlight builds after the player agrees. Spec: Documentation/research/player_data/
/// 10_design.md section 3. API for the other lines: Documentation/research/player_data/CONTRACT.md.
/// - One folder per run in persistentDataPath/runs/yyyyMMdd-HHmmss-runid:
///   events.csv (v1's six columns first, then rt, x, z, leg, relay, warn, lost, phone),
///   trace.csv (2 samples a second on the real clock), run.json (the summary), survey.json (the player's answers) and
///   v1_events.csv (v1's own file for the same run, copied at the end).
/// - Other lines add rows (Row), trace columns (Column) and run.json blocks (Block) and never edit these files.
/// - It only reads public state and listens to public events: it changes nothing in play. Inert in WebGL players.
/// - Every entry point catches its own exceptions; after repeated failures the log turns itself off for the session.
/// - ASCII; no tuples; nothing is allocated per frame (each 0.5 s sample allocates a few short strings).
/// </summary>
public static partial class FrontRoomsRunLog
{
    public const int Schema = 2;
    /// <summary>Seconds between trace samples (2 Hz, 10_design.md section 3.4).</summary>
    public const float SampleSeconds = 0.5f;
    /// <summary>Seconds between flushes of events.csv and trace.csv and rewrites of run.json.</summary>
    public const float FlushSeconds = 10f;
    /// <summary>A frame at least this long is a hitch row (milliseconds), at most one row a second.</summary>
    public const float HitchRowMs = 100f;
    /// <summary>Run folders kept on the device; the oldest uploaded or never-to-be-sent ones go first.</summary>
    public const int KeepRuns = 60;

    public const string EventsHeader = "time_s,event,detail,relay_m,floor,session,rt,x,z,leg,relay,warn,lost,phone";

    static readonly CultureInfo Inv = CultureInfo.InvariantCulture;

    // ---------- the API for every line ----------

    /// <summary>True from a run's start (FrontRooms3DGame.MapRunStarted) to its end (MapRunEnded, quit).</summary>
    public static bool Running { get; private set; }
    /// <summary>The running (or last) run's id: 8 hex characters.</summary>
    public static string RunId { get; private set; } = "";
    /// <summary>The running (or last) run's folder.</summary>
    public static string RunFolder { get; private set; } = "";
    /// <summary>A run started (its id).</summary>
    public static event Action<string> RunStarted;
    /// <summary>A run ended, once per run, with its outcome: "caught" at the catch; otherwise "ended" (restart, END RUN,
    /// a scene change) or "quit". The post-run card shows on this when SurveyWanted is true.</summary>
    public static event Action<string> RunEnded;

    /// <summary>One events.csv row in the running run; dropped between runs. kind: short lower-case words, no comma;
    /// detail: free text (quoted). Main thread only.</summary>
    public static void Row(string kind, string detail)
    {
        if (!Running || eventsOut == null || string.IsNullOrEmpty(kind)) return;
        try
        {
            line.Length = 0;
            line.Append(gameT.ToString("0.000", Inv)).Append(',');
            AppendCell(line, kind).Append(",\"");
            if (!string.IsNullOrEmpty(detail))
                line.Append(detail.Replace("\"", "\"\"").Replace('\n', ' ').Replace('\r', ' '));
            line.Append("\",");
            line.Append(RelayMetres().ToString("0.00", Inv)).Append(',');
            line.Append(floor.ToString(Inv)).Append(',');
            line.Append(session.ToString(Inv)).Append(',');
            line.Append(RealT().ToString("0.0", Inv)).Append(',');
            if (player != null)
            {
                var p = player.position;
                line.Append(p.x.ToString("0.0", Inv)).Append(',').Append(p.z.ToString("0.0", Inv));
            }
            else line.Append(',');
            line.Append(',').Append(legIndex.ToString(Inv));
            line.Append(',').Append(relay != null ? relay.State.ToString() : "");
            line.Append(',').Append(WarnStage().ToString(Inv));
            line.Append(',').Append(LostStage().ToString(Inv));
            line.Append(',').Append(PhoneState().ToString(Inv));
            eventsOut.WriteLine(line.ToString());
        }
        catch (Exception e) { Fail("row", e); }
    }

    /// <summary>A trace column, read at every sample. Register before a run starts (at boot, or in a MapRunStarted
    /// handler subscribed before this log's); the header is fixed for the run. A name already registered (a built-in
    /// included) is replaced in place. The getter returns a short value and must not throw; a value with a comma or a
    /// quote is quoted.</summary>
    public static void Column(string name, Func<string> getter)
    {
        if (string.IsNullOrEmpty(name) || getter == null) return;
        for (int i = 0; i < cols.Count; i++)
            if (cols[i].name == name)
            {
                if (!builtinPhase) cols[i].get = getter;   // another line's column is never replaced by a built-in
                return;
            }
        cols.Add(new Col { name = name, get = getter });
    }

    /// <summary>A run.json block, read at every save: return a string, bool, int, long, float, double, an
    /// IDictionary&lt;string, object&gt; or an IList of those. A null getter removes the block.</summary>
    public static void Block(string name, Func<object> getter)
    {
        if (string.IsNullOrEmpty(name)) return;
        if (getter == null) blocks.Remove(name); else blocks[name] = getter;
    }

    // ---------- state ----------

    sealed class Col { public string name; public Func<string> get; }
    static readonly List<Col> cols = new List<Col>();
    static readonly List<Col> traceCols = new List<Col>();
    static readonly Dictionary<string, Func<object>> blocks = new Dictionary<string, Func<object>>();
    static readonly StringBuilder line = new StringBuilder(512);
    static StreamWriter eventsOut, traceOut;
    static double runStartRt, lastFlushRt, lastSampleRt;
    static float gameT;
    static DateTime runStartLocal;
    static string outcome;
    static bool endedRaised, broken, builtinPhase;
    static int session, failures;

    static float RealT() => Running ? (float)(Time.realtimeSinceStartupAsDouble - sceneRt) : 0f;

    static string RunsRoot() => Path.Combine(Application.persistentDataPath, "runs");

    static void StartRun()
    {
        if (broken) return;
        if (surveyFolder != null)
        {
            // The last run's card was never answered: send that run without it.
            if (HasMarker(surveyFolder, "end")) WriteMarker(surveyFolder, "ready", "no answer");
            surveyFolder = null;
        }
        try
        {
            RunId = NewId8();
            runStartLocal = DateTime.Now;
            RunFolder = Path.Combine(RunsRoot(), runStartLocal.ToString("yyyyMMdd-HHmmss", Inv) + "-" + RunId);
            Directory.CreateDirectory(RunFolder);
            var enc = new UTF8Encoding(false);
            eventsOut = new StreamWriter(Path.Combine(RunFolder, "events.csv"), false, enc);
            eventsOut.WriteLine(EventsHeader);
            traceCols.Clear();
            traceCols.AddRange(cols);
            traceOut = new StreamWriter(Path.Combine(RunFolder, "trace.csv"), false, enc);
            line.Length = 0;
            for (int i = 0; i < traceCols.Count; i++) { if (i > 0) line.Append(','); line.Append(traceCols[i].name); }
            traceOut.WriteLine(line.ToString());
        }
        catch (Exception e)
        {
            Fail("start", e);
            CloseFiles();
            return;
        }
        session = PlayerPrefs.GetInt("FrontRooms.EventsSession", 0);
        gameT = 0f;
        outcome = null;
        endedRaised = false;
        runStartRt = Time.realtimeSinceStartupAsDouble;
        lastFlushRt = runStartRt;
        lastSampleRt = runStartRt - SampleSeconds;
        lastSampleGameT = 0f;
        Running = true;
        ResetRunSummary();
        Row("run", RunMeta());
        TitleRows();
        try { RunStarted?.Invoke(RunId); } catch (Exception e) { Fail("RunStarted handler", e); }
    }

    /// <summary>The run's end: the files closed, run.json final, the markers for the upload.</summary>
    static void EndRun(string how)
    {
        if (!Running) return;
        if (outcome == null) outcome = how;
        if (how != "caught" && !caughtRowWritten) Row("outcome", outcome);
        CloseLegAndFloor(outcome);
        Running = false;
        SaveRunJson();
        CloseFiles();
        CopyV1Events();
        var folder = RunFolder;
        WriteMarker(folder, "end", outcome);
        if (PlaytestBuild && ConsentState == 1) WriteMarker(folder, "consent", ConsentVersion.ToString(Inv));
        if (!endedRaised) RaiseEnded(outcome);
        if (surveyFolder != folder) WriteMarker(folder, "ready", "no survey");
        UnhookRelay();
        KickUpload();
    }

    static void RaiseEnded(string how)
    {
        endedRaised = true;
        surveyFolder = PlaytestBuild && ConsentState == 1 ? RunFolder : null;
        try { RunEnded?.Invoke(how); } catch (Exception e) { Fail("RunEnded handler", e); }
    }

    static void Flush()
    {
        lastFlushRt = Time.realtimeSinceStartupAsDouble;
        try
        {
            if (eventsOut != null) eventsOut.Flush();
            if (traceOut != null) traceOut.Flush();
        }
        catch (Exception e) { Fail("flush", e); }
        SaveRunJson();
    }

    static void CloseFiles()
    {
        try { if (eventsOut != null) eventsOut.Dispose(); } catch (Exception) { }
        try { if (traceOut != null) traceOut.Dispose(); } catch (Exception) { }
        eventsOut = null;
        traceOut = null;
    }

    static void SaveRunJson()
    {
        if (string.IsNullOrEmpty(RunFolder)) return;
        try
        {
            var root = RunSummary();
            foreach (var kv in blocks)
            {
                object v = null;
                try { v = kv.Value(); } catch (Exception e) { Fail("block " + kv.Key, e); }
                if (v != null) root[kv.Key] = v;
            }
            WriteAtomic(Path.Combine(RunFolder, "run.json"), FrontRoomsRunLogJson.Write(root));
        }
        catch (Exception e) { Fail("run.json", e); }
    }

    static void Sample(double now)
    {
        if (traceOut == null) return;
        try
        {
            line.Length = 0;
            for (int i = 0; i < traceCols.Count; i++)
            {
                if (i > 0) line.Append(',');
                string v;
                try { v = traceCols[i].get(); } catch (Exception) { v = ""; }
                AppendCell(line, v);
            }
            traceOut.WriteLine(line.ToString());
        }
        catch (Exception e) { Fail("trace", e); }
    }

    // ---------- helpers ----------

    static StringBuilder AppendCell(StringBuilder sb, string v)
    {
        if (string.IsNullOrEmpty(v)) return sb;
        if (v.IndexOf(',') < 0 && v.IndexOf('"') < 0 && v.IndexOf('\n') < 0) return sb.Append(v);
        return sb.Append('"').Append(v.Replace("\"", "\"\"").Replace('\n', ' ')).Append('"');
    }

    static string F1(float v) => float.IsNaN(v) || float.IsInfinity(v) ? "" : v.ToString("0.0", Inv);
    static string F2(float v) => float.IsNaN(v) || float.IsInfinity(v) ? "" : v.ToString("0.00", Inv);

    static string NewId8()
    {
        var g = Guid.NewGuid().ToString("N");
        return g.Substring(0, 8);
    }

    static void WriteAtomic(string path, string text)
    {
        var tmp = path + ".tmp";
        File.WriteAllText(tmp, text, new UTF8Encoding(false));
        if (File.Exists(path)) File.Delete(path);
        File.Move(tmp, path);
    }

    static void WriteMarker(string folder, string name, string text)
    {
        if (string.IsNullOrEmpty(folder)) return;
        try { File.WriteAllText(Path.Combine(folder, name), text ?? "", new UTF8Encoding(false)); }
        catch (Exception e) { Fail("marker " + name, e); }
    }

    static bool HasMarker(string folder, string name)
    {
        try { return File.Exists(Path.Combine(folder, name)); } catch (Exception) { return false; }
    }

    /// <summary>v1's events-*.csv for this run, copied as v1_events.csv: the file written last, since this run began (the
    /// game saves it in OnDestroy before MapRunEnded). By write time, not by name: v1 names its files in the device's
    /// calendar. Until level design forwards v1's rows through Row, the upload carries both files.</summary>
    static void CopyV1Events()
    {
        try
        {
            var from = runStartLocal.AddSeconds(-1);
            string best = null;
            DateTime bestTime = DateTime.MinValue;
            foreach (var f in Directory.GetFiles(Application.persistentDataPath, "events-*.csv"))
            {
                var t = File.GetLastWriteTime(f);
                if (t < from) continue;
                if (best == null || t > bestTime) { best = f; bestTime = t; }
            }
            if (best != null) File.Copy(best, Path.Combine(RunFolder, "v1_events.csv"), true);
        }
        catch (Exception e) { Fail("v1 copy", e); }
    }

    static void Fail(string where, Exception e)
    {
        failures++;
        if (failures <= 5) Debug.LogWarning("[FR runlog] " + where + ": " + e.Message);
        if (failures >= 50 && !broken)
        {
            broken = true;
            Running = false;
            CloseFiles();
            Debug.LogWarning("[FR runlog] too many failures: off for this session");
        }
    }
}
