using System;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.Reflection;
using System.Text;
using UnityEditor.SceneManagement;
using UnityEngine;

/// <summary>
/// The guard's phone's take shot (FrontRoomsPhoneTakeShot, FrontRoomsPhoneBody's flight; structures_assets/phone_take_shot/design.md
/// section 14). Edit mode, headless, no menu item and no InitializeOnLoad hook:
///   Unity -batchmode -projectPath <project> -buildTarget OSXUniversal -executeMethod FrontRoomsPhoneTakeShotTests.RunBatch -quit [-ptsTestOut dir]
/// Default output: <project>/Verification/phone_take_shot/tests (tests.json, log.txt). Takes seconds.
///   P1  pose D: 0.20 m below the eye, 52 degrees down at the subject, the canonical stand about 0.25 m in, the travel's clamps,
///       at most 0.60 m in, never backing away, at least 0.30 m out.
///   P2  the beat table's order (Lift, Commit, Land, End; the cancel window, the HUD, the pocket's beat); every take to the hand
///       (DefaultLaterRuns == Raise, design 17.1); the guide's numbers (0.30 s after Up: 1.40 s; the HUD back at 1.25 s).
///   P3  the flight's lens: exactly the commit's at s = 0 and the registered one at s = 1; the glass's size log-linear between;
///       a roll changes no size; the desktop 1080p frame table (glass centre and height) within a pixel.
///   P4  a whole take on a rig in an empty scene, frame-stepped at 60 fps in the game's order (the rig's Tick, then the take's
///       LateUpdate): the dip and the FOV, the 50 mm lift and the face toward the lens at the commit, the locks freed at the commit,
///       the pocket rising toward the lens first, then heading for the frame's lower-right corner region and out of view, its lowest
///       point 5 cm or more over its rest height in every frame until hidden (the path itself, no lift needed), the handset destroyed,
///       the camera home and closed() once at the end (1.35 s).
///   P5  closed() exactly once on every path: done, a cancel by S at 0.40 s, an early E swallowed, the Relay before and after the
///       commit, the rig dropping the shot (an abort), the run's end; and never on a refusal (no rig slot). P5a: the no-body take's
///       raise is the core's own RaiseOnMap (from the right edge), not I2 (design 17.1; LastRaise names it).
///   P6  no allocation in the take's frames (the desk, the pocket).
///   P7  the fix round's pure parts: the landing on its design frame over the take's float clock (f66, not f67), the flight
///       stand-in's scale (1 at the commit, 0 by s = 0.35, smooth and monotone) and its place (exactly the handset's at the commit;
///       later on the camera's ray through the drawn glass centre, as large as drawn).
///   P8  the pocket's clearance holds where the path alone would not: a take pressed from 1.6 m (the dip cannot reach the 52 degree
///       look, so the camera-relative path would sink under the desk top): the lowest point 5 cm or more over the rest height in every
///       frame until hidden, the clearance's lift doing it, the handset out of view before its end.
///   P9  the guide's deal (GuideDeal, design 17.3 and 17.12): a normal take with the phone body flying it deals PutAway once, at
///       1.40 s (f84, after the take's End); a take bent aside by RUN deals BringBack once, at its End; the pocket ending BringBack at
///       its End; the no-body fallback PutAway 0.30 s after the core's Up; a refused take nothing; nothing once torn down (mid-take,
///       and while the deal waits past the End); the pause holds it (the deal's clock stands still); no allocation while it waits.
///       The body is built here (FrontRoomsPhoneBody.Create, edit mode) and set runInEditMode so its OnEnable runs and it may fly.
///   P10 ShellRect / PanelRect (FrontRoomsPhoneBody, design 17.5): the headless body's outline through its registered view on the
///       iPhone 16 Pro's frame within 3 pt of the films' measures (the shell's edges 466.3 / 864.0, the lit panel 524.0-805.7 x
///       15.7-383.0), on the desktop's within 4 px (1448 / 1895; 1513-1829 x 410-825); the shell is not the rocker or the knob; the
///       readings' fallbacks without a core.
/// ASCII only, no tuples (RULES 13).
/// </summary>
public static class FrontRoomsPhoneTakeShotTests
{
    static readonly StringBuilder Log = new StringBuilder();
    sealed class Result { public string name; public bool pass; public string detail; }
    static readonly List<Result> Results = new List<Result>();
    static readonly CultureInfo Inv = CultureInfo.InvariantCulture;
    const BindingFlags SF = BindingFlags.Static | BindingFlags.NonPublic | BindingFlags.Public;
    const float Dt = 1f / 60f;
    static string outDir;
    static MethodInfo beginMethod, abortMethod, pausedMethod, sprintSetter;
    static FieldInfo phoneUpField;
    static object phoneUpDefault;
    static Action<float> step;

    public static void RunBatch()
    {
        var args = Environment.GetCommandLineArgs();
        outDir = Path.Combine(Directory.GetParent(Application.dataPath).FullName, "Verification", "phone_take_shot", "tests");
        for (var i = 0; i < args.Length - 1; i++) if (args[i] == "-ptsTestOut") outDir = args[i + 1];
        Directory.CreateDirectory(outDir);
        EditorSceneManager.NewScene(NewSceneSetup.EmptyScene, NewSceneMode.Single);
        var type = typeof(FrontRoomsPhoneTakeShot);
        beginMethod = type.GetMethod("Begin", SF);
        abortMethod = type.GetMethod("Abort", SF);
        pausedMethod = type.GetMethod("OnPaused", SF);
        phoneUpField = type.GetField("PhoneUp", SF);
        phoneUpDefault = phoneUpField != null ? phoneUpField.GetValue(null) : null;
        var sprint = typeof(FrontRooms3DGame).GetProperty("PlayerSprinting", SF);
        sprintSetter = sprint != null ? sprint.GetSetMethod(true) : null;
        var stepMethod = type.GetMethod("Step", SF);
        if (stepMethod != null) step = (Action<float>)Delegate.CreateDelegate(typeof(Action<float>), stepMethod);
        Run("P1 pose D", P1PoseD);
        Run("P2 beat table", P2Table);
        Run("P3 flight lens", P3Flight);
        Run("P4 a whole take", P4Take);
        Run("P5 closed once", P5Closed);
        Run("P6 no allocation", P6Alloc);
        Run("P7 landing frame and stand-in", P7Fix);
        Run("P8 pocket clearance", P8Clear);
        Run("P9 the guide's deal", P9Guide);
        Run("P10 shell and panel rects", P10Rects);
        var failed = 0;
        var json = new StringBuilder("{\n  \"tests\": [\n");
        for (var i = 0; i < Results.Count; i++)
        {
            var r = Results[i];
            if (!r.pass) failed++;
            json.Append("    {\"name\": \"" + Esc(r.name) + "\", \"pass\": " + (r.pass ? "true" : "false") + ", \"detail\": \"" + Esc(r.detail) + "\"}" + (i + 1 < Results.Count ? "," : "") + "\n");
        }
        json.Append("  ],\n  \"verdict\": \"" + (failed == 0 ? "PASS" : "FAIL") + " " + (Results.Count - failed) + "/" + Results.Count + "\"\n}\n");
        File.WriteAllText(Path.Combine(outDir, "tests.json"), json.ToString());
        Say("VERDICT " + (failed == 0 ? "PASS" : "FAIL") + " " + (Results.Count - failed) + "/" + Results.Count);
        File.WriteAllText(Path.Combine(outDir, "log.txt"), Log.ToString());
    }

    static string Esc(string s) { return (s ?? "").Replace("\\", "\\\\").Replace("\"", "\\\""); }
    static string F(float f) { return f.ToString("0.0000", Inv); }

    static void Say(string s)
    {
        Log.AppendLine(s);
        Debug.Log("[PhoneTakeShotTests] " + s);
    }

    static void Check(bool ok, string name, string detail)
    {
        Results.Add(new Result { name = name, pass = ok, detail = detail });
        Say((ok ? "ok   " : "FAIL ") + name + " :: " + detail);
    }

    static void Run(string title, Action body)
    {
        Say("== " + title);
        try { body(); }
        catch (Exception e) { Check(false, title + " threw", e.GetType().Name + ": " + e.Message + " @ " + (e.StackTrace ?? "").Split('\n')[0]); }
        finally { TearDown(); }
    }

