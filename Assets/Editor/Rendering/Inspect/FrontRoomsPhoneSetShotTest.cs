using System;
using System.Collections.Generic;
using System.IO;
using System.Reflection;
using FrontRooms.Map;
using UnityEditor;
using UnityEngine;

/// <summary>
/// 20_design D11, the charging set's hand-off close-up (structures_assets/kits/player_phone/research/closeup/closeup_brief.md
/// section 6, row 6), checked without playing:
/// (a) the catalog's paper_charger_card equals the game's private ChargerCard line for line (reflection, read only), and the
///     words keep their marks (the title's U+00B7, item 4's four U+00A0, no U+00AD);
/// (b) FrontRoomsPhoneSetShot.Share gives the card 0.50 / 0.537 / 0.738 of the frame height in the desktop, iPad 11-inch and
///     iPhone 16 Pro free rects (brief 2.2, from FrontRoomsHandheld's own profiles), and the two TEXT-on rows of 2.2;
/// (c) Def() pauses (pause "pause"), also with the catalog entry removed and restored; its numbers; Examine's aim box;
/// (d) the empty carrier (brief risk 3): opened on an edit-mode rig, the object close-up keeps the def's -40 FOV delta and sits at
///     DeskDist, because FrontRoomsInspect's ObjectFovDelta and BindDisplay fall back so for a display with no renderers.
/// Main has no NUnit test assembly (no [Test], no asmdef): like FrontRoomsInspectTests this is a static Run (menu) and RunBatch
/// (-executeMethod FrontRoomsPhoneSetShotTest.RunBatch -quit) for the combined round. Writes
/// Verification/inspect/phone-set-shot-tests.json. ASCII only, no tuples (RULES 13).
/// </summary>
public static class FrontRoomsPhoneSetShotTest
{
    const float Dt = 1f / 60f;

    [Serializable]
    sealed class Report
    {
        public string verdict;
        public int passed, failed;
        public List<string> checks = new List<string>();
        public List<string> numbers = new List<string>();
    }

    static Report report;

    static void Check(bool ok, string what)
    {
        if (ok) report.passed++; else report.failed++;
        report.checks.Add((ok ? "ok   " : "FAIL ") + what);
    }

    static void Note(string line)
    {
        report.numbers.Add(line);
    }

    static string F(float v)
    {
        return v.ToString("0.0000", System.Globalization.CultureInfo.InvariantCulture);
    }

    [MenuItem("FrontRooms/Rendering/Inspect/Run phone set close-up tests")]
    public static void Run()
    {
        Execute(false);
    }

    public static void RunBatch()
    {
        Execute(true);
    }

    static void Execute(bool throwOnFail)
    {
        report = new Report();
        try
        {
            CardWords();
            Shares();
            Pauses();
            EmptyCarrier();
        }
        catch (Exception e)
        {
            Check(false, "exception: " + e.GetType().Name + " " + e.Message + "\n" + e.StackTrace);
        }
        finally
        {
            FrontRoomsInspect.Abort();
        }
        var pass = report.failed == 0 && report.passed > 0;
        report.verdict = (pass ? "PASS" : "FAIL") + ": " + report.passed + " passed, " + report.failed + " failed";
        var dir = Path.Combine(Directory.GetParent(Application.dataPath).FullName, "Verification", "inspect");
        Directory.CreateDirectory(dir);
        File.WriteAllText(Path.Combine(dir, "phone-set-shot-tests.json"), JsonUtility.ToJson(report, true));
        Debug.Log("[PhoneSetShotTest] " + report.verdict + "\n" + string.Join("\n", report.checks));
        if (throwOnFail && !pass) throw new Exception("[PhoneSetShotTest] " + report.verdict);
    }

    // ------------------------------------------------------------------ (a) the card's words
    static void CardWords()
    {
        var flags = BindingFlags.NonPublic | BindingFlags.Static;
        var field = typeof(FrontRooms3DGame).GetField("ChargerCard", flags);
        var game = field != null ? field.GetValue(null) as string[] : null;
        var idField = typeof(FrontRooms3DGame).GetField("ChargerCardTranscript", flags);
        var id = idField != null && idField.IsLiteral ? idField.GetRawConstantValue() as string : null;
        var catalog = FrontRoomsInspectCatalog.Transcript(FrontRoomsPhoneSetShot.Transcript);
        Check(game != null, "(a) FrontRooms3DGame.ChargerCard found by reflection (private static, read only)");
        Check(id == FrontRoomsPhoneSetShot.Transcript, "(a) the game files the presenter's transcript id (ChargerCardTranscript): " + (id ?? "-"));
        var same = game != null && catalog != null && game.Length == catalog.Length;
        for (var i = 0; same && i < game.Length; i++) same = string.Equals(game[i], catalog[i], StringComparison.Ordinal);
        Check(same, "(a) the catalog's paper_charger_card equals ChargerCard line for line, ordinal (" + (catalog != null ? catalog.Length : 0) + " lines)");
        if (catalog == null || catalog.Length < 5) return;
        var shy = false;
        foreach (var line in catalog)
            if (line != null && line.IndexOf('\u00ad') >= 0) shy = true;
        var nbsp = 0;
        foreach (var ch in catalog[4])
            if (ch == '\u00a0') nbsp++;
        Check(catalog[0].IndexOf('\u00b7') >= 0 && nbsp == 4 && !shy,
            "(a) the title keeps its U+00B7, item 4 its four U+00A0 (" + nbsp + "), and no line has a U+00AD");
    }