    // ---------------------------------------------------------------- P1 pose D
    static void P1PoseD()
    {
        // The canonical take: the subject 0.148 m over a 0.74 m desk, the eye 1.62 m, 0.685 m flat from the subject.
        var s = new Vector3(0f, .888f, 0f);
        var e = new Vector3(0f, 1.62f, .685f);
        var d = FrontRoomsPhoneTakeShot.PoseD(s, e);
        var drop = e.y - d.position.y;
        var look = s - d.position;
        var pitch = Mathf.Asin(-look.normalized.y) * Mathf.Rad2Deg;
        var inFlat = Flat(e, s) - Flat(d.position, s);
        Check(Mathf.Abs(drop - .20f) < 1e-4f, "P1a 0.20 m below the eye", "drop " + F(drop));
        Check(Mathf.Abs(pitch - 52f) < .05f, "P1b 52 degrees down at the subject", "pitch " + F(pitch));
        Check(inFlat > .22f && inFlat < .30f, "P1c about 0.25 m in (canonical)", "in " + F(inFlat) + " m, " + F(Vector3.Distance(d.position, s)) + " m from the subject");
        var travel = FrontRoomsPhoneTakeShot.Travel(Vector3.Distance(d.position, e));
        Check(Mathf.Abs(travel - .35f) < .01f, "P1d travel 0.35 s (canonical)", "travel " + F(travel));
        Check(Mathf.Abs(FrontRoomsPhoneTakeShot.Travel(0f) - .35f) < 1e-5f && Mathf.Abs(FrontRoomsPhoneTakeShot.Travel(5f) - .55f) < 1e-5f, "P1e travel clamps 0.35..0.55",
            F(FrontRoomsPhoneTakeShot.Travel(0f)) + " / " + F(FrontRoomsPhoneTakeShot.Travel(5f)));
        var far = new Vector3(0f, 1.62f, 2.2f);
        var dFar = FrontRoomsPhoneTakeShot.PoseD(s, far);
        var inFar = Flat(far, s) - Flat(dFar.position, s);
        Check(inFar <= .6001f && inFar > .59f, "P1f at most 0.60 m in", "in " + F(inFar) + " from 2.2 m");
        var near = new Vector3(0f, 1.62f, .25f);
        var dNear = FrontRoomsPhoneTakeShot.PoseD(s, near);
        Check(Flat(dNear.position, s) <= Flat(near, s) + 1e-4f, "P1g never backing away", "D " + F(Flat(dNear.position, s)) + " m flat, the eye " + F(Flat(near, s)));
        var mid = new Vector3(0f, 1.62f, .42f);
        var dMid = FrontRoomsPhoneTakeShot.PoseD(s, mid);
        Check(Flat(dMid.position, s) >= .2999f, "P1h at least 0.30 m out", "D " + F(Flat(dMid.position, s)) + " m flat");
    }

    static float Flat(Vector3 a, Vector3 b) { a.y = 0f; b.y = 0f; return Vector3.Distance(a, b); }

    // ---------------------------------------------------------------- P2 the table
    static void P2Table()
    {
        Check(FrontRoomsPhoneTakeShot.T.LiftStart > FrontRoomsShotTimings.Unlock.CancelAfter, "P2a the lift after the cancel window opens", F(FrontRoomsPhoneTakeShot.T.LiftStart));
        Check(FrontRoomsPhoneTakeShot.T.LiftStart < FrontRoomsPhoneTakeShot.T.Commit && FrontRoomsPhoneTakeShot.T.Commit < FrontRoomsPhoneTakeShot.T.Land
            && FrontRoomsPhoneTakeShot.T.Land < FrontRoomsPhoneTakeShot.T.End, "P2b Lift < Commit < Land < End",
            F(FrontRoomsPhoneTakeShot.T.LiftStart) + " " + F(FrontRoomsPhoneTakeShot.T.Commit) + " " + F(FrontRoomsPhoneTakeShot.T.Land) + " " + F(FrontRoomsPhoneTakeShot.T.End));
        Check(Mathf.Abs(FrontRoomsPhoneTakeShot.T.TurnEnd - FrontRoomsPhoneTakeShot.T.Commit) < 1e-5f && FrontRoomsPhoneTakeShot.T.LiftEnd < FrontRoomsPhoneTakeShot.T.Commit,
            "P2c the lift and the turn done by the commit", F(FrontRoomsPhoneTakeShot.T.LiftEnd) + " / " + F(FrontRoomsPhoneTakeShot.T.TurnEnd));
        Check(Mathf.Abs(FrontRoomsPhoneTakeShot.T.FlightSeconds - .55f) < 1e-5f && Mathf.Abs(FrontRoomsPhoneTakeShot.T.Land - 1.10f) < 1e-5f
            && Mathf.Abs(FrontRoomsPhoneTakeShot.T.End - 1.35f) < 1e-5f && Mathf.Abs(FrontRoomsPhoneTakeShot.T.BlendOut - .80f) < 1e-5f,
            "P2d flight 0.55, Land 1.10, the return 0.80, End 1.35",
            F(FrontRoomsPhoneTakeShot.T.FlightSeconds) + " / " + F(FrontRoomsPhoneTakeShot.T.Land) + " / " + F(FrontRoomsPhoneTakeShot.T.BlendOut) + " / " + F(FrontRoomsPhoneTakeShot.T.End));
        Check(Mathf.Abs(FrontRoomsPhoneTakeShot.T.HudUntil - FrontRoomsPhoneTakeShot.T.Land) < 1e-5f, "P2e the HUD back from the landing", F(FrontRoomsPhoneTakeShot.T.HudUntil));
        var pocketBeat = FrontRoomsPhoneTakeShot.T.Commit + FrontRoomsPhoneTakeShot.T.PocketBeatShare * FrontRoomsPhoneTakeShot.T.PocketSeconds;
        Check(Mathf.Abs(pocketBeat - .80f) < 1e-4f && FrontRoomsPhoneTakeShot.T.Commit + FrontRoomsPhoneTakeShot.T.PocketSeconds <= .9001f, "P2f the pocket's beat 0.80, its end 0.90",
            F(pocketBeat) + " / " + F(FrontRoomsPhoneTakeShot.T.Commit + FrontRoomsPhoneTakeShot.T.PocketSeconds));
        Check(Mathf.Max(FrontRoomsPhoneTakeShot.Travel(.32f), FrontRoomsPhoneTakeShot.T.FovSeconds) >= FrontRoomsShotTimings.MinFovChangeSeconds, "P2g the FOV takes 0.4 s or more",
            F(Mathf.Max(FrontRoomsPhoneTakeShot.Travel(.32f), FrontRoomsPhoneTakeShot.T.FovSeconds)));
        Check(Mathf.Abs(FrontRoomsPhoneTakeShot.MinJerk(.5f) - .5f) < 1e-6f && FrontRoomsPhoneTakeShot.MinJerk(0f) == 0f && FrontRoomsPhoneTakeShot.MinJerk(1f) == 1f,
            "P2h min-jerk ends and middle", F(FrontRoomsPhoneTakeShot.MinJerk(.5f)));
        // Red 12-11 16:3x (design 17.1): every take flies to the hand; the pocket is the switch's other end
        var defaultEnd = FrontRoomsPhoneTakeShot.DefaultLaterRuns;
        Check(defaultEnd == FrontRoomsPhoneTakeShot.TakeEnd.Raise && FrontRoomsPhoneTakeShot.LaterRuns == FrontRoomsPhoneTakeShot.TakeEnd.Raise,
            "P2i every take to the hand: DefaultLaterRuns == Raise", "DefaultLaterRuns " + defaultEnd + ", LaterRuns " + FrontRoomsPhoneTakeShot.LaterRuns);
        // the guide's deal (design 17.3): 0.30 s after Up, so 1.40 s after a normal landing; the HUD back at 1.25 s (Reduce Motion's deal)
        Check(Mathf.Abs(FrontRoomsPhoneTakeShot.GuideDealSeconds - .30f) < 1e-6f && Mathf.Abs(FrontRoomsPhoneTakeShot.T.Land + FrontRoomsPhoneTakeShot.GuideDealSeconds - 1.40f) < 1e-5f
            && Mathf.Abs(FrontRoomsPhoneTakeShot.T.GuideHudBack - 1.25f) < 1e-5f
            && FrontRoomsPhoneTakeShot.T.Commit + FrontRoomsPhoneTakeShot.T.ReduceFlightSeconds + FrontRoomsPhoneTakeShot.GuideDealSeconds < FrontRoomsPhoneTakeShot.T.GuideHudBack,
            "P2j the guide's numbers: 0.30 s after Up (1.40 s after the landing), never before the HUD is back (1.25 s)",
            "GuideDealSeconds " + F(FrontRoomsPhoneTakeShot.GuideDealSeconds) + ", Land + it " + F(FrontRoomsPhoneTakeShot.T.Land + FrontRoomsPhoneTakeShot.GuideDealSeconds)
            + ", GuideHudBack " + F(FrontRoomsPhoneTakeShot.T.GuideHudBack) + ", Reduce Motion's landing + it " + F(FrontRoomsPhoneTakeShot.T.Commit + FrontRoomsPhoneTakeShot.T.ReduceFlightSeconds + FrontRoomsPhoneTakeShot.GuideDealSeconds));
    }

    // ---------------------------------------------------------------- P3 the flight's lens
    static void P3Flight()
    {
        var glass = new Vector2(.042f, .056f);
        const float W = 1920f, H = 1080f, Near = .06f, Far = 500f;
        // the commit: the game camera at 64 degrees, the glass square on, centred, 0.650 m away (the canonical take, lift 50 mm)
        var commit = Matrix4x4.Perspective(64f, W / H, Near, Far);
        var rel0 = new Vector3(0f, 0f, .6498f);
        // the registered: the desktop 1080p ScreenRect (288 x 384 at 1526, 269), the body's own construction
        var frame = new Rect(1526f, 269f, 288f, 384f);
        var h = frame.height / H;
        var tanHalf = glass.y / (2f * FrontRoomsPhoneBody.ViewDistance * h);
        var reg = Matrix4x4.Perspective(2f * Mathf.Atan(tanHalf) * Mathf.Rad2Deg, W / H, Near, Far);
        reg.m02 = -(frame.center.x / W * 2f - 1f);
        reg.m12 = -(frame.center.y / H * 2f - 1f);
        var regPos = new Vector3(0f, 0f, FrontRoomsPhoneBody.ViewDistance);
        Vector3 p;
        Quaternion q;
        float k, share;
        var m0 = FrontRoomsPhoneBody.FlightLens(0f, commit, rel0, Quaternion.identity, 1f, reg, regPos, Quaternion.identity, 0f, glass, out p, out q, out k, out share);
        Check(m0 == commit && p == rel0, "P3a s = 0 is the commit's lens and pose exactly", "share " + F(share) + " (" + F(share * H) + " px)");
        var m1 = FrontRoomsPhoneBody.FlightLens(1f, commit, rel0, Quaternion.identity, 1f, reg, regPos, Quaternion.identity, 0f, glass, out p, out q, out k, out share);
        Check(m1 == reg && p == regPos && Mathf.Abs(k - 1f) < 1e-6f, "P3b s = 1 is the registered lens and pose exactly", "share " + F(share) + " (" + F(share * H) + " px)");
        float h0, h1;
        FrontRoomsPhoneBody.FlightLens(0f, commit, rel0, Quaternion.identity, 1f, reg, regPos, Quaternion.identity, 0f, glass, out p, out q, out k, out h0);
        FrontRoomsPhoneBody.FlightLens(1f, commit, rel0, Quaternion.identity, 1f, reg, regPos, Quaternion.identity, 0f, glass, out p, out q, out k, out h1);
        FrontRoomsPhoneBody.FlightLens(.5f, commit, rel0, Quaternion.identity, 1f, reg, regPos, Quaternion.identity, 0f, glass, out p, out q, out k, out share);
        Check(Mathf.Abs(share - Mathf.Sqrt(h0 * h1)) < 1e-5f, "P3c log-linear size", "s 0.5: " + F(share) + " vs sqrt(h0 h1) " + F(Mathf.Sqrt(h0 * h1)));
        // the drawn size follows the share mid-flight: m11 x the span / 2
        var m5 = FrontRoomsPhoneBody.FlightLens(.37f, commit, rel0, Quaternion.identity, 1f, reg, regPos, Quaternion.identity, 0f, glass, out p, out q, out k, out share);
        var drawn = m5.m11 * FrontRoomsPhoneBody.GlassSpan(p, q, k, glass) * .5f;
        Check(Mathf.Abs(drawn - share) < 1e-5f, "P3d the drawn size is the share", F(drawn) + " vs " + F(share));
        var spin = FrontRoomsPhoneBody.GlassSpan(new Vector3(0f, 0f, .5f), Quaternion.AngleAxis(90f, Vector3.forward), 1f, glass);
        var flat = FrontRoomsPhoneBody.GlassSpan(new Vector3(0f, 0f, .5f), Quaternion.identity, 1f, glass);
        Check(Mathf.Abs(spin - flat) < 1e-5f, "P3e a roll changes no size", F(spin) + " vs " + F(flat));
        // the desktop frame table (design Appendix A, the fix round's): glass centre (px, y down) and height at f37, f42, f49, f55, f61
        var ts = new[] { .015f, .129f, .472f, .790f, .973f };
        var cx = new[] { 970f, 1052f, 1295f, 1521f, 1651f };
        var cy = new[] { 540f, 540f, 556f, 588f, 615f };
        var gh = new[] { 76f, 92f, 161f, 272f, 367f };
        var worst = 0f;
        var sb = new StringBuilder();
        for (var i = 0; i < ts.Length; i++)
        {
            var s = ts[i];
            var arc = FrontRoomsPhoneTakeShot.T.FlightArc * 4f * s * (1f - s);
            var m = FrontRoomsPhoneBody.FlightLens(s, commit, rel0, Quaternion.identity, 1f, reg, regPos, Quaternion.identity, arc, glass, out p, out q, out k, out share);
            var px = (-m.m02 + 1f) * .5f * W;
            var py = (1f - (-m.m12 + 1f) * .5f) * H;
            var hp = share * H;
            worst = Mathf.Max(worst, Mathf.Max(Mathf.Abs(px - cx[i]), Mathf.Max(Mathf.Abs(py - cy[i]), Mathf.Abs(hp - gh[i]))));
            sb.Append("s " + s.ToString("0.000", Inv) + ": (" + px.ToString("0.0", Inv) + ", " + py.ToString("0.0", Inv) + ") " + hp.ToString("0.0", Inv) + " px; ");
        }
        Check(worst <= 1.01f, "P3f the 1080p frame table within a pixel", "worst " + worst.ToString("0.00", Inv) + " px; " + sb);
    }

    // ---------------------------------------------------------------- a take on a test rig
    sealed class Rig
    {
        public GameObject body, camGo, phone;
        public Camera cam;
        public FrontRoomsCameraRig rig;
        public int closed;
        public Action closeCall;
    }

    static readonly List<GameObject> made = new List<GameObject>();

    static void TearDown()
    {
        try { if (abortMethod != null) abortMethod.Invoke(null, null); } catch (Exception) { }
        FrontRoomsRigSlot.Rig = null;
        // the seam and the game's statics a P9 take may have changed, and its listener
        try { if (phoneUpField != null) phoneUpField.SetValue(null, phoneUpDefault); } catch (Exception) { }
        try { if (sprintSetter != null) sprintSetter.Invoke(null, new object[] { false }); } catch (Exception) { }
        try { if (pausedMethod != null) pausedMethod.Invoke(null, new object[] { false }); } catch (Exception) { }
        FrontRoomsPhoneTakeShot.GuideDeal -= OnGuide;
        for (var i = 0; i < made.Count; i++) if (made[i] != null) UnityEngine.Object.DestroyImmediate(made[i]);
        made.Clear();
    }