    // ------------------------------------------------------------------ (b) the card's share (brief 2.2)
    static void Shares()
    {
        var desk = new Rect(0f, 0f, 1f, 1f);
        var pad = FrontRoomsHandheld.IPad11;
        var phone = FrontRoomsHandheld.IPhonePro;
        var padAspect = pad.Points.x / pad.Points.y;
        var phoneAspect = phone.Points.x / phone.Points.y;
        ShareRow("desktop 16:9", desk, 16f / 9f, FrontRoomsInspectFraming.DesktopArcmin, .50f);
        ShareRow("iPad 11-inch (1180 x 820 pt, safe height 800)", SafeOf(pad), padAspect, FrontRoomsInspectFraming.TabletArcmin, .537f);
        ShareRow("iPhone 16 Pro (874 x 402 pt, safe height 381)", SafeOf(phone), phoneAspect, FrontRoomsInspectFraming.PhoneArcmin, .738f);
        // TEXT on (brief 2.2): the free rect ends where the transcript panel begins (the right 36 % of the safe area: x 542 pt on the iPhone).
        ShareRow("iPhone 16 Pro, TEXT on (left of x 542 pt)", TextOn(SafeOf(phone)), phoneAspect, FrontRoomsInspectFraming.PhoneArcmin, .645f);
        ShareRow("iPad 11-inch, TEXT on", TextOn(SafeOf(pad)), padAspect, FrontRoomsInspectFraming.TabletArcmin, .498f);
    }

    static void ShareRow(string what, Rect free, float aspect, float arcmin, float brief)
    {
        var s = FrontRoomsPhoneSetShot.Share(free, aspect, arcmin);
        var cap = FrontRoomsPhoneSetShot.CapMm / (FrontRoomsPhoneSetShot.CardH * 1000f) * s * arcmin;
        Note("(b) " + what + ": share " + F(s) + " of the frame height, body cap " + F(cap) + " arcmin (rule " + F(FrontRoomsInspectFraming.ReadArcmin) + ")");
        Check(Mathf.Abs(s - brief) <= .0015f, "(b) Share, " + what + ": " + F(s) + " (brief 2.2: " + F(brief) + ")");
    }

    // A profile's safe area as a viewport rect (origin bottom left, as SafeViewport reads Screen.safeArea).
    static Rect SafeOf(FrontRoomsHandheld.Profile p)
    {
        var pts = p.Points;
        return new Rect(p.InsetLeft / pts.x, p.InsetBottom / pts.y, (pts.x - p.InsetLeft - p.InsetRight) / pts.x, (pts.y - p.InsetTop - p.InsetBottom) / pts.y);
    }

    static Rect TextOn(Rect safe)
    {
        return new Rect(safe.x, safe.y, safe.width * (1f - FrontRoomsInspect.TranscriptPanelShare), safe.height);
    }