    // The guard's side of the canonical take: the handset face up on a 0.74 m desk, its top away from the eye, the eye 1.62 m high and
    // 0.67 m flat from the handset's aim point, looking at it.
    static Rig MakeRig(float stand)
    {
        var r = new Rig();
        r.body = new GameObject("PTS body");
        made.Add(r.body);
        r.camGo = new GameObject("PTS camera");
        made.Add(r.camGo);
        r.cam = r.camGo.AddComponent<Camera>();
        r.cam.fieldOfView = 76f;
        r.cam.nearClipPlane = .06f;
        r.cam.aspect = 16f / 9f;
        r.phone = new GameObject("Guard's phone");
        made.Add(r.phone);
        var shape = GameObject.CreatePrimitive(PrimitiveType.Cube);
        shape.name = "shape";
        UnityEngine.Object.DestroyImmediate(shape.GetComponent<Collider>());
        shape.transform.SetParent(r.phone.transform, false);
        shape.transform.localPosition = new Vector3(0f, .099f, -.004f);
        shape.transform.localScale = new Vector3(.067f, .198f, .038f);
        r.phone.transform.SetPositionAndRotation(new Vector3(0f, .74f + .023f, 0f), Quaternion.LookRotation(Vector3.up, Vector3.back));
        var aim = r.phone.transform.TransformPoint(new Vector3(0f, .1f, 0f));
        r.body.transform.position = new Vector3(aim.x, 0f, aim.z + stand);
        r.body.transform.rotation = Quaternion.LookRotation(Vector3.back, Vector3.up);
        r.rig = FrontRoomsCameraRig.Attach(r.body.transform, r.cam, 1.62f);
        var eye = r.body.transform.position + Vector3.up * 1.62f;
        var to = aim - eye;
        r.rig.SetBase(Mathf.Asin(-to.normalized.y) * Mathf.Rad2Deg);
        r.rig.ResetLayers();
        r.closeCall = () => r.closed++;
        return r;
    }

    static bool Begin(Rig r, FrontRoomsPhoneTakeShot.TakeEnd end)
    {
        if (beginMethod == null) throw new Exception("no FrontRoomsPhoneTakeShot.Begin");
        return (bool)beginMethod.Invoke(null, new object[] { r.phone.transform, r.closeCall, r.rig, r.cam, false, end, false });
    }

    // One frame in the game's order: the rig's Tick (the game's Update), then the take's LateUpdate.
    static void Frame(Rig r)
    {
        r.rig.Tick(Dt);
        step(Dt);
    }

    static float Down(Rig r) { return r.rig.BaseEye.position.y - r.cam.transform.position.y; }

    // ---------------------------------------------------------------- P4 a whole take
    static void P4Take()
    {
        var r = MakeRig(.67f);
        var e = r.rig.BaseEye;
        var ok = Begin(r, FrontRoomsPhoneTakeShot.TakeEnd.Pocket);
        Check(ok && FrontRoomsPhoneTakeShot.Running && r.rig.InShot, "P4a the take begins on the rig", FrontRoomsPhoneTakeShot.LastTake);
        var pivot0 = r.phone.transform.TransformPoint(new Vector3(0f, 0f, -.023f));
        var shape = r.phone.GetComponentInChildren<Renderer>();
        var rest = shape.bounds.min.y;
        float downAt40 = -1f, fovAt47 = -1f, liftAtCommit = -1f, faceErr = -1f, hiddenAt = -1f, goneAt = -1f, endAt = -1f, homeDown = -1f, homeFov = -1f;
        var glassAt80 = new Vector3(-1f, -1f, -1f);
        var glassAt70 = new Vector3(-1f, -1f, -1f);
        float commitLcdY = -1f, commitDepth = -1f, riseAt70 = -1f, depthAt70 = -1f, minClear = 9f, minClearAt = -1f;
        bool lockedBefore = false, freeAfter = false, hudOut = false;
        var committedFrame = -1;
        var clearFrames = 0;
        for (var f = 0; f < 120 && FrontRoomsPhoneTakeShot.Running; f++)
        {
            Frame(r);
            var t = FrontRoomsPhoneTakeShot.Clock;
            if (t > .39f && t < .41f) downAt40 = Down(r);
            if (t > .46f && t < .48f) fovAt47 = r.cam.fieldOfView;
            if (t > .25f && t < .5f && r.rig.MoveLocked && r.rig.LookLocked) lockedBefore = true;
            if (t > .3f && t < .5f && r.rig.HudFade > .99f) hudOut = true;
            if (committedFrame < 0 && t + 1e-4f >= FrontRoomsPhoneTakeShot.T.Commit)
            {
                committedFrame = f;
                if (r.phone != null)
                {
                    var pivot = r.phone.transform.TransformPoint(new Vector3(0f, 0f, -.023f));
                    liftAtCommit = pivot.y - pivot0.y;
                    var lcd = r.phone.transform.TransformPoint(new Vector3(0f, .1455f, .013f));
                    faceErr = Vector3.Angle(r.phone.transform.forward, FrontRoomsPhoneTakeShot.PoseDNow.position - lcd);
                    commitLcdY = lcd.y;
                    commitDepth = r.cam.transform.InverseTransformPoint(lcd).z;
                }
            }
            if (committedFrame >= 0 && f == committedFrame + 2) freeAfter = !r.rig.MoveLocked && !r.rig.LookLocked;
            var shown = r.phone != null && r.phone.activeSelf;
            // the clearance: the handset's lowest point (its box's renderer bounds) over its rest height, every frame from the commit
            // until it is hidden
            if (committedFrame >= 0 && shown)
            {
                var clear = shape.bounds.min.y - rest;
                clearFrames++;
                if (clear < minClear) { minClear = clear; minClearAt = t; }
            }
            // the rise first: the glass centre at 0.70 s against the commit's (higher, nearer the lens, still near the frame's middle)
            if (t > .69f && t < .71f && shown)
            {
                var lcd = r.phone.transform.TransformPoint(new Vector3(0f, .1455f, .013f));
                glassAt70 = r.cam.WorldToViewportPoint(lcd);
                riseAt70 = lcd.y - commitLcdY;
                depthAt70 = r.cam.transform.InverseTransformPoint(lcd).z;
            }
            // the pocket's heading: the glass centre on the frame at 0.80 s (viewport, y up)
            if (t > .79f && t < .81f && shown)
                glassAt80 = r.cam.WorldToViewportPoint(r.phone.transform.TransformPoint(new Vector3(0f, .1455f, .013f)));
            if (hiddenAt < 0f && r.phone != null && !r.phone.activeSelf) hiddenAt = t;
            if (goneAt < 0f && r.phone == null) goneAt = t;
            if (!FrontRoomsPhoneTakeShot.Running) endAt = t;
        }
        homeDown = Down(r);
        homeFov = r.cam.fieldOfView;
        Check(Mathf.Abs(downAt40 - .20f) < .003f, "P4b the dip 0.20 m down by 0.40 s", "down " + F(downAt40));
        Check(Mathf.Abs(fovAt47 - 64f) < .1f, "P4c FOV 76 -> 64 by 0.47 s", "fov " + F(fovAt47));
        Check(lockedBefore && hudOut, "P4d move and look held, the HUD out before the commit", "locked " + lockedBefore + ", hud out " + hudOut);
        Check(Mathf.Abs(liftAtCommit - .050f) < .0015f, "P4e the near end 50 mm up at the commit", "lift " + F(liftAtCommit));
        Check(faceErr >= 0f && faceErr < 1f, "P4f the face toward the lens at the commit", "angle " + F(faceErr) + " deg");
        Check(freeAfter, "P4g move and look free after the commit", "frame " + committedFrame);
        // the clearance round of 12-11 (design section 6, Appendix B; the geometry sim on this rig: rise +0.124 m and depth x0.751 at
        // viewport x 0.547 at 0.70 s; viewport (0.782, 0.194) at 0.80 s; hidden 0.850 s; lowest +0.0502 m at the commit, no lift)
        Check(riseAt70 >= .08f && commitDepth > 0f && depthAt70 > 0f && depthAt70 <= .85f * commitDepth && glassAt70.x <= .60f,
            "P4h0 the pocket rises toward the lens first (0.70 s: higher, nearer, still near the frame's middle)",
            "glass centre " + F(riseAt70) + " m over the commit's, depth " + F(depthAt70) + " of " + F(commitDepth) + " m, viewport x " + F(glassAt70.x));
        Check(glassAt80.z > 0f && glassAt80.x >= .70f && glassAt80.y <= .30f, "P4h the pocket then heads for the frame's lower-right corner region (0.80 s)",
            "glass centre at viewport (" + F(glassAt80.x) + ", " + F(glassAt80.y) + ")");
        Check(hiddenAt > 0f && hiddenAt <= .87f, "P4h2 the pocket out of view by 0.87 s", "hidden at " + F(hiddenAt));
        Check(clearFrames > 0 && minClear >= FrontRoomsPhoneTakeShot.T.PocketClear - .001f && FrontRoomsPhoneTakeShot.PocketLift <= 1e-5f,
            "P4l the handset 5 cm or more over its rest height in every frame until hidden, by the path itself",
            "lowest " + F(minClear) + " m over the rest (" + F(rest) + ") at " + F(minClearAt) + " s over " + clearFrames + " frames; the clearance's lift " + F(FrontRoomsPhoneTakeShot.PocketLift) + " m");
        Check(goneAt > 0f && goneAt <= .92f, "P4i the handset destroyed at the pocket's end (0.90)", "gone at " + F(goneAt));
        Check(endAt >= 1.34f && endAt <= 1.39f && r.closed == 1, "P4j the end at 1.35 with closed() once", "end " + F(endAt) + ", closed " + r.closed);
        Check(Mathf.Abs(homeDown) < 1e-3f && Mathf.Abs(homeFov - 76f) < .05f, "P4k the camera home, FOV 76", "down " + F(homeDown) + ", fov " + F(homeFov));
        Say("P4 eye " + e.position.ToString("F3") + "; " + FrontRoomsPhoneTakeShot.LastTake);
    }

    // ---------------------------------------------------------------- P5 closed() once on every path
    static int RunPath(string name, Action<Rig, float> poke, float pokeAt, FrontRoomsPhoneTakeShot.TakeEnd end, out bool phoneGone, out float endAt)
    {
        var r = MakeRig(.67f);
        phoneGone = false;
        endAt = -1f;
        if (!Begin(r, end)) throw new Exception(name + ": the take did not begin");
        var poked = false;
        for (var f = 0; f < 200 && FrontRoomsPhoneTakeShot.Running; f++)
        {
            // the poke in the frame's Update, before the rig's Tick (the game's input and Relay come there)
            if (!poked && FrontRoomsPhoneTakeShot.Clock + Dt >= pokeAt)
            {
                poked = true;
                poke(r, FrontRoomsPhoneTakeShot.Clock);
            }
            Frame(r);
            if (!FrontRoomsPhoneTakeShot.Running) endAt = FrontRoomsPhoneTakeShot.Clock;
        }
        phoneGone = r.phone == null;
        var closed = r.closed;
        TearDown();
        return closed;
    }

    static void P5Closed()
    {
        bool gone;
        float endAt;
        var n = RunPath("done", (r, t) => { }, 99f, FrontRoomsPhoneTakeShot.TakeEnd.Raise, out gone, out endAt);
        // design 17.1: the no-body fallback raises through the core's own RaiseOnMap (the phone from the right edge), never I2's in-hand
        // snap, although I2 is bound in this build
        var raise = FrontRoomsPhoneTakeShot.LastRaise;
        Check(n == 1 && gone && raise == FrontRoomsPhoneTakeShot.OnMapName,
            "P5a done (raise ending, no body: the pocket, then the core's RaiseOnMap, not I2)",
            "closed " + n + ", end " + F(endAt) + ", the raise called: " + (raise.Length > 0 ? raise : "none") + " (I2 " + (FrontRoomsPhoneTakeShot.InHandBound ? "bound" : "absent") + ")");
        n = RunPath("cancel S", (r, t) => r.rig.Consume(ShotInput.Back), .40f, FrontRoomsPhoneTakeShot.TakeEnd.Pocket, out gone, out endAt);
        Check(n == 1 && gone && endAt < .9f, "P5b a cancel by S at 0.40 s finishes fast", "closed " + n + ", end " + F(endAt));
        n = RunPath("early E", (r, t) => { r.rig.Consume(ShotInput.Use); }, .10f, FrontRoomsPhoneTakeShot.TakeEnd.Pocket, out gone, out endAt);
        var cancelledEarly = endAt < 1.1f;
        Check(n == 1 && !cancelledEarly, "P5c an E before 0.20 s is swallowed, no cancel", "closed " + n + ", end " + F(endAt));
        n = RunPath("relay before", (r, t) => r.rig.CancelForRelay(), .30f, FrontRoomsPhoneTakeShot.TakeEnd.Pocket, out gone, out endAt);
        Check(n == 1 && gone && endAt < .8f, "P5d the Relay before the commit finishes fast", "closed " + n + ", end " + F(endAt));
        n = RunPath("relay after", (r, t) => r.rig.CancelForRelay(), .70f, FrontRoomsPhoneTakeShot.TakeEnd.Pocket, out gone, out endAt);
        Check(n == 1 && gone && endAt < 1.0f, "P5e the Relay after the commit speeds the return", "closed " + n + ", end " + F(endAt));
        n = RunPath("dropped", (r, t) => r.rig.ResetLayers(), .30f, FrontRoomsPhoneTakeShot.TakeEnd.Pocket, out gone, out endAt);
        Check(n == 1 && gone, "P5f the rig dropping the shot aborts", "closed " + n + ", end " + F(endAt));
        n = RunPath("run end", (r, t) => abortMethod.Invoke(null, null), .70f, FrontRoomsPhoneTakeShot.TakeEnd.Pocket, out gone, out endAt);
        Check(n == 1 && gone, "P5g an abort mid-pocket (the run's end, a catch)", "closed " + n + ", end " + F(endAt));
        // a refusal: no rig slot, the map's plain take; closed() never called, the handset left to the map
        var rr = MakeRig(.67f);
        FrontRoomsRigSlot.Rig = null;
        var presented = FrontRoomsPhoneTakeShot.Presenter(rr.phone.transform, rr.closeCall);
        Check(!presented && rr.closed == 0 && rr.phone != null && !FrontRoomsPhoneTakeShot.Running, "P5h a refusal (no rig slot) is the plain take", "presented " + presented + ", closed " + rr.closed);
        // a second take while one runs is refused
        Begin(rr, FrontRoomsPhoneTakeShot.TakeEnd.Pocket);
        var other = MakeRig(.67f);
        var second = Begin(other, FrontRoomsPhoneTakeShot.TakeEnd.Pocket);
        Check(!second && other.closed == 0, "P5i a take while one runs is refused", "second " + second);
    }