    // ------------------------------------------------------------------ (c) the def
    static void Pauses()
    {
        var id = FrontRoomsPhoneSetShot.Transcript;
        var def = FrontRoomsPhoneSetShot.Def();
        Check(def.Pauses && def.pause == InspectDef.PauseAlways && def.Kind == InspectKind.Object && def.noTurn && def.ThreatGated,
            "(c) Def(): an object close-up that pauses (pause \"pause\"), noTurn, the threat gate kept");
        Check(def.dist != null && def.dist.Length == 2 && def.BaseDist == FrontRoomsPhoneSetShot.DeskDist && def.ZoomDist == def.BaseDist
            && def.FovDelta == FrontRoomsPhoneSetShot.FovDelta && def.Sound == InspectSound.Paper && def.transcript == id && def.Verb == "read",
            "(c) Def(): read, dist [0.213, 0.213] (no zoom step), FOV delta -40, paper, transcript paper_charger_card");
        var saved = FrontRoomsInspectCatalog.Transcript(id);
        try
        {
            FrontRoomsInspectCatalog.SetTranscript(id, null);
            Check(FrontRoomsInspectCatalog.Transcript(id) == null && FrontRoomsPhoneSetShot.Def().Pauses,
                "(c) with the catalog entry removed Def() still pauses (the explicit pause needs no transcript)");
        }
        finally
        {
            if (saved != null) FrontRoomsInspectCatalog.SetTranscript(id, saved);
        }
        Check(saved != null && FrontRoomsInspectCatalog.Transcript(id) == saved, "(c) the catalog entry is restored (the same lines)");
        var prompt = FrontRoomsInspectCatalog.PromptFor(FrontRoomsInspectCatalog.PhoneSetHandOffKit, "read");
        Check(prompt == FrontRoomsInspectCatalog.PromptReadCard && prompt.IndexOf('\u00b7') > 0,
            "(c) the carrier's label reads the PROPOSED Examine prompt (READ CARD) through PromptByKit");
        var mode = FrontRoomsPhoneSetShot.HandOff;
        try
        {
            FrontRoomsPhoneSetShot.HandOff = FrontRoomsPhoneSetShot.Mode.Examine;
            var ex = FrontRoomsPhoneSetShot.Def();
            Check(ex.ship && ex.Reach == FrontRoomsPhoneSetShot.HoldReach && ex.box != null && ex.box.s != null && ex.box.s.Length == 3
                && ex.box.s[0] == .24f && ex.box.s[1] == .24f && ex.box.s[2] == .02f && ex.Pauses,
                "(c) Examine: ship (the aim finds the carrier), reach 1.2, a 0.24 x 0.24 x 0.02 m aim box, still pauses");
        }
        finally
        {
            FrontRoomsPhoneSetShot.HandOff = mode;
        }
        Check(FrontRoomsPhoneSetShot.Def().ship == (mode == FrontRoomsPhoneSetShot.Mode.Examine),
            "(c) mode " + mode + ": the carrier is shipped to the aim only in Examine");
    }

    // ------------------------------------------------------------------ (d) the empty carrier on an edit-mode rig (brief risk 3)
    static void EmptyCarrier()
    {
        FrontRoomsInspect.Abort();
        var root = new GameObject("PHONE SET SHOT TEST") { hideFlags = HideFlags.DontSave };
        root.transform.position = new Vector3(-44f * ModuleUnits.WorldPeriod, 0f, -44f * ModuleUnits.WorldPeriod);
        try
        {
            var body = new GameObject("body").transform;
            body.SetParent(root.transform, false);
            var cam = new GameObject("camera").AddComponent<Camera>();
            cam.transform.SetParent(root.transform, false);
            cam.fieldOfView = 76f;
            cam.aspect = 16f / 9f;
            var rig = FrontRoomsCameraRig.Attach(body, cam, ModuleUnits.PlayerEye);
            rig.SetBase(30f);   // looking down at the desk, as at the take
            var eye = rig.BaseEye;
            var go = new GameObject(FrontRoomsInspectCatalog.PhoneSetHandOffKit);
            go.transform.SetParent(root.transform, false);
            go.transform.position = eye.position + eye.rotation * Vector3.forward * 1.6f;
            var carrier = go.AddComponent<FrontRoomsInspectable>();
            carrier.Configure(FrontRoomsInspectCatalog.PhoneSetHandOffKit, FrontRoomsPhoneSetShot.Def(), FrontRoomsPhoneSetShot.CarrierInfo());
            Check(go.GetComponentsInChildren<Renderer>(true).Length == 0 && FrontRoomsInspect.CanOpen(carrier, rig),
                "(d) the carrier has no renderers and a pose solves in an empty room");
            var h = FrontRoomsInspect.Open(carrier, rig);
            Check(h != null && FrontRoomsInspect.Current == carrier && FrontRoomsInspect.CurrentKind == InspectKind.Object && FrontRoomsInspect.CurrentPauses,
                "(d) Open(carrier): an object close-up of the carrier that pauses");
            for (var i = 0; i < 120 && h != null && h.Weight < 1f; i++)
            {
                FrontRoomsInspect.Tick(Dt, Vector2.zero, 0f, false);
                rig.Tick(Dt);
            }
            rig.Tick(Dt);
            Note("(d) ObjectDistance " + F(FrontRoomsInspect.ObjectDistance) + " m, shot FOV delta " + F(rig.ShotFovDelta) + ", camera FOV " + F(cam.fieldOfView));
            Check(h != null && h.Weight >= 1f && Mathf.Abs(FrontRoomsInspect.ObjectDistance - FrontRoomsPhoneSetShot.DeskDist) < 1e-4f,
                "(d) the core holds the carrier at DeskDist 0.213 m (the desktop DOF focuses on the card's plane)");
            Check(Mathf.Abs(rig.ShotFovDelta - FrontRoomsPhoneSetShot.FovDelta) < .01f && Mathf.Abs(cam.fieldOfView - (76f + FrontRoomsPhoneSetShot.FovDelta)) < .05f,
                "(d) with no renderers ObjectFovDelta keeps the def's -40 (36 degrees at 16:9), not a fill of render bounds");
        }
        finally
        {
            FrontRoomsInspect.Abort();
            UnityEngine.Object.DestroyImmediate(root);
        }
    }
}