    // ---------------------------------------------------------------- P7 the fix round's pure parts
    static void P7Fix()
    {
        // The take's clock as the rig keeps it (its Age sums the frame's float step): the commit where the take's tolerance puts it,
        // the landing where Share first reads 1. The design's frames: the commit f33, the landing f66 (the press frame is f1).
        float age = 0f, start = 0f;
        int commitFrame = -1, landFrame = -1, landFrameBare = -1;
        for (var f = 1; f < 120 && landFrame < 0; f++)
        {
            age += Dt;
            if (commitFrame < 0)
            {
                if (age + 1e-4f >= FrontRoomsPhoneTakeShot.T.Commit) { commitFrame = f; start = age; }
                continue;
            }
            if (landFrameBare < 0 && (age - start) / FrontRoomsPhoneTakeShot.T.FlightSeconds >= 1f) landFrameBare = f;
            if (FrontRoomsPhoneTakeShot.Share(age - start, FrontRoomsPhoneTakeShot.T.FlightSeconds) >= 1f) landFrame = f;
        }
        Check(commitFrame == 33 && landFrame == 66, "P7a the landing on its design frame (f66) over the float clock",
            "commit f" + commitFrame + ", landing f" + landFrame + " (without the tolerance it would have been f" + (landFrameBare < 0 ? 67 : landFrameBare) + " or later)");
        var until = FrontRoomsPhoneTakeShot.T.StandInUntil;
        var monotone = true;
        var last = 2f;
        for (var i = 0; i <= 40; i++)
        {
            var k = FrontRoomsPhoneBody.FlightStandInScale(i / 40f * until, until);
            if (k > last + 1e-6f) monotone = false;
            last = k;
        }
        Check(Mathf.Abs(FrontRoomsPhoneBody.FlightStandInScale(0f, until) - 1f) < 1e-6f && FrontRoomsPhoneBody.FlightStandInScale(until, until) == 0f
            && Mathf.Abs(FrontRoomsPhoneBody.FlightStandInScale(.5f * until, until) - .5f) < 1e-5f && monotone && FrontRoomsPhoneBody.FlightStandInScale(1f, until) == 0f,
            "P7b the flight stand-in's scale: 1 at the commit, 0 by s = 0.35, smooth and monotone",
            "s 0: " + F(FrontRoomsPhoneBody.FlightStandInScale(0f, until)) + ", s 0.175: " + F(FrontRoomsPhoneBody.FlightStandInScale(.5f * until, until)) + ", s 0.35: "
            + F(FrontRoomsPhoneBody.FlightStandInScale(until, until)) + ", monotone " + monotone);
        // The stand-in's place: at the commit (the lens the camera's own, the handset's share) exactly the handset's glass centre; later
        // (a lens shifted right and down and 1.6x longer, the share grown) on the camera's ray through the drawn centre, as large as drawn.
        var glass = new Vector2(.042f, .056f);
        var cam = Matrix4x4.Perspective(64f, 16f / 9f, .06f, 500f);
        var rel0 = new Vector3(.01f, -.02f, .70f);
        var rot0 = Quaternion.Euler(4f, -7f, 25f);
        var share0 = cam.m11 * FrontRoomsPhoneBody.GlassSpan(rel0, rot0, 1f, glass) * .5f;
        Vector3 at0;
        var ok0 = FrontRoomsPhoneBody.StandInPlace(cam, cam, rel0, rot0, 1f, share0, glass, out at0);
        var lens = cam;
        lens.m00 *= 1.6f;
        lens.m11 *= 1.6f;
        lens.m02 = -.30f;
        lens.m12 = .08f;
        var rel1 = new Vector3(.005f, -.01f, .60f);
        var share1 = lens.m11 * FrontRoomsPhoneBody.GlassSpan(rel1, rot0, 1f, glass) * .5f;
        Vector3 at1;
        var ok1 = FrontRoomsPhoneBody.StandInPlace(lens, cam, rel1, rot0, 1f, share1, glass, out at1);
        var drawnX = lens.m00 * rel1.x / rel1.z - lens.m02;
        var drawnY = lens.m11 * rel1.y / rel1.z - lens.m12;
        var seenX = cam.m00 * at1.x / at1.z - cam.m02;
        var seenY = cam.m11 * at1.y / at1.z - cam.m12;
        var seenShare = cam.m11 * FrontRoomsPhoneBody.GlassSpan(at1, rot0, 1f, glass) * .5f;
        Check(ok0 && ok1 && (at0 - rel0).magnitude < 1e-5f && Mathf.Abs(seenX - drawnX) < 1e-4f && Mathf.Abs(seenY - drawnY) < 1e-4f
            && Mathf.Abs(seenShare / share1 - 1f) < .01f,
            "P7c the stand-in: the handset's own place at the commit, then where and as large as the phone is drawn",
            "commit off by " + F((at0 - rel0).magnitude) + " m; later NDC (" + F(seenX) + ", " + F(seenY) + ") vs drawn (" + F(drawnX) + ", " + F(drawnY)
            + "), size " + F(seenShare / share1) + " of drawn");
    }

    // ---------------------------------------------------------------- P8 the pocket's clearance where the path alone would sink
    static void P8Clear()
    {
        // Pressed from 1.6 m: the dip comes in its 0.60 m and looks about 30 degrees down, not 52, so the camera-relative path's "down"
        // points at the desk (the geometry sim: the path alone would take the handset's lowest point 6.9 cm under the desk top while in
        // view; with the clearance it stays at 5 cm over it, lifted up to 0.22 m, and leaves the view at 0.867 s).
        var r = MakeRig(1.6f);
        var shape = r.phone.GetComponentInChildren<Renderer>();
        var rest = shape.bounds.min.y;
        if (!Begin(r, FrontRoomsPhoneTakeShot.TakeEnd.Pocket)) throw new Exception("the take did not begin");
        float minClear = 9f, minClearAt = -1f, minLate = 9f, hiddenAt = -1f, commitClear = -1f;
        var frames = 0;
        var committed = false;
        for (var f = 0; f < 120 && FrontRoomsPhoneTakeShot.Running; f++)
        {
            Frame(r);
            var t = FrontRoomsPhoneTakeShot.Clock;
            if (!committed && t + 1e-4f >= FrontRoomsPhoneTakeShot.T.Commit) committed = true;
            var shown = r.phone != null && r.phone.activeSelf;
            if (committed && shown)
            {
                var clear = shape.bounds.min.y - rest;
                if (commitClear < 0f) commitClear = clear;
                frames++;
                if (clear < minClear) { minClear = clear; minClearAt = t; }
                // from half the pocket the floor is the full 5 cm (before, it rises from where the pocket began)
                if (t >= FrontRoomsPhoneTakeShot.T.Commit + FrontRoomsPhoneTakeShot.T.PocketClearRise * FrontRoomsPhoneTakeShot.T.PocketSeconds - 1e-4f && clear < minLate) minLate = clear;
            }
            if (hiddenAt < 0f && r.phone != null && !r.phone.activeSelf) hiddenAt = t;
        }
        var floor0 = Mathf.Min(FrontRoomsPhoneTakeShot.T.PocketClear, commitClear);
        Check(frames > 0 && minClear >= floor0 - .001f && minLate >= FrontRoomsPhoneTakeShot.T.PocketClear - .001f && FrontRoomsPhoneTakeShot.PocketLift > .05f
            && hiddenAt > 0f && hiddenAt <= .90f,
            "P8 the clearance holds the handset 5 cm over its rest where the path alone would sink (a take from 1.6 m), out of view before its end",
            "lowest " + F(minClear) + " m over the rest at " + F(minClearAt) + " s (from half the pocket " + F(minLate) + ", at the commit " + F(commitClear) + "); the clearance's lift up to "
            + F(FrontRoomsPhoneTakeShot.PocketLift) + " m; hidden at " + F(hiddenAt) + " s; " + FrontRoomsPhoneTakeShot.LastTake);
    }

    // ---------------------------------------------------------------- P6 no allocation per frame
    static void P6Alloc()
    {
        var r = MakeRig(.67f);
        if (!Begin(r, FrontRoomsPhoneTakeShot.TakeEnd.Pocket)) throw new Exception("the take did not begin");
        for (var i = 0; i < 3; i++) Frame(r);
        long desk, pocket;
        try
        {
            var a = GC.GetAllocatedBytesForCurrentThread();
            for (var i = 0; i < 24; i++) Frame(r);
            desk = GC.GetAllocatedBytesForCurrentThread() - a;
            for (var i = 0; i < 10; i++) Frame(r);
            a = GC.GetAllocatedBytesForCurrentThread();
            for (var i = 0; i < 12; i++) Frame(r);
            pocket = GC.GetAllocatedBytesForCurrentThread() - a;
        }
        catch (NotImplementedException)
        {
            Check(true, "P6 no allocation (not measurable here)", "GC.GetAllocatedBytesForCurrentThread is not implemented");
            return;
        }
        Check(desk == 0 && pocket == 0, "P6 no allocation in the desk's and the pocket's frames", "desk " + desk + " B over 24 frames, pocket " + pocket + " B over 12 frames");
    }

    // ---------------------------------------------------------------- P9 the guide's deal (GuideDeal)
    static readonly List<FrontRoomsPhoneTakeShot.GuideBeat> dealtBeats = new List<FrontRoomsPhoneTakeShot.GuideBeat>();
    static readonly List<int> dealtFrames = new List<int>();
    static readonly List<float> dealtAt = new List<float>();
    // the frame being stepped (frame 1 = the first after the press); the PhoneUp seam: the phone stands Up from frame upFrom on
    static int frameNow, upFrom = int.MaxValue;
    static readonly Func<bool> UpSeam = UpAfter;

    static bool UpAfter() { return frameNow >= upFrom; }

    static void OnGuide(FrontRoomsPhoneTakeShot.GuideBeat beat)
    {
        dealtBeats.Add(beat);
        dealtFrames.Add(frameNow);
        dealtAt.Add(FrontRoomsPhoneTakeShot.LastGuideAt);
    }

    static string Deals()
    {
        if (dealtBeats.Count == 0) return "none";
        var sb = new StringBuilder();
        for (var i = 0; i < dealtBeats.Count; i++)
            sb.Append((i > 0 ? ", " : "") + dealtBeats[i] + " at f" + dealtFrames[i] + " (" + dealtAt[i].ToString("0.0000", Inv) + " s on the take's clock)");
        return sb.ToString();
    }

    static string Q(string s) { return string.IsNullOrEmpty(s) ? "none" : s; }

    // A fresh record, the listener, and the seam: the phone stands Up from frame `up` on (int.MaxValue: never).
    static void DealSetUp(int up)
    {
        try { if (abortMethod != null) abortMethod.Invoke(null, null); } catch (Exception) { }
        dealtBeats.Clear();
        dealtFrames.Clear();
        dealtAt.Clear();
        upFrom = up;
        frameNow = 0;
        phoneUpField.SetValue(null, UpSeam);
        FrontRoomsPhoneTakeShot.GuideDeal -= OnGuide;
        FrontRoomsPhoneTakeShot.GuideDeal += OnGuide;
    }

    // Frames from..to as the game runs them (the rig's Tick, then the take's LateUpdate; a paused frame steps the take only: the game
    // ticks no rig while paused). Returns the frame the take stopped running in (-1: it did not).
    static int Frames(Rig r, int from, int to, bool paused, FrontRoomsPhoneBody body, ref bool flew)
    {
        var endFrame = -1;
        for (var f = from; f <= to; f++)
        {
            frameNow = f;
            var wasRunning = FrontRoomsPhoneTakeShot.Running;
            if (!paused) r.rig.Tick(Dt);
            step(Dt);
            if (body != null && body.Flying) flew = true;
            if (wasRunning && !FrontRoomsPhoneTakeShot.Running && endFrame < 0) endFrame = f;
        }
        return endFrame;
    }

    static int Frames(Rig r, int from, int to, bool paused)
    {
        var flew = false;
        return Frames(r, from, to, paused, null, ref flew);
    }

    static void P9Guide()
    {
        if (phoneUpField == null || pausedMethod == null || sprintSetter == null) throw new Exception("no PhoneUp seam, OnPaused or PlayerSprinting setter");
        var raise = FrontRoomsPhoneTakeShot.TakeEnd.Raise;
        var putAway = FrontRoomsPhoneTakeShot.GuideBeat.PutAway;
        var bringBack = FrontRoomsPhoneTakeShot.GuideBeat.BringBack;
        // ---- without a phone body first (FrontRoomsPhoneBody.Current is none until it is built below)

        // d: a refused take (no rig slot: the map's plain take) deals nothing
        DealSetUp(1);
        FrontRoomsRigSlot.Rig = null;
        var rd = MakeRig(.67f);
        var presented = FrontRoomsPhoneTakeShot.Presenter(rd.phone.transform, rd.closeCall);
        Frames(rd, 1, 150, false);
        Check(!presented && dealtBeats.Count == 0 && !FrontRoomsPhoneTakeShot.GuidePending, "P9d a refused take deals nothing",
            "presented " + presented + ", dealt " + Deals());

        // c: the pocket ending (LaterRuns = Pocket) leaves the phone away: BringBack once, at its End, no raise
        DealSetUp(int.MaxValue);
        var rc = MakeRig(.67f);
        if (!Begin(rc, FrontRoomsPhoneTakeShot.TakeEnd.Pocket)) throw new Exception("the pocket take did not begin");
        var endC = Frames(rc, 1, 150, false);
        Check(endC > 0 && dealtBeats.Count == 1 && dealtBeats[0] == bringBack && dealtFrames[0] == endC && FrontRoomsPhoneTakeShot.LastRaise.Length == 0,
            "P9c the pocket ending deals BringBack once, at its End", "End at f" + endC + "; dealt " + Deals() + "; the raise called: " + Q(FrontRoomsPhoneTakeShot.LastRaise));

        // a2: the no-body fallback (raise ending, no body): the pocket, the core's RaiseOnMap at its end (0.90 s, f54), the core's Up
        // after its 0.35 s IN (f75, by the seam), PutAway 0.30 s later (1.55 s, f93), after the take's End
        DealSetUp(75);
        var rn = MakeRig(.67f);
        if (!Begin(rn, raise)) throw new Exception("the no-body take did not begin");
        var endN = Frames(rn, 1, 150, false);
        Check(dealtBeats.Count == 1 && dealtBeats[0] == putAway && Math.Abs(dealtFrames[0] - 93) <= 1 && Mathf.Abs(dealtAt[0] - 1.55f) < .01f
            && FrontRoomsPhoneTakeShot.LastRaise == FrontRoomsPhoneTakeShot.OnMapName,
            "P9a2 the no-body fallback deals PutAway once, 0.30 s after the core's Up (1.55 s)",
            "End at f" + endN + "; dealt " + Deals() + "; the raise called: " + Q(FrontRoomsPhoneTakeShot.LastRaise));

        // e1: torn down mid-take (in the pocket at 0.70 s, f42: the run's end, a catch): nothing is dealt
        DealSetUp(1);
        var re = MakeRig(.67f);
        if (!Begin(re, raise)) throw new Exception("the take did not begin");
        Frames(re, 1, 42, false);
        abortMethod.Invoke(null, null);
        Frames(re, 43, 150, false);
        Check(dealtBeats.Count == 0 && !FrontRoomsPhoneTakeShot.GuidePending, "P9e1 a take torn down mid-take (0.70 s) deals nothing", "dealt " + Deals());

        // e2: torn down after the take's End while PutAway waits (Up at f85, so due at 1.7167 s, f103): the run's end at f90; nothing
        DealSetUp(85);
        var rf = MakeRig(.67f);
        if (!Begin(rf, raise)) throw new Exception("the take did not begin");
        var endE = Frames(rf, 1, 90, false);
        var pendingBefore = FrontRoomsPhoneTakeShot.GuidePending;
        abortMethod.Invoke(null, null);
        var pendingAfter = FrontRoomsPhoneTakeShot.GuidePending;
        Frames(rf, 91, 160, false);
        Check(endE > 0 && endE < 90 && pendingBefore && !pendingAfter && dealtBeats.Count == 0,
            "P9e2 a take torn down after its End, while the deal waits, deals nothing",
            "End at f" + endE + "; pending before the teardown " + pendingBefore + ", after " + pendingAfter + "; dealt " + Deals());

        // f, g: the pause holds it. The same take (Up at f85, due 18 frames later on the deal's clock, 1.7167 s); paused f95-f134 (the
        // deal's own clock past the End stands still), then on: PutAway once at f143. No allocation in the waiting frames f86-f94.
        DealSetUp(85);
        var rp = MakeRig(.67f);
        if (!Begin(rp, raise)) throw new Exception("the take did not begin");
        Frames(rp, 1, 85, false);
        var measurable = true;
        long before = 0, waitBytes = -1;
        try { before = GC.GetAllocatedBytesForCurrentThread(); }
        catch (NotImplementedException) { measurable = false; }
        Frames(rp, 86, 94, false);
        if (measurable) waitBytes = GC.GetAllocatedBytesForCurrentThread() - before;
        var pendingAtPause = FrontRoomsPhoneTakeShot.GuidePending;
        pausedMethod.Invoke(null, new object[] { true });
        Frames(rp, 95, 134, true);
        var duringPause = dealtBeats.Count;
        pausedMethod.Invoke(null, new object[] { false });
        Frames(rp, 135, 170, false);
        Check(pendingAtPause && duringPause == 0 && dealtBeats.Count == 1 && dealtBeats[0] == putAway && Math.Abs(dealtFrames[0] - 143) <= 1
            && Mathf.Abs(dealtAt[0] - 1.7167f) < .01f,
            "P9f the pause holds the deal: none in 40 paused frames, then PutAway once on the deal's own clock",
            "pending at the pause " + pendingAtPause + ", dealt while paused " + duringPause + "; dealt " + Deals());
        Check(!measurable || waitBytes == 0, "P9g no allocation while the deal waits (f86-f94, past the End)",
            measurable ? waitBytes + " B over 9 frames" : "GC.GetAllocatedBytesForCurrentThread is not implemented");

        // ---- with the phone body (built here headless; runInEditMode so its OnEnable runs: BeginFlight asks isActiveAndEnabled)
        var body = FrontRoomsPhoneBody.Create();
        if (body == null)
        {
            Check(false, "P9a P9b the phone body could not be built headless", "FrontRoomsPhoneBody.Create returned null (see the log)");
            return;
        }
        made.Add(body.gameObject);
        body.runInEditMode = true;

        // a: the default take, raise ending, the body flying it: through I2 at the landing (1.10 s, f66), PutAway once 0.30 s later,
        // 1.40 s (f84), after the take's End (f81-f82). The seam never stands the phone Up: only I2's contract (Up in its call) deals.
        DealSetUp(int.MaxValue);
        var ra = MakeRig(.67f);
        if (!Begin(ra, raise)) throw new Exception("the body take did not begin");
        var flewA = false;
        var endA = Frames(ra, 1, 150, false, body, ref flewA);
        Check(flewA && dealtBeats.Count == 1 && dealtBeats[0] == putAway && dealtFrames[0] == 84 && Mathf.Abs(dealtAt[0] - 1.40f) < .002f
            && endA > 0 && endA < 84 && FrontRoomsPhoneTakeShot.LastRaise == FrontRoomsPhoneTakeShot.InHandName,
            "P9a a normal take (the body flying it) deals PutAway once, at 1.40 s (f84), after its End",
            "the body flew " + flewA + "; End at f" + endA + "; dealt " + Deals() + "; the raise called: " + Q(FrontRoomsPhoneTakeShot.LastRaise)
            + (flewA ? "" : " (BeginFlight refused the headless body)"));

        // b: a run during the flight (RUN held from 0.70 s, f42) bends it aside (A79): BringBack once, at its End; no raise
        DealSetUp(int.MaxValue);
        var rb = MakeRig(.67f);
        if (!Begin(rb, raise)) throw new Exception("the bent take did not begin");
        var flewB = false;
        Frames(rb, 1, 41, false, body, ref flewB);
        sprintSetter.Invoke(null, new object[] { true });
        var endB = Frames(rb, 42, 150, false, body, ref flewB);
        sprintSetter.Invoke(null, new object[] { false });
        Check(flewB && endB > 0 && dealtBeats.Count == 1 && dealtBeats[0] == bringBack && dealtFrames[0] == endB && FrontRoomsPhoneTakeShot.LastRaise.Length == 0,
            "P9b a take bent aside by RUN deals BringBack once, at its End",
            "the body flew " + flewB + "; End at f" + endB + "; dealt " + Deals() + "; the raise called: " + Q(FrontRoomsPhoneTakeShot.LastRaise));
    }

    // ---------------------------------------------------------------- P10 ShellRect and PanelRect (FrontRoomsPhoneBody)
    static void P10Rects()
    {
        var body = FrontRoomsPhoneBody.Create();
        if (body == null)
        {
            Check(false, "P10 the phone body could not be built headless", "FrontRoomsPhoneBody.Create returned null (see the log)");
            return;
        }
        made.Add(body.gameObject);
        var d = FrontRoomsPhoneBody.ViewDistance;
        // a: the iPhone 16 Pro (design 17.5, film 3 f300; points, 874 x 402): ScreenRect 536.3-792.7 x 29.0-370.7 from the top-left.
        // Measured on the frame (top-left): the shell's edges 466.3 / 864.0; the lit panel 524.0-805.7 x 15.7-383.0.
        const float H16 = 402f;
        var f16 = new Rect(536.3f, H16 - 370.7f, 792.7f - 536.3f, 370.7f - 29.0f);
        Rect shell, panel;
        var okS = body.TryShellRectFor(f16, H16, out shell);
        var okP = body.TryPanelRectFor(f16, H16, out panel);
        var e16 = Mathf.Max(Mathf.Max(Mathf.Abs(shell.xMin - 466.3f), Mathf.Abs(shell.xMax - 864.0f)),
            Mathf.Max(Mathf.Max(Mathf.Abs(panel.xMin - 524.0f), Mathf.Abs(panel.xMax - 805.7f)),
                Mathf.Max(Mathf.Abs((H16 - panel.yMax) - 15.7f), Mathf.Abs((H16 - panel.yMin) - 383.0f))));
        Check(okS && okP && e16 <= 3f, "P10a the iPhone 16 Pro: ShellRect and PanelRect within 3 pt of the films' measures",
            "shell x " + P1(shell.xMin) + " - " + P1(shell.xMax) + " (466.3 / 864.0), top-left y " + P1(H16 - shell.yMax) + " - " + P1(H16 - shell.yMin)
            + "; panel " + P1(panel.xMin) + " - " + P1(panel.xMax) + " x " + P1(H16 - panel.yMax) + " - " + P1(H16 - panel.yMin) + " (524.0-805.7 x 15.7-383.0); worst "
            + e16.ToString("0.00", Inv) + " pt");
        // b: the desktop 1080p: ScreenRect (1526, 269, 288, 384) from the bottom-left. Measured (top-left): the shell 1448 / 1895, the lit
        // panel 1513-1829 x 410-825.
        var fd = new Rect(1526f, 269f, 288f, 384f);
        Rect shellD, panelD;
        var okSD = body.TryShellRectFor(fd, 1080f, out shellD);
        var okPD = body.TryPanelRectFor(fd, 1080f, out panelD);
        var ed = Mathf.Max(Mathf.Max(Mathf.Abs(shellD.xMin - 1448f), Mathf.Abs(shellD.xMax - 1895f)),
            Mathf.Max(Mathf.Max(Mathf.Abs(panelD.xMin - 1513f), Mathf.Abs(panelD.xMax - 1829f)),
                Mathf.Max(Mathf.Abs((1080f - panelD.yMax) - 410f), Mathf.Abs((1080f - panelD.yMin) - 825f))));
        Check(okSD && okPD && ed <= 4f, "P10b the desktop 1080p: ShellRect and PanelRect within 4 px of the films' measures",
            "shell x " + P1(shellD.xMin) + " - " + P1(shellD.xMax) + " (1448 / 1895); panel " + P1(panelD.xMin) + " - " + P1(panelD.xMax) + " x "
            + P1(1080f - panelD.yMax) + " - " + P1(1080f - panelD.yMin) + " (1513-1829 x 410-825); worst " + ed.ToString("0.00", Inv) + " px");
        // c: the shell is the plastic: its left edge well inside BodyRect's (the rubber rocker's 34.1 mm reach), its top the shell's own
        // (14.5 mm over the screen's top, seen at the side walls' depth, 4.5 mm behind the panel), under the antenna's plastic collar
        // (17.0 mm) and rubber knob (24.1 mm); its bottom end below the frame
        var perMetre = f16.height / .056f;
        var bodyLeft = f16.center.x - .60893f * f16.height;
        var ownTop = f16.center.y + .0425f * perMetre * d / (d + .0045f);
        var collarTop = f16.center.y + .045f * perMetre * d / (d + .0103f);
        Check(okS && shell.xMin > bodyLeft + 5f && Mathf.Abs(shell.yMax - ownTop) <= 3f && shell.yMax < collarTop - 4f && shell.yMin < 0f,
            "P10c the shell is the plastic body: not the rocker, not the antenna; its bottom below the frame",
            "left " + P1(shell.xMin) + " vs BodyRect's " + P1(bodyLeft) + "; top " + P1(shell.yMax) + " vs the shell's own " + P1(ownTop) + " and the collar's " + P1(collarTop)
            + "; bottom " + P1(shell.yMin) + " (bottom-left origin)");
        // d: the readings without a core (edit mode, no run: CoreDriven false): not measured, so the fallbacks, empty (no BodyRect, no
        // ScreenRect); the panel's fallback (ScreenRect grown by 4.8 % of its width) is the measure within 0.5 pt for the REC handset
        var g = FrontRoomsPhoneBody.GrownPanel(f16);
        var eg = Mathf.Max(Mathf.Max(Mathf.Abs(g.xMin - panel.xMin), Mathf.Abs(g.xMax - panel.xMax)), Mathf.Max(Mathf.Abs(g.yMin - panel.yMin), Mathf.Abs(g.yMax - panel.yMax)));
        var coreless = !FrontRoomsPhoneBody.CoreDriven;
        Check(eg <= .5f && (!coreless || (!FrontRoomsPhoneBody.ShellMeasured && !FrontRoomsPhoneBody.PanelMeasured
            && FrontRoomsPhoneBody.ShellRect == default(Rect) && FrontRoomsPhoneBody.PanelRect == default(Rect))),
            "P10d the readings' fallbacks: without a core not measured and empty; GrownPanel is the panel's measure within 0.5 pt",
            "core " + (coreless ? "absent" : "bound (the coreless part not checked)") + "; ShellMeasured " + FrontRoomsPhoneBody.ShellMeasured + ", PanelMeasured "
            + FrontRoomsPhoneBody.PanelMeasured + "; GrownPanel " + P1(g.xMin) + " - " + P1(g.xMax) + " x " + P1(g.yMin) + " - " + P1(g.yMax) + " vs " + eg.ToString("0.00", Inv) + " pt");
    }

    static string P1(float f) { return f.ToString("0.0", Inv); }
}
