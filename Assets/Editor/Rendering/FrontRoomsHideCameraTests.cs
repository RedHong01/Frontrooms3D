using System;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.Reflection;
using System.Text;
using FrontRooms.Map;
using UnityEditor.SceneManagement;
using UnityEngine;

/// <summary>
/// The hide camera, stage 1 (FrontRoomsHideCamera, FrontRoomsHideCameraKeys and the rig's held layer, IFrontRoomsHeldLayer;
/// W/structures_assets/hide_cam, spec section 9). Edit mode, headless, no menu item and no InitializeOnLoad hook:
///   Unity -batchmode -projectPath <project> -executeMethod FrontRoomsHideCameraTests.RunBatch -quit [-hcTestOut dir]
/// Default output: <project>/Verification/hide_camera/tests (tests.json, log.txt). Takes seconds. Run once; a pass is final.
///   H1  the tables: times rise (at most MaxKeys); the re-fit columns start and end right; the In tables end facing out at the base's
///       settle pitch and the rest FOV (the Out tables start there); gates, FOVs and beats in range; a B table's gate is a key and its
///       tailScale 1 (the closet's 0); the desk's B lengths (3.44, 3.44, 1.74); the beat enum append-only (Hand, Back, Grip after Knee);
///       the copied literals equal the hiding line's.
///   H2  PCHIP: through every key, zero end slopes, no overshoot inside any segment (1000 samples each).
///   H3  the re-fit ends: In from the stand eye to the hidden eye, Out the reverse, within 1 mm, for a built closet's own eyes and the
///       storage corner (both turns) and all 12 desk stand tries at D-B (turn -1, and the mirrored desk at turn +1); the In tables end
///       at (+-180, -6).
///   H4  clearance in an empty scene (a built closet, the steel wardrobe, its door open, from its stand point and the lesson closet's; a
///       dressed Kit_OfficeDesk with its cubicle panel behind, and two rolled chairs at their own stand tries): the paths clear a 0.1 m
///       sphere and the camera-only proxies (the desk's cross brace and rails), the least clearance logged, a closet's doors taken whole
///       (their louvres carry no collider); the closet's frame is its own opening; FrontRoomsHideCamera.ValidateForTools agrees.
///   H5  the near plane at the closet's rest eye, its doors shut (0.106 m ahead: HideBack less a door's thickness): at 0.02 and 0.03 every
///       corner stays 5 mm or more behind the doors for FOV 71 and 76, 16:9, 4:3, 19.5:9, 21:9 and 32:9 (through
///       FrontRoomsHandheld.AspectFov, a handheld profile forced), yaw +-35, pitch -30..20; at 0.06 the cut is logged.
///   H6  the layer on a rig (FrontRoomsCameraRig.Attach on a temp body and camera, BindForTools, StateForTools = a fake hiding line
///       that copies FrontRooms3DGame.Hide.cs HideHoldsBody and its door calls, the body at HideStandFeet: the stand point raised by
///       the 0.03 skin), frame-stepped in the game's order (the door, the fake HideHoldsBody, SetBase, a press, the rig's Tick) at dt
///       1/60 and 1/30, W 0 and 0.4375, today's seconds and the research's (a closet E 1.3, L 0.7; a desk B's E 1.4, L 0.85:
///       MinTimeScaleForTools 1 plays them 1:1, as the patched clone would): (a) the camera is the base before, on the press frame and
///       after the out settle, and at rest with the rest FOV; (b) the gate key (closet 1.30, desk 1.40, the occlusion) on the Hidden
///       frame at the research's E, the lag at today's E, the turn to the player's own look under 0.05 degrees; (c) no frame step
///       above 6 m/s, 700 deg/s or 30 deg/s of FOV, LEAVE on the first Hidden frame and at rest; the desk's LEAVE in its tail (the
///       push: BACK, turn 2 late: TURN-OUT): the back-out, no carry over 2, no frame over 300 deg/s from LEAVE on; (d) motion 0.5;
///       (e) motion 0, the cut (also pressed between frames, as the harness films, with the body 3 cm higher at EndHide);
///       (f) the latch; (g) an undressed desk, and one with a chair box in front of its knee: the dip and the cut, not the base's
///       slide; (h) the rig's contract; (i) no allocation (a closet, a desk with a back-out); (j) the door gate; (m) the closet: on every
///       frame, its moving door as it stands on it, the camera is 0.1 m or more from every part of the cabinet; back in from a way out
///       (i) too, its door open as the Relay's look leaves it (OnHideCheckBegan), and the lesson closet's way in and out (its stand point
///       is in front of the door that opens).
/// Reflection (read-only, as the spec asks; nothing is written to the game): the private consts FrontRooms3DGame.Walk and
/// HideSettlePitch (GetRawConstantValue; SKIP, not FAIL, when renamed), and this layer's own private press handlers OnHideEntering /
/// OnHideLeaving, which the fake hiding line calls as the game's events would (FrontRoomsPhoneTakeShotTests calls its take's private
/// Begin the same way). The camera motion setting is set for (d) and (e) and put back (it writes PlayerPrefs).
/// ASCII only, no tuples (RULES 13).
/// </summary>
public static class FrontRoomsHideCameraTests
{
    static readonly StringBuilder Log = new StringBuilder();
    sealed class Result { public string name; public bool pass; public string detail; }
    static readonly List<Result> Results = new List<Result>();
    static readonly CultureInfo Inv = CultureInfo.InvariantCulture;
    const BindingFlags SF = BindingFlags.Static | BindingFlags.NonPublic | BindingFlags.Public;
    static string outDir;
    static MethodInfo onEntering, onLeaving;
    static readonly List<GameObject> made = new List<GameObject>();
    static int motionWas = -1;

    public static void RunBatch()
    {
        var args = Environment.GetCommandLineArgs();
        outDir = Path.Combine(Directory.GetParent(Application.dataPath).FullName, "Verification", "hide_camera", "tests");
        for (var i = 0; i < args.Length - 1; i++) if (args[i] == "-hcTestOut") outDir = args[i + 1];
        Directory.CreateDirectory(outDir);
        EditorSceneManager.NewScene(NewSceneSetup.EmptyScene, NewSceneMode.Single);
        var type = typeof(FrontRoomsHideCamera);
        onEntering = type.GetMethod("OnHideEntering", SF);
        onLeaving = type.GetMethod("OnHideLeaving", SF);
        Run("H1 tables", H1Tables);
        Run("H2 PCHIP", H2Pchip);
        Run("H3 re-fit ends", H3Ends);
        Run("H4 clearance", H4Clearance);
        Run("H5 near plane", H5Near);
        Run("H6 the layer on a rig", H6Layer);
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
    static string F2(float f) { return f.ToString("0.00", Inv); }

    static void Say(string s)
    {
        Log.AppendLine(s);
        Debug.Log("[HideCameraTests] " + s);
    }

    static void Check(bool ok, string name, string detail)
    {
        Results.Add(new Result { name = name, pass = ok, detail = detail });
        Say((ok ? "ok   " : "FAIL ") + name + " :: " + detail);
    }

    static void Skip(string name, string why)
    {
        Results.Add(new Result { name = name, pass = true, detail = "SKIP: " + why });
        Say("SKIP " + name + " :: " + why);
    }

    static void Run(string title, Action body)
    {
        Say("== " + title);
        try { body(); }
        catch (Exception e) { Check(false, title + " threw", e.GetType().Name + ": " + e.Message + " @ " + (e.StackTrace ?? "").Split('\n')[0]); }
        finally { TearDown(); }
    }

    static void TearDown()
    {
        FrontRoomsHideCamera.UnbindForTools();
        FrontRoomsHideCamera.StateForTools = null;
        FrontRoomsHideCamera.Enabled = true;
        FrontRoomsHideCamera.MinTimeScaleForTools = -1f;
        FrontRoomsHideCamera.Beat -= OnBeat;
        RestoreMotion();
        try { FrontRoomsHandheld.ClearForce(); } catch (Exception) { }
        for (var i = 0; i < made.Count; i++) if (made[i] != null) UnityEngine.Object.DestroyImmediate(made[i]);
        made.Clear();
    }

    static void SetMotion(int percent)
    {
        if (motionWas < 0) motionWas = FrontRoomsSettings.CameraMotionPercent;
        FrontRoomsSettings.SetCameraMotion(percent);
    }

    static void RestoreMotion()
    {
        if (motionWas < 0) return;
        FrontRoomsSettings.SetCameraMotion(motionWas);
        motionWas = -1;
    }

    static readonly FrontRoomsHideTable[] Tables =
    {
        FrontRoomsHideCameraKeys.ClosetIn, FrontRoomsHideCameraKeys.ClosetOut, FrontRoomsHideCameraKeys.DeskIn,
        FrontRoomsHideCameraKeys.DeskInNear, FrontRoomsHideCameraKeys.DeskOut,
    };

    static Vector3 KeyEye(FrontRoomsHideKey k) { return new Vector3(k.x, k.y, k.z); }

    // ---------------------------------------------------------------- H1 the tables
    static void H1Tables()
    {
        foreach (var tb in Tables)
        {
            var keys = tb.keys;
            var n = keys.Length;
            var rising = true;
            for (var i = 1; i < n; i++) rising &= keys[i].t > keys[i - 1].t;
            Check(rising && n >= 2 && n <= FrontRoomsHidePath.MaxKeys, "H1a " + tb.name + " times rise", n + " keys, End " + F(tb.End));
            var k0 = keys[0];
            var kn = keys[n - 1];
            var columns = tb.entering ? k0.sw == 1f && k0.hw == 0f && kn.sw == 0f && kn.hw == 1f : k0.sw == 0f && k0.hw == 1f && kn.sw == 1f && kn.hw == 0f;
            var from = tb.entering ? tb.standDesign : tb.hideDesign;
            var to = tb.entering ? tb.hideDesign : tb.standDesign;
            var eyes = (KeyEye(k0) - from).magnitude < 1e-5f && (KeyEye(kn) - to).magnitude < 1e-5f;
            Check(columns && eyes, "H1b " + tb.name + " re-fit columns and design eyes", "first sw/hw " + k0.sw + "/" + k0.hw + ", last " + kn.sw + "/" + kn.hw
                + "; first eye " + KeyEye(k0) + " (design " + from + "), last " + KeyEye(kn) + " (design " + to + ")");
            var fovOk = true;
            for (var i = 0; i < n; i++) fovOk &= Mathf.Abs(keys[i].fov - 76f) <= FrontRoomsShotTimings.MaxFovDeltaDeg;
            var beatsOk = tb.beats != null;
            for (var i = 0; beatsOk && i < tb.beats.Length; i++) beatsOk &= tb.beats[i].t >= 0f && tb.beats[i].t <= tb.End;
            Check(tb.gate > 0f && tb.gate <= tb.End && fovOk && beatsOk && tb.doorGateT <= tb.End, "H1c " + tb.name + " gate, FOV, beats in range",
                "gate " + F(tb.gate) + ", door gate " + F(tb.doorGateT) + "/" + F(tb.doorGateOpen) + ", " + (tb.beats != null ? tb.beats.Length : 0) + " beats");
            if (tb.entering)
            {
                var outTable = tb == FrontRoomsHideCameraKeys.ClosetIn ? FrontRoomsHideCameraKeys.ClosetOut : FrontRoomsHideCameraKeys.DeskOut;
                var restFov = tb == FrontRoomsHideCameraKeys.ClosetIn ? 71f : 72f;
                Check(kn.yaw == 180f && kn.pitch == -FrontRoomsHideCameraKeys.AssumedSettlePitch && kn.roll == 0f && kn.fov == restFov && outTable.keys[0].fov == restFov,
                    "H1d " + tb.name + " ends facing out at the settle pitch and the rest FOV", "yaw " + F(kn.yaw) + " pitch " + F(kn.pitch) + " fov " + F(kn.fov)
                    + " (out starts at " + F(outTable.keys[0].fov) + ")");
            }
            else
                Check(kn.yaw == 180f && kn.pitch == 0f && kn.roll == 0f && kn.fov == 76f && k0.yaw == 180f && k0.pitch == 0f, "H1d " + tb.name + " starts and ends level at 180",
                    "first yaw/pitch " + F(k0.yaw) + "/" + F(k0.pitch) + ", last " + F(kn.yaw) + "/" + F(kn.pitch) + " fov " + F(kn.fov));
            // B (the desk): the time rule past the gate (tailScale 1) and the gate a key (the occlusion 1.40, DeskOut's 0.85)
            var desk = tb == FrontRoomsHideCameraKeys.DeskIn || tb == FrontRoomsHideCameraKeys.DeskInNear || tb == FrontRoomsHideCameraKeys.DeskOut;
            var gateKey = false;
            for (var i = 0; i < n; i++) gateKey |= Mathf.Abs(keys[i].t - tb.gate) < 1e-5f;
            var wantEnd = tb == FrontRoomsHideCameraKeys.DeskOut ? 1.74f : 3.44f;
            Check(desk ? tb.tailScale == 1f && gateKey && Mathf.Abs(tb.End - wantEnd) < 1e-5f : tb.tailScale == 0f, "H1g " + tb.name + (desk ? " B: tailScale 1, the gate a key, End " + F2(wantEnd) : " tailScale 0"),
                "tailScale " + F(tb.tailScale) + ", gate " + F(tb.gate) + (gateKey ? " (a key)" : " (no key)") + ", End " + F(tb.End));
        }
        // the beat enum: append-only (sound reads it by name), B's Hand, Back, Grip after the last of 12-19's first pass (Knee)
        var names = Enum.GetNames(typeof(FrontRoomsHideCamBeat));
        var order = new[] { "Anticipate", "Step", "Cross", "Turn", "Reach", "Latch", "Settled", "Push", "Clear", "Stand", "LookDown", "Crouch", "Sit", "Scoot", "Edge", "KneesUp", "Duck", "Knee", "Hand", "Back", "Grip" };
        var kept = names.Length >= order.Length;
        for (var i = 0; kept && i < order.Length; i++) kept &= (int)(FrontRoomsHideCamBeat)Enum.Parse(typeof(FrontRoomsHideCamBeat), order[i]) == i;
        Check(kept, "H1h the beat enum append-only (Hand, Back, Grip at 18, 19, 20)", names.Length + " names: " + string.Join(",", names));
        // the copied literals (read-only reflection on two private consts; SKIP when renamed)
        var walk = typeof(FrontRooms3DGame).GetField("Walk", SF);
        if (walk == null || !walk.IsLiteral) Skip("H1e FrontRooms3DGame.Walk = GameWalkSpeed", "no private const Walk (renamed?)");
        else
        {
            var v = Convert.ToSingle(walk.GetRawConstantValue(), Inv);
            Check(v == FrontRoomsHideCamera.GameWalkSpeed, "H1e FrontRooms3DGame.Walk = GameWalkSpeed", "Walk " + F(v) + ", copy " + F(FrontRoomsHideCamera.GameWalkSpeed));
        }
        var settle = typeof(FrontRooms3DGame).GetField("HideSettlePitch", SF);
        if (settle == null || !settle.IsLiteral) Skip("H1f HideSettlePitch = AssumedSettlePitch", "no private const HideSettlePitch (renamed?)");
        else
        {
            var v = Convert.ToSingle(settle.GetRawConstantValue(), Inv);
            Check(v == FrontRoomsHideCameraKeys.AssumedSettlePitch, "H1f HideSettlePitch = AssumedSettlePitch", "HideSettlePitch " + F(v) + ", copy " + F(FrontRoomsHideCameraKeys.AssumedSettlePitch));
        }
        Say("the game's seconds here: HideEnterSeconds " + F(FrontRooms3DGame.HideEnterSeconds) + ", HideLeaveSeconds " + F(FrontRooms3DGame.HideLeaveSeconds) + ", a desk's " + F(FrontRooms3DGame.HideDeskEnterSeconds) + " and " + F(FrontRooms3DGame.HideDeskLeaveSeconds)
            + " (the 0.6 s walk cap, H BeginHide, is an inline literal: FrontRoomsHideCamera.GameWalkCap " + F(FrontRoomsHideCamera.GameWalkCap) + ")");
    }

    // ---------------------------------------------------------------- H2 PCHIP
    static void H2Pchip()
    {
        var p = new FrontRoomsHidePath();
        foreach (var tb in Tables)
        {
            for (var turn = -1; turn <= 1; turn += 2)
            {
                p.Resolve(tb, tb.standDesign, tb.hideDesign, turn);
                var through = 0f;
                var ends = 0f;
                var over = 0f;
                for (var c = 0; c < FrontRoomsHidePath.Channels; c++)
                {
                    for (var i = 0; i < p.n; i++) through = Mathf.Max(through, Mathf.Abs(p.Sample(c, p.t[i]) - p.v[c, i]));
                    ends = Mathf.Max(ends, Mathf.Max(Mathf.Abs(p.m[c, 0]), Mathf.Abs(p.m[c, p.n - 1])));
                    for (var i = 0; i < p.n - 1; i++)
                    {
                        var lo = Mathf.Min(p.v[c, i], p.v[c, i + 1]);
                        var hi = Mathf.Max(p.v[c, i], p.v[c, i + 1]);
                        for (var j = 1; j < 1000; j++)
                        {
                            var x = p.Sample(c, Mathf.Lerp(p.t[i], p.t[i + 1], j / 1000f));
                            over = Mathf.Max(over, Mathf.Max(lo - x, x - hi));
                        }
                    }
                }
                Check(through < 1e-5f && ends == 0f && over < 1e-4f, "H2 " + tb.name + (turn < 0 ? " mirrored" : ""),
                    "through the keys " + through.ToString("0.0e0", Inv) + ", end slopes " + F(ends) + ", overshoot " + over.ToString("0.0e0", Inv));
            }
        }
    }

    // ---------------------------------------------------------------- H3 the re-fit ends
    static readonly float[] DeskX = { -.003f, .397f, -.403f };
    static readonly float[] DeskZ = { .75f, 1f, .6f, 1.25f };

    static void H3Ends()
    {
        var p = new FrontRoomsHidePath();
        var worst = 0f;
        var angles = true;
        var cases = 0;
        // a built closet's eyes in its own frame (the wardrobe's: the stand point beside the opening's middle), and the corner's
        var closet = FrontRoomsHideCloset.Build(null, Pose.identity);
        made.Add(closet.gameObject);
        Vector3 unusedO, unusedAcross, unusedOut, closetS, closetH;
        Eyes(ClosetSpot(closet), out unusedO, out unusedAcross, out unusedOut, out closetS, out closetH);
        var cornerS = new Vector3(0f, 1.62f + FrontRoomsHideCamera.DefaultSkin, .98f);
        var cornerH = new Vector3(0f, .95f, -.12f);
        // D-B in the layer's desk frame (x = the knee's middle - desk-local x, z = desk-local z - the front edge): (-0.222, 0.50, -0.271)
        var eye = FrontRoomsHideDress.OfficeDeskHideEye;
        var knee = FrontRoomsHideDress.OfficeDeskKnee;
        var deskH = new Vector3(knee.center.x - eye.x, FrontRoomsHideSpots.DeskEyeHeight, eye.z - knee.max.z);
        for (var turn = -1; turn <= 1; turn += 2)
        {
            // the closet and the storage corner, both turns
            for (var corner = 0; corner < 2; corner++)
            {
                var eyeS = corner == 1 ? cornerS : closetS;
                var eyeH = corner == 1 ? cornerH : closetH;
                worst = Mathf.Max(worst, Ends(p, FrontRoomsHideCameraKeys.ClosetIn, eyeS, eyeH, turn, ref angles));
                worst = Mathf.Max(worst, Ends(p, FrontRoomsHideCameraKeys.ClosetOut, eyeS, eyeH, turn, ref angles));
                cases += 2;
            }
            // a one-sided desk resolves with its side's turn: D-B at turn -1, the mirrored desk (the open end the other way) at +1
            var H = new Vector3(-turn * deskH.x, deskH.y, deskH.z);
            foreach (var x in DeskX)
                foreach (var z in DeskZ)
                {
                    var S = new Vector3(x, 1.62f + FrontRoomsHideCamera.DefaultSkin, z);
                    worst = Mathf.Max(worst, Ends(p, FrontRoomsHideCameraKeys.DeskIn, S, H, turn, ref angles));
                    worst = Mathf.Max(worst, Ends(p, FrontRoomsHideCameraKeys.DeskInNear, S, H, turn, ref angles));
                    worst = Mathf.Max(worst, Ends(p, FrontRoomsHideCameraKeys.DeskOut, S, H, turn, ref angles));
                    cases += 3;
                }
        }
        Check(worst < 1e-3f && angles, "H3 re-fit ends", cases + " paths: worst end " + (worst * 1000f).ToString("0.000", Inv) + " mm; In end angles (+-180, -6) " + angles
            + "; the closet's stand eye " + closetS.ToString("F4") + ", hidden eye " + closetH.ToString("F4") + "; the desk's hidden eye " + deskH);
    }

    static float Ends(FrontRoomsHidePath p, FrontRoomsHideTable tb, Vector3 S, Vector3 H, int turn, ref bool angles)
    {
        p.Resolve(tb, S, H, turn);
        var a = tb.entering ? S : H;
        var b = tb.entering ? H : S;
        if (tb.entering)
            angles &= p.Sample(FrontRoomsHidePath.Yaw, p.End) == 180f * turn && p.Sample(FrontRoomsHidePath.Pitch, p.End) == -FrontRoomsHideCameraKeys.AssumedSettlePitch;
        return Mathf.Max((p.Eye(0f) - a).magnitude, (p.Eye(p.End) - b).magnitude);
    }

    // ---------------------------------------------------------------- H4 clearance
    // A built closet's spot as FrontRoomsHideSpots.ClosetSpotOf makes it: the hidden feet are the closet's own (HideLocal), the stand point
    // in front of its middle, a lesson closet's in front of the door that opens.
    static FrontRoomsHideSpot ClosetSpot(FrontRoomsHideCloset closet, bool lesson = false)
    {
        var frame = closet.transform;
        var outward = frame.forward;
        outward.y = 0f;
        outward.Normalize();
        var hide = frame.TransformPoint(closet.HideLocal);
        hide.y = frame.position.y;
        var stand = frame.TransformPoint(new Vector3(lesson ? closet.OpeningCentreX : 0f, 0f, FrontRoomsHideSpots.ClosetStandOut));
        stand.y = frame.position.y;
        return new FrontRoomsHideSpot(1, FrontRoomsHideKind.Closet, new GridCoord(0, 0), new GridCoord(0, 0), stand, hide, outward, FrontRoomsHideSpots.ClosetEyeHeight,
            new Bounds(frame.position, Vector3.one), "test closet", false, new Pose(frame.position, frame.rotation), closet);
    }

    // A closet for the clearance checks: its colliders, and each door as one whole box in the door's own frame (the louvres carry no
    // collider, so that sight passes them; their steel is drawn all the same). Nothing allocates after the constructor.
    sealed class ClosetParts
    {
        readonly Collider[] solids;
        readonly Transform leaf, shut;
        readonly Bounds leafBox, shutBox;

        public ClosetParts(FrontRoomsHideCloset closet)
        {
            leaf = closet.Leaf;
            shut = closet.transform.Find("leaf fixed");
            if (shut == null) throw new Exception("the closet has no shut door (leaf fixed)");
            leafBox = Whole(leaf);
            shutBox = Whole(shut);
            var rest = new List<Collider>();
            foreach (var c in closet.GetComponentsInChildren<Collider>(true))
                if (c.transform != leaf && c.transform != shut) rest.Add(c);
            solids = rest.ToArray();
        }

        static Bounds Whole(Transform door)
        {
            var boxes = door.GetComponents<BoxCollider>();
            var whole = new Bounds(boxes[0].center, boxes[0].size);
            for (var i = 1; i < boxes.Length; i++) whole.Encapsulate(new Bounds(boxes[i].center, boxes[i].size));
            return whole;
        }

        // The distance to its nearest part, the moving door as it stands.
        public float Least(Vector3 p)
        {
            var least = Mathf.Sqrt(Mathf.Min(leafBox.SqrDistance(leaf.InverseTransformPoint(p)), shutBox.SqrDistance(shut.InverseTransformPoint(p))));
            for (var i = 0; i < solids.Length; i++)
                if (solids[i].enabled) least = Mathf.Min(least, (solids[i].ClosestPoint(p) - p).magnitude);
            return least;
        }
    }

    // A desk's spot as FrontRoomsHideSpots' DeskSpot makes it: the hidden feet under D-B's eye (FrontRoomsHideDress.OfficeDeskHideEye),
    // the stand point a try out from the knee's front.
    static FrontRoomsHideSpot DeskSpot(Transform desk, float across, float outMetres)
    {
        var outward = desk.forward;
        outward.y = 0f;
        outward.Normalize();
        var side = Vector3.Cross(Vector3.up, outward);
        var knee = FrontRoomsHideDress.OfficeDeskKnee;
        var eye = FrontRoomsHideDress.OfficeDeskHideEye;
        var hide = desk.TransformPoint(new Vector3(eye.x, 0f, eye.z));
        hide.y = desk.position.y;
        var front = desk.TransformPoint(new Vector3(.2f, 0f, .381f));
        front.y = desk.position.y;
        // research x = -(the across offset): the stand tries' research x -0.003, +0.397, -0.403 are offsets 0, -0.4, +0.4
        var stand = front + outward * outMetres + side * (-across - .003f);
        return new FrontRoomsHideSpot(2, FrontRoomsHideKind.Desk, new GridCoord(0, 0), new GridCoord(0, 0), stand, hide, outward,
            Mathf.Min(FrontRoomsHideSpots.DeskEyeHeight, knee.max.y - .12f), new Bounds(desk.position, Vector3.one), FrontRoomsHideSpots.DeskKit);
    }

    static Vector3 ToFrame(Vector3 o, Vector3 across, Vector3 outward, Vector3 p)
    {
        var d = p - o;
        return new Vector3(Vector3.Dot(d, across), d.y, Vector3.Dot(d, outward));
    }

    static Vector3 ToWorld(Vector3 o, Vector3 across, Vector3 outward, Vector3 q) { return o + across * q.x + Vector3.up * q.y + outward * q.z; }

    static void Eyes(FrontRoomsHideSpot spot, out Vector3 o, out Vector3 across, out Vector3 outward, out Vector3 S, out Vector3 H)
    {
        FrontRoomsHideCamera.FrameForTools(spot, out o, out across, out outward);
        // the stand eye where the hide stands the body: HideStandFeet (the stand point raised by the 0.03 skin) plus PlayerEye
        S = FrontRoomsHideCamera.StandEyeForTools(spot, FrontRoomsHideCamera.DefaultSkin);
        H = ToFrame(o, across, outward, spot.HidePoint) + new Vector3(0f, spot.EyeHeight, 0f);
    }

    // The test's own probe (the layer's rule: a 0.1 m sphere, 1/40 table s a cast, the closet's leaf passed by; the spot kind's
    // camera-only proxies kept 0.1 m off too) and the least clearance to every other enabled collider and proxy (Collider.ClosestPoint
    // on 1/240 table s samples).
    static bool ProbeAndClearance(FrontRoomsHidePath p, Vector3 o, Vector3 across, Vector3 outward, Transform leaf, List<Collider> all, out float least, out string blocker,
        FrontRoomsHideSpot proxiesOf = null)
    {
        blocker = null;
        var clear = true;
        var a = ToWorld(o, across, outward, p.Eye(0f));
        for (var tau = 0f; tau < p.End;)
        {
            var next = Mathf.Min(p.End, tau + 1f / 40f);
            if (p.End - next < 1e-4f) next = p.End;
            var b = ToWorld(o, across, outward, p.Eye(next));
            var d = b - a;
            var dist = d.magnitude;
            foreach (var h in Physics.SphereCastAll(a, .1f, dist > 1e-5f ? d / dist : Vector3.up, Mathf.Max(dist, 1e-4f), ~0, QueryTriggerInteraction.Ignore))
            {
                if (h.collider == null || (leaf != null && h.collider.transform.IsChildOf(leaf))) continue;
                if (clear) blocker = h.collider.name + " at tau " + F(tau);
                clear = false;
            }
            a = b;
            tau = next;
        }
        least = float.MaxValue;
        for (var tau = 0f; tau <= p.End + 1e-5f; tau += 1f / 240f)
        {
            var q = ToWorld(o, across, outward, p.Eye(Mathf.Min(tau, p.End)));
            foreach (var c in all)
            {
                if (c == null || !c.enabled || (leaf != null && c.transform.IsChildOf(leaf))) continue;
                var mc = c as MeshCollider;
                if (mc != null && !mc.convex) continue;
                least = Mathf.Min(least, (c.ClosestPoint(q) - q).magnitude);
            }
            if (proxiesOf == null) continue;
            var dp = FrontRoomsHideCamera.ProxyDistanceForTools(proxiesOf, q);
            least = Mathf.Min(least, dp);
            if (dp < .1f && clear)
            {
                blocker = "a camera proxy at tau " + F(tau);
                clear = false;
            }
        }
        return clear;
    }

    static void H4Clearance()
    {
        var closet = FrontRoomsHideCloset.Build(null, new Pose(Vector3.zero, Quaternion.Euler(0f, 37f, 0f)));
        made.Add(closet.gameObject);
        closet.SetOpen(1f, 0f);
        var deskGo = new GameObject(FrontRoomsHideDress.OfficeDeskKit);
        made.Add(deskGo);
        deskGo.transform.SetPositionAndRotation(new Vector3(8f, 0f, 3f), Quaternion.Euler(0f, -110f, 0f));
        FrontRoomsHideDress.OpenColliders(deskGo);
        Physics.SyncTransforms();
        var p = new FrontRoomsHidePath();
        // the closet, from its stand point, and from the lesson closet's
        var spot = ClosetSpot(closet);
        var lessonSpot = ClosetSpot(closet, true);
        Vector3 o, across, outward, S, H, lessonS;
        Eyes(lessonSpot, out o, out across, out outward, out lessonS, out H);
        Eyes(spot, out o, out across, out outward, out S, out H);
        var all = new List<Collider>(closet.GetComponentsInChildren<Collider>(true));
        var parts = new ClosetParts(closet);
        float least;
        string blocker;
        foreach (var lesson in new[] { false, true })
        foreach (var tb in new[] { FrontRoomsHideCameraKeys.ClosetIn, FrontRoomsHideCameraKeys.ClosetOut })
        {
            p.Resolve(tb, lesson ? lessonS : S, H, 1);
            var clear = ProbeAndClearance(p, o, across, outward, closet.Leaf, all, out least, out blocker);
            // the doors whole (the louvres filled in), the moving one standing open; and where the path meets the door plane
            var whole = float.MaxValue;
            var crossing = float.NaN;
            for (var tau = 0f; tau <= p.End + 1e-5f; tau += 1f / 240f)
            {
                var q = p.Eye(Mathf.Min(tau, p.End));
                whole = Mathf.Min(whole, parts.Least(ToWorld(o, across, outward, q)));
                if (float.IsNaN(crossing) && (tb.entering ? q.z <= 0f : q.z >= 0f)) crossing = q.x;
            }
            Check(clear && least > .1f && whole > .1f, "H4a " + tb.name + (lesson ? " clears (the lesson closet)" : " clears"), "least clearance " + F(least) + " m (the leaf aside), " + F(whole)
                + " m with its doors whole, the moving one open; the eye meets the door plane " + F(crossing) + " m off the opening's middle" + (blocker != null ? ", blocked by " + blocker : ""));
        }
        string table, why;
        var lIn = FrontRoomsHideCamera.ValidateForTools(lessonSpot, false, out table, out why);
        var ltIn = table;
        var lOut = FrontRoomsHideCamera.ValidateForTools(lessonSpot, true, out table, out why);
        Check(lIn && ltIn == "closet_in" && lOut && table == "closet_out", "H4b ValidateForTools agrees (the lesson closet)", "in " + ltIn + ", out " + table + " " + why);
        var vIn = FrontRoomsHideCamera.ValidateForTools(spot, false, out table, out why);
        var tIn = table;
        var vOut = FrontRoomsHideCamera.ValidateForTools(spot, true, out table, out why);
        Check(vIn && tIn == "closet_in" && vOut && table == "closet_out", "H4b ValidateForTools agrees (closet)", "in " + tIn + ", out " + table + " " + why);
        // the closet's frame is its own: the middle of the moving door's opening on the door plane, the hinge at +x (the turn's side), the
        // hidden eye inside the opening's width, HideBack behind the door plane
        Vector3 centre, openOut;
        float half, bottom, top;
        var built = closet.OpeningWorld(out centre, out openOut, out half, out bottom, out top);
        var hinge = ToFrame(o, across, outward, closet.Hinge.position);
        Check(built && (o - centre).magnitude < 1e-4f && Vector3.Dot(openOut, outward) > .9999f && hinge.x > 0f && Mathf.Abs(hinge.x - half) < .01f
            && Mathf.Abs(H.x) < half && Mathf.Abs(H.z + FrontRoomsHideCloset.HideBack) < 1e-4f && Mathf.Abs(S.x - closet.OpeningCentreX) < 1e-4f,
            "H4g the closet's frame is its opening", "the origin " + F((o - centre).magnitude * 1000f) + " mm off the opening's middle, half its width " + F(half) + " m, the hinge at x "
            + F(hinge.x) + "; the stand eye " + S.ToString("F4") + ", the hidden eye " + H.ToString("F4"));
        // the desk (B, D-B): its cubicle panel 12 mm behind it (FrontRoomsOfficeKit.BuildStation: every hide desk has one or a wall);
        // every stand try at the D-B turn (-1: the head to the open end); the near table at 1.0 and 1.25 m
        var panel = DeskBox(deskGo.transform, new Vector3(.197f, .76f, -.4265f), new Vector3(3f, 1.52f, .067f), Quaternion.identity, Vector3.zero, "HC cubicle panel");
        Physics.SyncTransforms();
        var deskAll = new List<Collider>(deskGo.GetComponentsInChildren<Collider>(true)) { panel };
        var worst = float.MaxValue;
        var worstNear = float.MaxValue;
        var worstOut = float.MaxValue;
        var fails = new StringBuilder();
        var validate = true;
        const int turnDb = -1;
        foreach (var x in DeskX)
            foreach (var z in DeskZ)
            {
                var ds = DeskSpot(deskGo.transform, x, z);
                Eyes(ds, out o, out across, out outward, out S, out H);
                p.Resolve(FrontRoomsHideCameraKeys.DeskIn, S, H, turnDb);
                if (!ProbeAndClearance(p, o, across, outward, null, deskAll, out least, out blocker, ds)) fails.Append(" desk_in " + F2(x) + "/" + F2(z) + ": " + blocker + ";");
                worst = Mathf.Min(worst, least);
                if (z > .9f)
                {
                    p.Resolve(FrontRoomsHideCameraKeys.DeskInNear, S, H, turnDb);
                    if (!ProbeAndClearance(p, o, across, outward, null, deskAll, out least, out blocker, ds)) fails.Append(" desk_in_near " + F2(x) + "/" + F2(z) + ": " + blocker + ";");
                    worstNear = Mathf.Min(worstNear, least);
                }
                p.Resolve(FrontRoomsHideCameraKeys.DeskOut, S, H, turnDb);
                if (!ProbeAndClearance(p, o, across, outward, null, deskAll, out least, out blocker, ds)) fails.Append(" desk_out " + F2(x) + "/" + F2(z) + ": " + blocker + ";");
                worstOut = Mathf.Min(worstOut, least);
                var a = FrontRoomsHideCamera.ValidateForTools(ds, false, out table, out why);
                var ta = table;
                var b = FrontRoomsHideCamera.ValidateForTools(ds, true, out table, out why);
                if (!a || ta != "desk_in" || !b || table != "desk_out") { validate = false; fails.Append(" validate " + F2(x) + "/" + F2(z) + ": " + ta + " " + table + " " + why + ";"); }
            }
        Check(fails.Length == 0 && worst > .1f && worstNear > .1f && worstOut > .1f, "H4c the desk's B paths clear (12 stand tries, D-B's turn, the cubicle panel and the proxies)",
            "least clearance " + F(worst) + " m (desk_in; about 0.124 expected: the apron at the duck), " + F(worstNear) + " m (desk_in_near), " + F(worstOut)
            + " m (desk_out; about 0.150)" + fails);
        Check(validate, "H4d ValidateForTools agrees (desk)", validate ? "desk_in / desk_out at every stand try" : fails.ToString());
        // two rolled chairs (Kit_TaskChair_Armed's box, desk-local, turned as FrontRoomsHideDress.DeskKnee leaves them) at their own
        // stand tries: DeskIn and DeskOut clear them (b_desk_spec.md 14: 0.219 / 0.402 m and 0.187 / 0.363 m)
        var chairX = new[] { 0f, .25f };
        var chairZ = new[] { 1.53f, 1.48f };
        var chairYaw = new[] { 215f, 250f };
        var tryX = new[] { -.403f, .397f };
        var tryZ = new[] { .75f, .60f };
        var chairFails = new StringBuilder();
        var chairLeast = "";
        for (var c = 0; c < 2; c++)
        {
            var chair = DeskBox(deskGo.transform, new Vector3(chairX[c], 0f, chairZ[c]), new Vector3(.624f, .954f, .656f), Quaternion.Euler(0f, chairYaw[c], 0f),
                new Vector3(0f, .477f, -.029f), "HC rolled chair");
            Physics.SyncTransforms();
            var one = new List<Collider> { chair };
            var ds = DeskSpot(deskGo.transform, tryX[c], tryZ[c]);
            Eyes(ds, out o, out across, out outward, out S, out H);
            var inAll = new List<Collider>(deskAll) { chair };
            foreach (var tb in new[] { FrontRoomsHideCameraKeys.DeskIn, FrontRoomsHideCameraKeys.DeskOut })
            {
                p.Resolve(tb, S, H, turnDb);
                if (!ProbeAndClearance(p, o, across, outward, null, inAll, out least, out blocker, ds)) chairFails.Append(" " + tb.name + " chair " + c + ": " + blocker + ";");
                float toChair;
                string unused;
                ProbeAndClearance(p, o, across, outward, null, one, out toChair, out unused);
                chairLeast += " " + tb.name + " " + F(toChair) + " m from chair " + c + ";";
            }
            UnityEngine.Object.DestroyImmediate(chair.gameObject);
            Physics.SyncTransforms();
        }
        Check(chairFails.Length == 0, "H4e rolled chairs at two clear places: DeskIn and DeskOut keep the 0.1 m sphere off them", chairLeast + chairFails);
        // the camera proxies of parts with no collider: the cross brace's middle is in one, the D-B rest eye well clear of them; a closet
        // has none, its jamb beside the hinge and its shut door (clear of the louvres) are solid
        var dsp = DeskSpot(deskGo.transform, -.003f, .75f);
        var braceMid = deskGo.transform.TransformPoint(new Vector3(.2f, .6995f, 0f));
        var restEye = dsp.HidePoint + Vector3.up * dsp.EyeHeight;
        var atBrace = FrontRoomsHideCamera.ProxyDistanceForTools(dsp, braceMid);
        var atRest = FrontRoomsHideCamera.ProxyDistanceForTools(dsp, restEye);
        var toHinge = Vector3.Cross(openOut, Vector3.up);
        var behind = Vector3.up - openOut * .01f;
        var jamb = centre + behind + toHinge * (half + .01f);
        var shutDoor = centre + behind - toHinge * (half + .03f);
        var noProxy = FrontRoomsHideCamera.ProxyDistanceForTools(spot, jamb) == float.MaxValue;
        var atJamb = Nearest(all, jamb);
        var atShut = Nearest(all, shutDoor);
        Check(atBrace < 1e-4f && atRest > .15f && noProxy && atJamb < 1e-4f && atShut < 1e-4f, "H4f the camera proxies (brace, rails); a closet's jamb and shut door are solid",
            "the brace's middle " + F(atBrace) + " m, the D-B rest eye " + F(atRest) + " m; the closet has no proxy " + noProxy + ", its jamb " + F(atJamb) + " m, its shut door "
            + F(atShut) + " m from a collider");
    }

    // The least distance from a point to the enabled ones of these colliders (0 inside one).
    static float Nearest(List<Collider> of, Vector3 p)
    {
        var least = float.MaxValue;
        foreach (var c in of)
            if (c != null && c.enabled) least = Mathf.Min(least, (c.ClosestPoint(p) - p).magnitude);
        return least;
    }

    // A box collider on its own object placed in a desk's frame (desk-local position and turn), for H4's panel and chairs.
    static BoxCollider DeskBox(Transform desk, Vector3 local, Vector3 size, Quaternion turn, Vector3 centre, string name)
    {
        var go = new GameObject(name);
        made.Add(go);
        go.transform.SetPositionAndRotation(desk.TransformPoint(local), desk.rotation * turn);
        var box = go.AddComponent<BoxCollider>();
        box.center = centre;
        box.size = size;
        return box;
    }

    // ---------------------------------------------------------------- H5 the near plane
    static void H5Near()
    {
        // The closet's rest eye looking out (+z) behind its shut doors, taken whole: HideBack less a door's thickness.
        var closet = FrontRoomsHideCloset.Build(null, Pose.identity);
        made.Add(closet.gameObject);
        closet.SetOpen(0f, 0f);
        Physics.SyncTransforms();
        var gap = new ClosetParts(closet).Least(closet.transform.TransformPoint(closet.HideLocal + Vector3.up * FrontRoomsHideSpots.ClosetEyeHeight));
        var worst02 = 0f;
        var worst03 = 0f;
        var worst06 = 0f;
        try
        {
            FrontRoomsHandheld.Force(FrontRoomsHandheld.IPhonePro);
            foreach (var fov in new[] { 71f, 76f })
                foreach (var aspect in new[] { 16f / 9f, 4f / 3f, 19.5f / 9f, 21f / 9f, 32f / 9f })
                {
                    var v = FrontRoomsHandheld.AspectFov(fov, aspect);
                    for (var yaw = -35; yaw <= 35; yaw++)
                        for (var pitch = -30; pitch <= 20; pitch++)
                        {
                            worst02 = Mathf.Max(worst02, Reach(.02f, v, aspect, yaw, pitch));
                            worst03 = Mathf.Max(worst03, Reach(.03f, v, aspect, yaw, pitch));
                            worst06 = Mathf.Max(worst06, Reach(.06f, v, aspect, yaw, pitch));
                        }
                }
        }
        finally { FrontRoomsHandheld.ClearForce(); }
        Check(worst02 <= gap - .005f, "H5a the near plane 0.02 stays behind the shut doors", "deepest corner " + F(worst02) + " m ahead, the doors " + F(gap) + " m: margin " + F(gap - worst02));
        Check(worst03 <= gap - .005f, "H5c the near plane 0.03 (the hiding line's HideClosetNearClip) stays behind the shut doors",
            "deepest corner " + F(worst03) + " m ahead, the doors " + F(gap) + " m: margin " + F(gap - worst03));
        Say("the game's 0.06: deepest corner " + F(worst06) + " m ahead of the eye, " + F(worst06 - gap) + " m into the doors (cut at the edges of a wide screen)");
        Check(worst06 > gap, "H5b the game's 0.06 cuts the doors on a wide screen (why the band lowers it)", "deepest corner " + F(worst06) + " m against the doors at " + F(gap));
    }

    // How far ahead of the eye (along the closet's outward axis) the near plane's corners reach, the camera turned by yaw, pitch (+ up).
    static float Reach(float near, float vfov, float aspect, float yaw, float pitch)
    {
        var hv = near * Mathf.Tan(vfov * .5f * Mathf.Deg2Rad);
        var hh = hv * aspect;
        var q = Quaternion.Euler(-pitch, yaw, 0f);
        var best = float.MinValue;
        for (var a = -1; a <= 1; a += 2)
            for (var b = -1; b <= 1; b += 2)
                best = Mathf.Max(best, (q * new Vector3(a * hh, b * hv, near)).z);
        return best;
    }

    // ---------------------------------------------------------------- H6 the layer on a rig
    enum Kind { Closet, Desk, Corner, Undressed }

    // Wraps the layer on the rig to record its own output (before the rig's offsets, kicks and clamp).
    sealed class Recorder : IFrontRoomsHeldLayer
    {
        public IFrontRoomsHeldLayer inner;
        public bool held;
        public Vector3 position;
        public Quaternion rotation = Quaternion.identity;
        public float fov;

        public bool Apply(float dt, float motion, Pose baseEye, bool inShot, ref Vector3 p, ref Quaternion r, ref float f, ref Vector3 clampFrom, ref bool lockLook)
        {
            held = inner.Apply(dt, motion, baseEye, inShot, ref p, ref r, ref f, ref clampFrom, ref lockLook);
            position = p;
            rotation = r;
            fov = f;
            return held;
        }

        public bool ClampIgnores(Collider c) { return inner.ClampIgnores(c); }
        public void Rendered(bool applied, Vector3 at) { inner.Rendered(applied, at); }
        public void Reset() { inner.Reset(); }
    }

    struct Row
    {
        public int frame;
        public FrontRoomsHidePhase phase;
        public Vector3 camPos, basePos, layPos;
        public Quaternion camRot, baseRot, layRot;
        public float camFov, layFov, door, clear;
        public bool lookLocked;
        public FrontRoomsHideCamDebug last;
    }

    // The fake hiding line: FrontRooms3DGame.Hide.cs HideHoldsBody (H:128-165), BeginHide, BeginLeaveHide, SetHidePhase and EndHide,
    // with the door driven as FrontRoomsHideCloset.SetOpen and its Update would (SetOpen(value, 0) at once in edit mode), at the game's
    // own seconds (HideDoorOpenSeconds, HideDoorLeaveSeconds, HideDoorShutSeconds, HideDoorRestSeconds).
    sealed class Sim
    {
        public GameObject bodyGo, camGo, propGo;
        public Camera cam;
        public FrontRoomsCameraRig rig;
        public FrontRoomsHideCamera layer;
        public Recorder rec;
        public FrontRoomsHideSpot spot;
        public FrontRoomsHideCloset closet;
        public ClosetParts parts;
        public BoxCollider box;
        public float dt, E, L;
        public FrontRoomsHidePhase phase;
        public float hideTime, walk, yawFrom, pitchFrom, yawOut, dropFrom, yaw, pitch;
        public Vector3 from;
        public bool found;
        public float gateHoldUntil = -1f;
        public bool gateReleased;
        public bool doorMoving;
        public float doorFrom, doorTo, doorT, doorSeconds;
        // (e): the presses after the rig's Tick (between frames, as the harness films press); the body this much higher at EndHide
        public bool latePress;
        public float endPop;
        // (k): the walk in ends here instead of at the stand feet (the game's HideEntryFeet beside something that stands on them)
        public Vector3 entry;
        public bool entrySet;
        // the game's flinch back in (HideFlinchIn): the share of the way out still to run back, and the seconds left for it
        public float flinch, flinchLeft;
        public int frame = -1, pressInFrame = -1, hiddenFrame = -1, pressOutFrame = -1, noneFrame = -1;
        public readonly List<Row> rows = new List<Row>(4096);
    }

    static Sim current;
    static readonly List<int> beatFrames = new List<int>(256);
    static readonly List<FrontRoomsHideCamBeat> beatNames = new List<FrontRoomsHideCamBeat>(256);

    static void OnBeat(FrontRoomsHideCamBeat b, FrontRoomsHideSpot s)
    {
        if (current == null) return;
        beatFrames.Add(current.frame);
        beatNames.Add(b);
    }

    static Sim MakeSim(Kind kind, float dt, float W, float E, float L, bool bind = true, float pressTurn = 0f, float deskX = -.003f, float deskZ = .75f, bool lesson = false)
    {
        // asked for the game's seconds (a closet's), a desk gets its own
        if (kind == Kind.Desk && E == FrontRooms3DGame.HideEnterSeconds) E = FrontRooms3DGame.HideDeskEnterSeconds;
        if (kind == Kind.Desk && L == FrontRooms3DGame.HideLeaveSeconds) L = FrontRooms3DGame.HideDeskLeaveSeconds;
        var s = new Sim { dt = dt, E = E, L = L };
        var place = new Vector3(4f, 0f, -3f);
        var rot = Quaternion.Euler(0f, 37f, 0f);   // a turned spot: signs and frames are exercised
        switch (kind)
        {
            case Kind.Closet:
                s.closet = FrontRoomsHideCloset.Build(null, new Pose(place, rot));
                s.propGo = s.closet.gameObject;
                s.parts = new ClosetParts(s.closet);
                s.spot = ClosetSpot(s.closet, lesson);
                break;
            case Kind.Corner:
            {
                var outward = rot * Vector3.forward;
                s.spot = new FrontRoomsHideSpot(3, FrontRoomsHideKind.Closet, new GridCoord(0, 0), new GridCoord(0, 0), place + outward * 1.1f, place, outward,
                    FrontRoomsHideSpots.CornerEyeHeight, new Bounds(place, Vector3.one), "test storage corner");
                break;
            }
            default:
                s.propGo = new GameObject(FrontRoomsHideDress.OfficeDeskKit);
                s.propGo.transform.SetPositionAndRotation(place, rot);
                if (kind == Kind.Desk) FrontRoomsHideDress.OpenColliders(s.propGo);
                else
                {
                    // the undressed kit: its one solid box (1.524 x 0.741 x 0.762, pivot at the floor's middle) holds the hidden eye
                    s.box = s.propGo.AddComponent<BoxCollider>();
                    s.box.center = new Vector3(0f, .3705f, 0f);
                    s.box.size = new Vector3(1.524f, .741f, .762f);
                }
                s.spot = DeskSpot(s.propGo.transform, deskX, deskZ);
                break;
        }
        if (s.propGo != null) made.Add(s.propGo);
        s.bodyGo = new GameObject("HC body");
        made.Add(s.bodyGo);
        s.camGo = new GameObject("HC camera");
        made.Add(s.camGo);
        s.cam = s.camGo.AddComponent<Camera>();
        s.cam.fieldOfView = 76f;
        s.cam.nearClipPlane = .06f;
        s.cam.aspect = 16f / 9f;
        // where a walked body rests: the stand feet raised by the skin (FrontRooms3DGame.HideStandFeet), W of walk out along Out
        s.bodyGo.transform.position = StandFeet(s) + s.spot.Out * (W * FrontRoomsHideCamera.GameWalkSpeed);
        s.rig = FrontRoomsCameraRig.Attach(s.bodyGo.transform, s.cam, ModuleUnits.PlayerEye);
        s.rig.ResetLayers();
        s.yaw = Mathf.Atan2(-s.spot.Out.x, -s.spot.Out.z) * Mathf.Rad2Deg + pressTurn;
        s.pitch = s.spot.Kind == FrontRoomsHideKind.Desk ? 5f : 0f;
        s.bodyGo.transform.rotation = Quaternion.Euler(0f, s.yaw, 0f);
        s.rig.SetBase(s.pitch);
        if (bind)
        {
            s.layer = FrontRoomsHideCamera.BindForTools(s.rig);
            if (s.layer == null) throw new Exception("BindForTools gave no layer");
            s.rec = new Recorder { inner = s.layer };
            s.rig.HeldLayer = s.rec;
        }
        var sim = s;
        FrontRoomsHideCamera.StateForTools = () => new FrontRoomsHideCamState { phase = sim.phase, spot = sim.phase == FrontRoomsHidePhase.None ? null : sim.spot };
        Physics.SyncTransforms();
        current = s;
        beatFrames.Clear();
        beatNames.Clear();
        return s;
    }

    // The hiding line's HideStandFeet for the temp body (no CharacterController: the layer's DefaultSkin, the player's 0.03 too).
    static Vector3 StandFeet(Sim s) { return FrontRooms3DGame.HideStandFeet(s.spot, FrontRoomsHideCamera.DefaultSkin); }

    static Vector3 EntryFeet(Sim s) { return s.entrySet ? s.entry : StandFeet(s); }

    static readonly System.Reflection.MethodInfo setWayIn = typeof(FrontRooms3DGame).GetProperty("HideWayInFeet").GetSetMethod(true);

    static void Door(Sim s, float to, float seconds)
    {
        if (s.closet == null) return;
        s.doorFrom = s.closet.Open01;
        s.doorTo = to;
        s.doorT = 0f;
        s.doorSeconds = seconds;
        s.doorMoving = true;
    }

    static void StepDoor(Sim s)
    {
        if (s.closet == null || !s.doorMoving) return;
        s.doorT += s.dt;
        var k = Mathf.Clamp01(s.doorT / s.doorSeconds);
        k = k * k * (3f - 2f * k);
        s.closet.SetOpen(Mathf.Lerp(s.doorFrom, s.doorTo, k), 0f);
        if (s.doorT >= s.doorSeconds) s.doorMoving = false;
    }

    static void SetDrop(Sim s, float drop)
    {
        if (!Mathf.Approximately(s.rig.StanceDrop, drop)) s.rig.StanceDrop = drop;
    }

    // The game's PlaceHideEye on its eye path (FrontRooms3DGame.HideEyeAt, t 0 at the open end's standing eye, 1 hidden): the body straight
    // under the eye, its feet from the open end's height to the spot's by share, the rest as stance drop.
    static void PlaceOnPath(Sim s, Vector3 openFeet, float t, float share, float openDrop)
    {
        var hideEye = s.spot.HidePoint + Vector3.up * s.spot.EyeHeight;
        var eye = FrontRooms3DGame.HideEyeAt(s.spot, openFeet + Vector3.up * (ModuleUnits.PlayerEye - openDrop), hideEye, t);
        var feet = new Vector3(eye.x, Mathf.Lerp(openFeet.y, s.spot.HidePoint.y, share), eye.z);
        s.bodyGo.transform.position = feet;
        SetDrop(s, ModuleUnits.PlayerEye - (eye.y - feet.y));
    }

    static void BeginHide(Sim s)
    {
        s.from = s.bodyGo.transform.position;
        var d = EntryFeet(s) - s.from;
        setWayIn.Invoke(null, new object[] { EntryFeet(s) });
        s.walk = Mathf.Min(.6f, new Vector3(d.x, 0f, d.z).magnitude / FrontRoomsHideCamera.GameWalkSpeed);
        s.yawFrom = s.yaw;
        s.pitchFrom = s.pitch;
        s.yawOut = Mathf.Atan2(s.spot.Out.x, s.spot.Out.z) * Mathf.Rad2Deg;
        s.dropFrom = s.rig.StanceDrop;
        s.phase = FrontRoomsHidePhase.Entering;
        s.hideTime = 0f;
        if (s.gateHoldUntil > 0f && s.closet != null)
        {
            s.closet.SetOpen(.5f, 0f);   // (j) the leaf held half open
            s.doorMoving = false;
        }
        else Door(s, 1f, FrontRooms3DGame.HideDoorOpenSeconds);
        s.pressInFrame = s.frame;
        if (onEntering != null && s.layer != null) onEntering.Invoke(null, new object[] { s.spot });
    }

    static void BeginLeave(Sim s)
    {
        s.phase = FrontRoomsHidePhase.Leaving;
        s.hideTime = 0f;
        Door(s, 1f, FrontRooms3DGame.HideDoorLeaveSeconds);
        s.pressOutFrame = s.frame;
        if (onLeaving != null && s.layer != null) onLeaving.Invoke(null, new object[] { s.spot });
    }

    static void Holds(Sim s)
    {
        if (s.phase == FrontRoomsHidePhase.None) return;
        s.hideTime += s.dt;
        var drop = Mathf.Max(0f, ModuleUnits.PlayerEye - s.spot.EyeHeight);
        switch (s.phase)
        {
            case FrontRoomsHidePhase.Entering:
            {
                if (s.gateHoldUntil > 0f && !s.gateReleased && s.hideTime >= s.gateHoldUntil)
                {
                    s.gateReleased = true;
                    Door(s, 1f, FrontRooms3DGame.HideDoorOpenSeconds);
                }
                var crawl = Mathf.Clamp01((s.hideTime - s.walk) / s.E);
                var w = s.walk > 0f ? Mathf.Clamp01(s.hideTime / s.walk) : 1f;
                var sm = Mathf.SmoothStep(0f, 1f, crawl);
                var stand = EntryFeet(s);
                if (crawl <= 0f)
                {
                    s.bodyGo.transform.position = Vector3.Lerp(s.from, stand, Mathf.SmoothStep(0f, 1f, w));
                    SetDrop(s, s.dropFrom);
                }
                else PlaceOnPath(s, stand, crawl, sm, s.dropFrom);
                var turn = Mathf.SmoothStep(0f, 1f, Mathf.Clamp01(s.hideTime / (s.walk + s.E)));
                s.yaw = Mathf.LerpAngle(s.yawFrom, s.yawOut, turn);
                s.pitch = Mathf.Lerp(s.pitchFrom, FrontRoomsHideCameraKeys.AssumedSettlePitch, turn);
                if (crawl >= 1f)
                {
                    s.phase = FrontRoomsHidePhase.Hidden;
                    s.hideTime = 0f;
                    s.hiddenFrame = s.frame;
                    if (!s.found) Door(s, 0f, FrontRooms3DGame.HideDoorShutSeconds);
                }
                break;
            }
            case FrontRoomsHidePhase.Hidden:
                if (s.flinchLeft > 0f)
                {
                    var share = Mathf.Clamp01(s.dt / s.flinchLeft);
                    s.flinchLeft = Mathf.Max(0f, s.flinchLeft - s.dt);
                    s.flinch = s.flinchLeft > 0f ? Mathf.Lerp(s.flinch, 0f, share) : 0f;
                    PlaceOnPath(s, StandFeet(s), 1f - s.flinch, 1f - Mathf.SmoothStep(0f, 1f, s.flinch), 0f);
                    break;
                }
                s.bodyGo.transform.position = s.spot.HidePoint;
                SetDrop(s, drop);
                break;
            case FrontRoomsHidePhase.Leaving:
            {
                var t = Mathf.Clamp01(s.hideTime / s.L);
                var sm = Mathf.SmoothStep(0f, 1f, t);
                // the way out ends at the stand feet (HideOutFeetNow: HideWayOutFeet is the game's to set; this fake has no chair there)
                PlaceOnPath(s, StandFeet(s), 1f - t, 1f - sm, 0f);
                if (t >= 1f)
                {
                    s.bodyGo.transform.position = StandFeet(s) + Vector3.up * s.endPop;
                    Door(s, FrontRoomsHideCloset.DefaultOpen, FrontRooms3DGame.HideDoorRestSeconds);
                    SetDrop(s, 0f);
                    s.phase = FrontRoomsHidePhase.None;
                    s.hideTime = 0f;
                    s.noneFrame = s.frame;
                }
                break;
            }
        }
    }

    // One frame in the game's order (UpdateMapPlay): the door's Update, HideHoldsBody, the body's yaw and SetBase, a press in
    // UpdateAim (BeginHide / BeginLeaveHide and their events), Physics in step, the rig's Tick. latePress: the press after the Tick
    // (between frames, as the harness films press), so the next frame's HideHoldsBody moves the body before the layer sees the phase.
    static void Step(Sim s, bool pressIn, bool pressOut)
    {
        s.frame++;
        StepDoor(s);
        Holds(s);
        s.bodyGo.transform.rotation = Quaternion.Euler(0f, s.yaw, 0f);
        s.rig.SetBase(s.pitch);
        if (!s.latePress) Press(s, pressIn, pressOut);
        Physics.SyncTransforms();
        s.rig.Tick(s.dt);
        var b = s.rig.BaseEye;
        var t = s.cam.transform;
        var row = new Row
        {
            frame = s.frame,
            phase = s.phase,
            camPos = t.position,
            camRot = t.rotation,
            camFov = s.cam.fieldOfView,
            basePos = b.position,
            baseRot = b.rotation,
            door = s.closet != null ? s.closet.Open01 : -1f,
            clear = s.parts != null ? s.parts.Least(t.position) : float.MaxValue,
            lookLocked = s.rig.LookLocked,
            last = FrontRoomsHideCamera.Last,
        };
        if (s.rec != null)
        {
            row.layPos = s.rec.position;
            row.layRot = s.rec.rotation;
            row.layFov = s.rec.fov;
        }
        s.rows.Add(row);
        if (s.latePress) Press(s, pressIn, pressOut);
    }

    static void Press(Sim s, bool pressIn, bool pressOut)
    {
        if (pressIn && s.phase == FrontRoomsHidePhase.None) BeginHide(s);
        if (pressOut && s.phase == FrontRoomsHidePhase.Hidden) BeginLeave(s);
    }

    // A whole hide: stand, HIDE, in (LEAVE on the first Hidden frame, at rest, or once the layer's In tau reaches leaveTau), out,
    // stand. restSeconds below 0: 0.8 s past the In move's end (a B desk's picture plays on after Hidden; its spring is within 0.05
    // degrees of the base 0.2 s into Rest), at least 1.5 s.
    static void RunHide(Sim s, bool leaveFirst, float restSeconds = -1f, float leaveTau = -1f)
    {
        for (var i = 0; i < 10; i++) Step(s, false, false);
        Step(s, true, false);
        for (var guard = 0; s.phase == FrontRoomsHidePhase.Entering && guard < 4000; guard++) Step(s, false, leaveFirst);
        if (!leaveFirst && leaveTau > 0f)
        {
            for (var guard = 0; guard < 4000; guard++)
            {
                var last = FrontRoomsHideCamera.Last;
                if (last.mode == "Rest" || (last.mode == "In" && last.tau >= leaveTau - 1e-4f)) break;
                Step(s, false, false);
            }
            Step(s, false, true);
        }
        else if (!leaveFirst)
        {
            var rest = Mathf.RoundToInt((restSeconds >= 0f ? restSeconds : RestSeconds(s)) / s.dt);
            for (var i = 0; i < rest; i++) Step(s, false, false);
            Step(s, false, true);
        }
        for (var guard = 0; s.phase != FrontRoomsHidePhase.None && guard < 4000; guard++) Step(s, false, false);
        // a desk's back-out rides the body after EndHide for up to 1.6 s (the rise and the last turn segment): its tail is longer
        var tail = Mathf.RoundToInt((s.spot.Kind == FrontRoomsHideKind.Desk ? 3.5f : 1.5f) / s.dt);
        for (var i = 0; i < tail; i++) Step(s, false, false);
    }

    // Hidden this long reaches the In move's rest with 0.8 s to spare: the table's game length (k to the gate, Max(k, tailScale) past
    // it, k = Max(the floor, the hiding line's E / gate) as the layer reads them) less the fake's E.
    static float RestSeconds(Sim s)
    {
        var tb = s.spot.Kind == FrontRoomsHideKind.Desk ? FrontRoomsHideCameraKeys.DeskIn : FrontRoomsHideCameraKeys.ClosetIn;
        var floor = FrontRoomsHideCamera.MinTimeScaleForTools >= 0f ? FrontRoomsHideCamera.MinTimeScaleForTools : FrontRoomsHideCamera.MinTimeScale;
        var k = Mathf.Max(floor, FrontRooms3DGame.HideEnterSecondsFor(s.spot) / tb.gate);
        var length = tb.gate * k + (tb.End - tb.gate) * Mathf.Max(k, tb.tailScale);
        return Mathf.Max(1.5f, length - s.E + .8f);
    }

    static string Label(Kind kind, float dt, float W, bool research, bool leaveFirst)
    {
        return kind.ToString().ToLowerInvariant() + " dt 1/" + Mathf.RoundToInt(1f / dt) + " W " + F2(W) + (research ? " research" : " today") + (leaveFirst ? " LEAVE first frame" : " LEAVE at rest");
    }

    static bool SameAsBase(Row r, float baseFov, out string why)
    {
        var dp = (r.camPos - r.basePos).magnitude;
        var da = Quaternion.Angle(r.camRot, r.baseRot);
        var df = Mathf.Abs(r.camFov - baseFov);
        why = "frame " + r.frame + ": " + F(dp * 1000f) + " mm, " + F(da) + " deg, FOV " + F(r.camFov);
        return dp < 1e-3f && da < .05f && df < 1e-3f;
    }

    static void H6Layer()
    {
        FrontRoomsHideCamera.Beat += OnBeat;
        var gameE = FrontRooms3DGame.HideEnterSeconds;
        var gameL = FrontRooms3DGame.HideLeaveSeconds;
        var peaksV = 0f;
        var peaksW = 0f;
        var peaksF = 0f;
        // ---- the matrix: (a), (b), (c), (f); the research's seconds: a closet's 1.3 / 0.7, a desk's B 1.4 / 0.85 (its gate the occlusion key)
        foreach (var kind in new[] { Kind.Closet, Kind.Desk })
            foreach (var dt in new[] { 1f / 60f, 1f / 30f })
                foreach (var W in new[] { 0f, .4375f })
                    for (var research = 0; research < 2; research++)
                        for (var first = 0; first < 2; first++)
                        {
                            var gate = kind == Kind.Desk ? FrontRoomsHideCameraKeys.DeskIn.gate : FrontRoomsHideCameraKeys.ClosetIn.gate;
                            var E = research == 1 ? (kind == Kind.Desk ? 1.4f : 1.3f) : gameE;
                            var L = research == 1 ? (kind == Kind.Desk ? .85f : .7f) : gameL;
                            var own = kind == Kind.Desk ? FrontRooms3DGame.HideDeskEnterSeconds : gameE;
                            var expectedLag = gate * Mathf.Max(FrontRoomsHideCamera.MinTimeScale, own / gate) - own;
                            FrontRoomsHideCamera.MinTimeScaleForTools = research == 1 ? 1f : -1f;
                            var s = MakeSim(kind, dt, W, E, L);
                            RunHide(s, first == 1);
                            var label = Label(kind, dt, W, research == 1, first == 1);
                            Matrix(s, label, kind, research == 1, first == 1, gate, expectedLag, ref peaksV, ref peaksW, ref peaksF);
                            FrontRoomsHideCamera.MinTimeScaleForTools = -1f;
                            TearDownSim(s);
                        }
        // the lesson closet: its stand point is in front of the door that opens, so its way in and out is another line
        for (var first = 0; first < 2; first++)
        {
            var gate = FrontRoomsHideCameraKeys.ClosetIn.gate;
            var s = MakeSim(Kind.Closet, 1f / 60f, 0f, gameE, gameL, lesson: true);
            RunHide(s, first == 1);
            Matrix(s, "the lesson " + Label(Kind.Closet, 1f / 60f, 0f, false, first == 1), Kind.Closet, false, first == 1, gate,
                gate * Mathf.Max(FrontRoomsHideCamera.MinTimeScale, gameE / gate) - gameE, ref peaksV, ref peaksW, ref peaksF);
            TearDownSim(s);
        }
        Say("H6 matrix peaks: " + F2(peaksV) + " m/s, " + F2(peaksW) + " deg/s, FOV " + F2(peaksF) + " deg/s");
        H6Tail(gameE, gameL);
        H6FoundGoingIn(gameE, gameL);
        H6Flinch(gameE, gameL);
        H6WayIn(gameE, gameL);
        H6HalfMotion(gameE, gameL);
        H6Cut(gameE, gameL);
        H6Undressed(gameE, gameL);
        H6Contract(gameE, gameL);
        H6Alloc(gameE, gameL);
        H6Gate();
    }

    // (c) the desk's LEAVE in its tail (b_desk_spec.md 8) at B's seconds and today's: in the push (BACK) and late in the second turn
    // segment (TURN-OUT): the back-out's table, no carry over 2 (degrees or cm), no frame over 300 deg/s or 6 m/s from LEAVE on, the
    // camera the base again once settled.
    static void H6Tail(float gameE, float gameL)
    {
        foreach (var dt in new[] { 1f / 60f, 1f / 30f })
            for (var research = 0; research < 2; research++)
                foreach (var at in new[] { 1.70f, 2.62f })
                {
                    FrontRoomsHideCamera.MinTimeScaleForTools = research == 1 ? 1f : -1f;
                    var s = MakeSim(Kind.Desk, dt, 0f, research == 1 ? 1.4f : gameE, research == 1 ? .85f : gameL);
                    RunHide(s, false, -1f, at);
                    FrontRoomsHideCamera.MinTimeScaleForTools = -1f;
                    var table = "";
                    var carry = 0f;
                    var turn = 0f;
                    var speed = 0f;
                    var tauAt = -1f;
                    for (var i = 1; i < s.rows.Count; i++)
                    {
                        var a = s.rows[i - 1];
                        var b = s.rows[i];
                        if (b.frame == s.pressOutFrame) tauAt = a.last.tau;
                        if (b.frame < s.pressOutFrame) continue;
                        if (b.frame == s.pressOutFrame) table = b.last.table;
                        carry = Mathf.Max(carry, b.last.carry);
                        turn = Mathf.Max(turn, Quaternion.Angle(a.camRot, b.camRot) / s.dt);
                        speed = Mathf.Max(speed, (b.camPos - a.camPos).magnitude / s.dt);
                    }
                    var want = at < 2f ? "desk_back" : "desk_turnout";
                    var endOk = true;
                    string why;
                    for (var i = s.rows.Count - 10; i < s.rows.Count; i++) endOk &= SameAsBase(s.rows[i], s.rig.BaseFov, out why);
                    Check(table == want && carry < 2f && turn <= 300f && speed <= 6f && endOk, "H6c desk dt 1/" + Mathf.RoundToInt(1f / dt) + (research == 1 ? " B" : " today")
                        + ": LEAVE in the tail at tau " + F2(at) + " (" + want + ")", "table " + table + " (LEAVE at tau " + F(tauAt) + "), carry " + F(carry) + ", " + F2(turn) + " deg/s, "
                        + F2(speed) + " m/s, the base at the end " + endOk);
                    TearDownSim(s);
                }
    }

    static void TearDownSim(Sim s)
    {
        FrontRoomsHideCamera.UnbindForTools();
        if (s.propGo != null) UnityEngine.Object.DestroyImmediate(s.propGo);
        if (s.bodyGo != null) UnityEngine.Object.DestroyImmediate(s.bodyGo);
        if (s.camGo != null) UnityEngine.Object.DestroyImmediate(s.camGo);
        current = null;
    }

    static int FirstFrame(Sim s, Func<Row, bool> when, int from)
    {
        foreach (var r in s.rows) if (r.frame >= from && when(r)) return r.frame;
        return -1;
    }

    static void Matrix(Sim s, string label, Kind kind, bool research, bool leaveFirst, float gateKey, float expectedLag, ref float peaksV, ref float peaksW, ref float peaksF)
    {
        var baseFov = s.rig.BaseFov;
        // (a) the base before the press, on the press frame and over the last 30 frames
        var ok = true;
        var why = "";
        foreach (var r in s.rows)
        {
            if (r.frame > s.pressInFrame && r.frame < s.rows[s.rows.Count - 1].frame - 29) continue;
            string w;
            if (!SameAsBase(r, baseFov, out w) && ok) { ok = false; why = w; }
        }
        Check(ok && s.pressInFrame > 0 && s.noneFrame > 0, "H6a " + label + ": the base before, on the press frame and after", ok ? "pressed f" + s.pressInFrame + ", out f" + s.noneFrame : why);
        if (!leaveFirst)
        {
            // at rest: the base's pose and the rest FOV (the last 10 frames before LEAVE)
            var restFov = kind == Kind.Desk ? 72f : 71f;
            var rok = true;
            var rwhy = "";
            foreach (var r in s.rows)
            {
                if (r.frame < s.pressOutFrame - 10 || r.frame >= s.pressOutFrame) continue;
                var dp = (r.camPos - r.basePos).magnitude;
                var da = Quaternion.Angle(r.camRot, r.baseRot);
                if ((dp >= 1e-3f || da >= .05f || Mathf.Abs(r.camFov - restFov) > .05f || r.last.mode != "Rest") && rok)
                {
                    rok = false;
                    rwhy = "frame " + r.frame + " (" + r.last.mode + "): " + F(dp * 1000f) + " mm, " + F(da) + " deg, FOV " + F(r.camFov);
                }
            }
            Check(rok, "H6a " + label + ": at rest the base's pose, FOV " + restFov, rok ? "ok" : rwhy);
            // (b) the gate key (a closet's 1.30, a desk's occlusion 1.40) against the Hidden frame, and the turn to the player's own look
            var gate = FirstFrame(s, r => (r.last.mode == "In" || r.last.mode == "Rest") && r.last.tau >= gateKey - 1e-4f, s.pressInFrame);
            var diff = gate - s.hiddenFrame;
            var timed = research ? Mathf.Abs(diff) <= 1 : Mathf.Abs(diff * s.dt - expectedLag) <= s.dt + 1e-4f;
            Check(gate > 0 && timed, "H6b " + label + ": the " + F2(gateKey) + " key " + (research ? "on the Hidden frame" : "lags " + F(expectedLag) + " s"),
                "Hidden f" + s.hiddenFrame + ", the key f" + gate + " (" + diff + " frames, " + F(diff * s.dt) + " s)");
            var switchCarry = -1f;
            foreach (var r in s.rows) if (r.frame == s.hiddenFrame) switchCarry = r.last.carry;
            Check(switchCarry >= 0f && switchCarry < .05f, "H6b " + label + ": ABS to REL", "the carry at the Hidden frame " + F(switchCarry) + " (deg, or cm)");
            if (kind == Kind.Closet)
            {
                // (f) the latch within a frame of the leaf shutting
                var shut = FirstFrame(s, r => r.door >= 0f && r.door <= .001f, s.hiddenFrame);
                var latch = -1;
                for (var i = 0; i < beatNames.Count; i++) if (beatNames[i] == FrontRoomsHideCamBeat.Latch) { latch = beatFrames[i]; break; }
                Check(shut > 0 && latch > 0 && Mathf.Abs(latch - shut) <= 1, "H6f " + label + ": the latch", "the leaf shut f" + shut + ", Latch f" + latch);
            }
        }
        // (m) the closet: the camera off every part of it on every frame, its door as it stands on it
        if (kind == Kind.Closet) OffTheCloset(s, "H6m " + label);
        // (c) no step too big
        var v = 0f;
        var w2 = 0f;
        var f = 0f;
        var at = "";
        for (var i = 1; i < s.rows.Count; i++)
        {
            var a = s.rows[i - 1];
            var b = s.rows[i];
            var sp = (b.camPos - a.camPos).magnitude / s.dt;
            var tr = Quaternion.Angle(a.camRot, b.camRot) / s.dt;
            var fr = Mathf.Abs(b.camFov - a.camFov) / s.dt;
            if (sp > v || tr > w2 || fr > f) at = "f" + b.frame + " " + b.phase + " " + b.last.mode;
            v = Mathf.Max(v, sp);
            w2 = Mathf.Max(w2, tr);
            f = Mathf.Max(f, fr);
        }
        peaksV = Mathf.Max(peaksV, v);
        peaksW = Mathf.Max(peaksW, w2);
        peaksF = Mathf.Max(peaksF, f);
        Check(v <= 6f && w2 <= 700f && f <= 30f, "H6c " + label + ": no step too big", F2(v) + " m/s, " + F2(w2) + " deg/s, FOV " + F2(f) + " deg/s (last peak at " + at + ")");
    }

    // The least distance from the camera to the closet over a run's frames, the doors whole: 0.1 m or more (the rig's clamp sphere, over
    // the near rectangle's 0.0916 m reach at 32:9 and 0.03 m); HideBack less a door's thickness expected at rest, 0.15 m or more when
    // LEAVE comes before it.
    static void OffTheCloset(Sim s, string name)
    {
        var least = float.MaxValue;
        var at = "";
        foreach (var r in s.rows)
        {
            if (r.clear >= least) continue;
            least = r.clear;
            at = "f" + r.frame + " " + r.phase + " " + r.last.mode + " tau " + F(r.last.tau) + ", the door at " + F(r.door);
        }
        Check(least >= .1f, name + ": the camera off every part of the closet on every frame", F(least) + " m at " + at);
    }

    // (f) found going in: the door stays open, nothing latches.
    static void H6FoundGoingIn(float E, float L)
    {
        var s = MakeSim(Kind.Closet, 1f / 60f, 0f, E, L);
        s.found = true;
        RunHide(s, false);
        var latches = 0;
        for (var i = 0; i < beatNames.Count; i++) if (beatNames[i] == FrontRoomsHideCamBeat.Latch) latches++;
        Check(latches == 0, "H6f found going in: the door left open, no latch", latches + " latches");
        OffTheCloset(s, "H6m found going in");
        TearDownSim(s);
    }

    // (i) back in from a way out under way (the flinch): the body put back at the hidden feet at once (the hiding line takes up to
    // 0.45 s: this is the harsher case), the picture there within 0.8 s, no step over the carry's speeds; at motion 0 it never moves.
    static void H6Flinch(float E, float L)
    {
        foreach (var kind in new[] { Kind.Desk, Kind.Closet })
            foreach (var motion in new[] { 100, 0 })
            foreach (var share in new[] { .6f, .9f })
            foreach (var early in new[] { false, true })
            {
                // early: LEAVE on the first Hidden frame, the picture still kneeling before the desk (review 12-20: its flinch went through the
                // desk's front edge at 17.6 m/s)
                if (early && kind != Kind.Desk) continue;
                SetMotion(motion);
                var s = MakeSim(kind, 1f / 60f, 0f, E, L);
                for (var i = 0; i < 10; i++) Step(s, false, false);
                Step(s, true, false);
                for (var guard = 0; s.phase == FrontRoomsHidePhase.Entering && guard < 4000; guard++) Step(s, false, false);
                var rest = early ? 0 : Mathf.RoundToInt(RestSeconds(s) / s.dt);
                for (var i = 0; i < rest; i++) Step(s, false, false);
                Step(s, false, true);
                var part = Mathf.RoundToInt(L * share / s.dt);
                for (var i = 0; i < part; i++) Step(s, false, false);
                s.flinch = Mathf.Clamp01(s.hideTime / L);
                s.flinchLeft = Mathf.Max(.05f, FrontRooms3DGame.HideFlinchSeconds * s.flinch);
                s.phase = FrontRoomsHidePhase.Hidden;
                s.hideTime = 0f;
                var at = s.rows.Count;
                for (var i = 0; i < (early ? 300 : 60); i++) Step(s, false, false);
                RestoreMotion();
                var speed = 0f;
                var turn = 0f;
                var there = -1;
                var low = 9f;
                for (var i = at; i < s.rows.Count; i++)
                {
                    var a = s.rows[i - 1];
                    var b = s.rows[i];
                    low = Mathf.Min(low, b.camPos.y - s.spot.HidePoint.y);
                    speed = Mathf.Max(speed, (b.camPos - a.camPos).magnitude / s.dt);
                    turn = Mathf.Max(turn, Quaternion.Angle(a.camRot, b.camRot) / s.dt);
                    if ((b.camPos - b.basePos).magnitude < 1e-3f) { if (there < 0) there = i - at; }
                    else there = -1;
                }
                // never lower than 5 cm under the hidden eye (it dived to the carpet under a desk: review 12-19)
                var ok = there >= 0 && there <= (early ? 260 : 48) && turn <= 700f && low >= s.spot.EyeHeight - .05f && (motion > 0 ? speed <= 6.5f : speed <= .05f || there <= 30);
                Check(ok, "H6i " + kind.ToString().ToLowerInvariant() + " motion " + motion + ": back in from " + F2(share) + " of a way out" + (early ? ", LEAVE on the first hidden frame" : ""), "the picture at the hidden eye after " + there + " frames, "
                    + F2(speed) + " m/s, " + F2(turn) + " deg/s at most, never under " + F2(low) + " m, mode " + FrontRoomsHideCamera.Last.mode);
                if (kind == Kind.Closet) OffTheCloset(s, "H6m back in from " + F2(share) + " of a way out, motion " + motion);
                TearDownSim(s);
            }
    }

    // (k) 12-19 23:3x: a walk in that ends beside the stand point (something stands on it), and a task chair pushed aside by hand that still
    // rolls through the path at the press: the table path all the same, the picture never near the chair; the same chair at rest there:
    // the dip and the cut.
    static void H6WayIn(float E, float L)
    {
        foreach (var what in new[] { "beside the stand point", "a chair rolling off", "a chair at rest" })
        {
            var s = MakeSim(Kind.Desk, 1f / 60f, .3f, E, L);
            var across = Vector3.Cross(Vector3.up, s.spot.Out);
            FrontRoomsCasterChair chair = null;
            BoxCollider box = null;
            if (what == "beside the stand point")
            {
                s.entry = StandFeet(s) + across * .4f;
                s.entrySet = true;
            }
            else
            {
                var go = new GameObject("Kit_TaskChair (test)");
                made.Add(go);
                box = go.AddComponent<BoxCollider>();
                box.center = new Vector3(-.003f, .467f, -.030f);
                box.size = new Vector3(.617f, .933f, .654f);
                go.transform.SetPositionAndRotation(s.spot.HidePoint + s.spot.Out * .65f, Quaternion.LookRotation(-s.spot.Out, Vector3.up));
                chair = go.AddComponent<FrontRoomsCasterChair>();
            }
            Physics.SyncTransforms();
            for (var i = 0; i < 10; i++) Step(s, false, false);
            if (what == "a chair rolling off") chair.Shove(across * 2f, 60f, FrontRoomsChairPush.Hand, chair.transform.position + Vector3.up * .8f);
            var expect = Mathf.Min(.6f, new Vector3(EntryFeet(s).x - s.bodyGo.transform.position.x, 0f, EntryFeet(s).z - s.bodyGo.transform.position.z).magnitude / FrontRoomsHideCamera.GameWalkSpeed);
            Step(s, true, false);
            var press = s.rows.Count;
            var last = FrontRoomsHideCamera.Last;
            var near = 9f;
            for (var guard = 0; s.phase == FrontRoomsHidePhase.Entering && guard < 4000; guard++)
            {
                Step(s, false, false);
                if (chair == null) continue;
                chair.Step(s.dt);
                Physics.SyncTransforms();
                var eye = s.rows[s.rows.Count - 1].camPos;
                near = Mathf.Min(near, (box.ClosestPoint(eye) - eye).magnitude);
            }
            var rest = Mathf.RoundToInt(RestSeconds(s) / s.dt);
            for (var i = 0; i < rest; i++) Step(s, false, false);
            var speed = 0f;
            for (var i = press; i < s.rows.Count; i++) speed = Mathf.Max(speed, (s.rows[i].camPos - s.rows[i - 1].camPos).magnitude / s.dt);
            var end = s.rows[s.rows.Count - 1];
            var there = (end.camPos - end.basePos).magnitude;
            var cut = what == "a chair at rest";
            Check(last.fellBack == cut && Mathf.Abs(last.walk - expect) < 1e-4f && there < .002f && (cut || speed <= 6f) && near >= .0966f,
                "H6k way in: " + what, last.table + ", W " + F(last.walk) + " (" + F(expect) + "), " + F2(speed) + " m/s at most, at rest " + F(there * 1000f) + " mm from the hidden eye"
                + (chair != null ? ", the chair at least " + F(near) + " m from the picture" : ""));
            setWayIn.Invoke(null, new object[] { Vector3.zero });
            TearDownSim(s);
        }
    }

    // (d) motion 0.5: the same path, yaw and pitch; roll and FOV offsets half (the desk also with LEAVE in its tail: the back-out).
    static void H6HalfMotion(float E, float L)
    {
        var kinds = new[] { Kind.Closet, Kind.Desk, Kind.Desk };
        var leaves = new[] { -1f, -1f, 1.70f };   // the desk again with LEAVE in the push (BACK)
        for (var c = 0; c < kinds.Length; c++)
            foreach (var dt in new[] { 1f / 60f, 1f / 30f })
            {
                var kind = kinds[c];
                var leaveTau = leaves[c];
                SetMotion(100);
                var a = MakeSim(kind, dt, 0f, E, L);
                RunHide(a, false, -1f, leaveTau);
                var rowsA = new List<Row>(a.rows);
                TearDownSim(a);
                SetMotion(50);
                var b = MakeSim(kind, dt, 0f, E, L);
                RunHide(b, false, -1f, leaveTau);
                var rowsB = new List<Row>(b.rows);
                TearDownSim(b);
                RestoreMotion();
                var dp = 0f;
                var dyaw = 0f;
                var dpitch = 0f;
                var rollLo = float.MaxValue;
                var rollHi = float.MinValue;
                var fovLo = float.MaxValue;
                var fovHi = float.MinValue;
                var n = Mathf.Min(rowsA.Count, rowsB.Count);
                for (var i = 0; i < n; i++)
                {
                    var x = rowsA[i];
                    var y = rowsB[i];
                    dp = Mathf.Max(dp, (x.layPos - y.layPos).magnitude);
                    var fx = x.layRot * Vector3.forward;
                    var fy = y.layRot * Vector3.forward;
                    dyaw = Mathf.Max(dyaw, Mathf.Abs(Mathf.DeltaAngle(Mathf.Atan2(fx.x, fx.z) * Mathf.Rad2Deg, Mathf.Atan2(fy.x, fy.z) * Mathf.Rad2Deg)));
                    dpitch = Mathf.Max(dpitch, Mathf.Abs(Mathf.Asin(Mathf.Clamp(fx.y, -1f, 1f)) - Mathf.Asin(Mathf.Clamp(fy.y, -1f, 1f))) * Mathf.Rad2Deg);
                    var rx = (x.layRot * Vector3.right).y;
                    var ry = (y.layRot * Vector3.right).y;
                    if (Mathf.Abs(rx) > Mathf.Sin(.5f * Mathf.Deg2Rad)) { rollLo = Mathf.Min(rollLo, ry / rx); rollHi = Mathf.Max(rollHi, ry / rx); }
                    if (Mathf.Abs(x.layFov - 76f) > .5f) { fovLo = Mathf.Min(fovLo, (y.layFov - 76f) / (x.layFov - 76f)); fovHi = Mathf.Max(fovHi, (y.layFov - 76f) / (x.layFov - 76f)); }
                }
                var halves = rollLo >= .49f && rollHi <= .51f && fovLo >= .49f && fovHi <= .51f;
                Check(rowsA.Count == rowsB.Count && dp < 1e-3f && dyaw < .05f && dpitch < .05f && halves, "H6d " + kind.ToString().ToLowerInvariant() + " dt 1/" + Mathf.RoundToInt(1f / dt) + (leaveTau > 0f ? " LEAVE in the tail" : "") + ": motion 0.5",
                    "position " + F(dp * 1000f) + " mm, yaw " + F(dyaw) + ", pitch " + F(dpitch) + " deg; roll " + F(rollLo) + ".." + F(rollHi) + ", FOV " + F(fovLo) + ".." + F(fovHi)
                    + " of motion 1 (" + rowsA.Count + "/" + rowsB.Count + " frames)");
            }
    }

    // (e) motion 0: one cut in each move, at full black; the base's FOV; the look never held; no carry on any frame. Pressed in
    // UpdateAim's place, then between frames (the harness films: the body has moved when the layer first sees the phase) with the
    // body 3 cm higher at EndHide (a built closet in the game): there the base's own step on the EndHide frame (the camera BaseEye on
    // it while BaseEye itself stepped; today's camera steps there too) is listed, not counted.
    static void H6Cut(float E, float L)
    {
        var kinds = new[] { Kind.Closet, Kind.Desk, Kind.Corner, Kind.Desk };
        var leaves = new[] { -1f, -1f, -1f, 1.70f };   // the desk again with LEAVE in its tail: at motion 0 the Out is the cut, no back-out
        for (var c = 0; c < kinds.Length; c++)
            foreach (var dt in new[] { 1f / 60f, 1f / 30f })
                for (var late = 0; late < 2; late++)
                {
                    var kind = kinds[c];
                    SetMotion(0);
                    var s = MakeSim(kind, dt, .4375f, E, L);
                    s.latePress = late == 1;
                    s.endPop = late == 1 ? .03f : 0f;
                    RunHide(s, false, -1f, leaves[c]);
                    RestoreMotion();
                    var movesIn = 0;
                    var movesOut = 0;
                    var other = 0;
                    var baseSteps = 0;
                    var dipsOk = true;
                    var fovOk = true;
                    var locked = false;
                    var carry = 0f;
                    var detail = new StringBuilder();
                    for (var i = 1; i < s.rows.Count; i++)
                    {
                        var a = s.rows[i - 1];
                        var b = s.rows[i];
                        fovOk &= Mathf.Abs(b.camFov - s.rig.BaseFov) < 1e-3f;
                        locked |= b.lookLocked;
                        carry = Mathf.Max(carry, b.last.carry);
                        if ((b.camPos - a.camPos).magnitude <= 1e-3f && Quaternion.Angle(a.camRot, b.camRot) <= .05f) continue;
                        if (b.frame == s.noneFrame && (b.camPos - b.basePos).magnitude <= 1e-3f && (b.basePos - a.basePos).magnitude > 1e-3f
                            && (b.camPos - a.camPos).magnitude <= (b.basePos - a.basePos).magnitude + 1e-3f)
                        {
                            baseSteps++;
                            detail.Append(" f" + b.frame + " EndHide, the base's own step " + F2((b.camPos - a.camPos).magnitude * 100f) + " cm;");
                            continue;
                        }
                        if (b.frame >= s.pressInFrame && b.frame <= s.hiddenFrame) movesIn++;
                        else if (b.frame >= s.pressOutFrame && b.frame <= s.noneFrame) movesOut++;
                        else other++;
                        dipsOk &= Mathf.Abs(b.last.dip - 1f) < 1e-4f;
                        detail.Append(" f" + b.frame + " " + b.phase + " dip " + F2(b.last.dip) + ";");
                    }
                    Check(movesIn == 1 && movesOut == 1 && other == 0 && baseSteps <= late && dipsOk && fovOk && !locked && carry == 0f,
                        "H6e " + kind.ToString().ToLowerInvariant() + " dt 1/" + Mathf.RoundToInt(1f / dt) + (leaves[c] > 0f ? " LEAVE in the tail" : "")
                        + (late == 1 ? " pressed between frames, 3 cm at EndHide" : "")
                        + ": motion 0, the cut", "moves in " + movesIn + ", out " + movesOut + ", elsewhere " + other + ";" + detail + " FOV the base's " + fovOk
                        + ", look held " + locked + ", carry " + F(carry));
                    TearDownSim(s);
                }
    }

    // (g) an undressed desk (the kit's box holds the hidden eye: in the clamp's ignore set, its knee not probed, since a bin drawn there
    // has no collider) and a dressed desk with the station's chair in front of its knee (every candidate blocked): the dip and the cut in
    // and out at camera motion 1 too, one picture change a move at full black, the base at rest; never the base's slide through the top.
    static void H6Undressed(float E, float L)
    {
        foreach (var dt in new[] { 1f / 60f, 1f / 30f })
            for (var c = 0; c < 2; c++)
            {
                var s = MakeSim(c == 0 ? Kind.Undressed : Kind.Desk, dt, 0f, E, L);
                BoxCollider chair = null;
                if (c == 1)
                {
                    chair = DeskBox(s.propGo.transform, new Vector3(.2f, 0f, .381f + .55f), new Vector3(.624f, .954f, .656f), Quaternion.Euler(0f, 180f, 0f),
                        new Vector3(0f, .477f, -.029f), "HC station chair");
                    Physics.SyncTransforms();
                }
                for (var i = 0; i < 10; i++) Step(s, false, false);
                Step(s, true, false);
                for (var i = 0; i < 5; i++) Step(s, false, false);
                var ignored = c == 1 || s.rec.ClampIgnores(s.box);
                RunRest(s);
                var inTable = "";
                var outTable = "";
                var movesIn = 0;
                var movesOut = 0;
                var dipsOk = true;
                var restOk = true;
                for (var i = 1; i < s.rows.Count; i++)
                {
                    var x = s.rows[i - 1];
                    var y = s.rows[i];
                    if (y.frame == s.pressInFrame + 2) inTable = y.last.table;
                    if (y.frame == s.pressOutFrame + 2) outTable = y.last.table;
                    if (y.frame >= s.pressOutFrame - 10 && y.frame < s.pressOutFrame)
                        restOk &= (y.camPos - y.basePos).magnitude < 1e-3f && Quaternion.Angle(y.camRot, y.baseRot) < .05f;
                    if ((y.camPos - x.camPos).magnitude <= 1e-3f && Quaternion.Angle(x.camRot, y.camRot) <= .05f) continue;
                    if (y.frame > s.pressInFrame && y.frame <= s.hiddenFrame) { movesIn++; dipsOk &= Mathf.Abs(y.last.dip - 1f) < 1e-4f; }
                    else if (y.frame > s.pressOutFrame && y.frame < s.noneFrame) { movesOut++; dipsOk &= Mathf.Abs(y.last.dip - 1f) < 1e-4f; }
                }
                if (chair != null) UnityEngine.Object.DestroyImmediate(chair.gameObject);
                TearDownSim(s);
                Check(ignored && restOk && inTable.EndsWith("+cut", StringComparison.Ordinal) && outTable.EndsWith("+cut", StringComparison.Ordinal) && movesIn == 1 && movesOut == 1 && dipsOk,
                    "H6g " + (c == 0 ? "undressed desk" : "dressed desk, the station's chair in front of its knee") + " dt 1/" + Mathf.RoundToInt(1f / dt) + ": the dip and the cut",
                    "in " + inTable + " (" + movesIn + " picture changes), out " + outTable + " (" + movesOut + "), at full black " + dipsOk + (c == 0 ? ", the box ignored " + ignored : "")
                    + ", the rest pose the base's " + restOk);
            }
    }

    // The rest of RunHide after the press: in, rest, out, stand.
    static void RunRest(Sim s)
    {
        for (var guard = 0; s.phase == FrontRoomsHidePhase.Entering && guard < 4000; guard++) Step(s, false, false);
        var rest = Mathf.RoundToInt(RestSeconds(s) / s.dt);
        for (var i = 0; i < rest; i++) Step(s, false, false);
        Step(s, false, true);
        for (var guard = 0; s.phase != FrontRoomsHidePhase.None && guard < 4000; guard++) Step(s, false, false);
        var tail = Mathf.RoundToInt(1.5f / s.dt);
        for (var i = 0; i < tail; i++) Step(s, false, false);
    }

    // (h) the rig's contract: no layer and Enabled false are today's camera; ResetLayers resets the layer; a clamp outside Tick sees no
    // held ignores.
    static void H6Contract(float E, float L)
    {
        var s = MakeSim(Kind.Closet, 1f / 60f, .4375f, E, L, false);
        RunHide(s, false);
        var ok = true;
        var why = "";
        foreach (var r in s.rows) { string w; if (!SameAsBase(r, s.rig.BaseFov, out w) && ok) { ok = false; why = w; } }
        Check(ok, "H6h HeldLayer null: the camera is BaseEye every frame", ok ? s.rows.Count + " frames" : why);
        TearDownSim(s);
        s = MakeSim(Kind.Closet, 1f / 60f, .4375f, E, L);
        FrontRoomsHideCamera.Enabled = false;
        RunHide(s, false);
        FrontRoomsHideCamera.Enabled = true;
        ok = true;
        foreach (var r in s.rows) { string w; if (!SameAsBase(r, s.rig.BaseFov, out w) && ok) { ok = false; why = w; } }
        Check(ok, "H6h Enabled false: the camera is BaseEye every frame", ok ? s.rows.Count + " frames" : why);
        TearDownSim(s);
        // ResetLayers mid-move
        s = MakeSim(Kind.Closet, 1f / 60f, 0f, E, L);
        for (var i = 0; i < 10; i++) Step(s, false, false);
        Step(s, true, false);
        for (var i = 0; i < 15; i++) Step(s, false, false);
        var before = FrontRoomsHideCamera.Last.mode;
        s.rig.ResetLayers();
        var after = FrontRoomsHideCamera.Last;
        Check(before == "In" && after.mode == null && FrontRoomsHideCamera.Inside01 == 0f, "H6h ResetLayers resets the layer", "mode " + before + " -> " + (after.mode ?? "default"));
        TearDownSim(s);
        // a clamp after Tick: the undressed box is the layer's to pass by only inside Tick
        s = MakeSim(Kind.Undressed, 1f / 60f, 0f, E, L);
        for (var i = 0; i < 10; i++) Step(s, false, false);
        Step(s, true, false);
        for (var i = 0; i < 5; i++) Step(s, false, false);
        var hideWorld = s.spot.HidePoint + Vector3.up * s.spot.EyeHeight;
        var fromOut = hideWorld + s.spot.Out * 1.2f;
        var clamped = s.rig.ClampToWorld(fromOut, hideWorld);
        var reach = (clamped - fromOut).magnitude;
        Check(s.rec.ClampIgnores(s.box) && reach < 1.2f - .05f, "H6h a ClampToWorld after Tick sees no held ignores", "the box held the sweep at " + F(reach) + " of 1.2 m");
        TearDownSim(s);
    }

    // (i) no allocation: a second hide (the first warms the rig's lists), every frame but those that log (a press, a phase or mode
    // change), at least 120 frames: a closet, and a desk whose LEAVE comes in its tail (the back-out is built on the press frame).
    static void H6Alloc(float E, float L)
    {
        foreach (var kind in new[] { Kind.Closet, Kind.Desk })
        {
            var s = MakeSim(kind, 1f / 60f, .4375f, E, L);
            RunHide(s, false);
            s.bodyGo.transform.position = StandFeet(s) + s.spot.Out * (.4375f * FrontRoomsHideCamera.GameWalkSpeed);
            s.yaw = Mathf.Atan2(-s.spot.Out.x, -s.spot.Out.z) * Mathf.Rad2Deg;
            s.pitch = kind == Kind.Desk ? 5f : 0f;
            for (var i = 0; i < 10; i++) Step(s, false, false);
            long total = 0;
            var counted = 0;
            var measurable = true;
            var tableOut = "";
            try
            {
                for (var stage = 0; stage < 4; stage++)
                {
                    var frames = stage == 0 ? 1 : stage == 1 ? 200 : stage == 2 ? 1 : 200;
                    for (var i = 0; i < frames; i++)
                    {
                        var pressIn = stage == 0;
                        var pressOut = stage == 2;
                        var phase0 = s.phase;
                        var mode0 = FrontRoomsHideCamera.Last.mode;
                        var a = GC.GetAllocatedBytesForCurrentThread();
                        Step(s, pressIn, pressOut);
                        var b = GC.GetAllocatedBytesForCurrentThread();
                        if (pressOut) tableOut = FrontRoomsHideCamera.Last.table;
                        if (pressIn || pressOut || s.phase != phase0 || !ReferenceEquals(mode0, FrontRoomsHideCamera.Last.mode)) continue;
                        total += b - a;
                        counted++;
                    }
                }
            }
            catch (NotImplementedException)
            {
                measurable = false;
            }
            var name = "H6i no allocation over the frames of a move (" + kind.ToString().ToLowerInvariant() + ")";
            if (!measurable) Check(true, name + " (not measurable here)", "GC.GetAllocatedBytesForCurrentThread is not implemented");
            else Check(total == 0 && counted >= 120, name, total + " B over " + counted + " frames (" + s.rows.Count + " rows; out " + tableOut + ")");
            TearDownSim(s);
        }
    }

    // (j) the door gate: the leaf held half open until 0.5 s holds tau at 0.35, then lets it go; the gate key comes later by the hold.
    static void H6Gate()
    {
        foreach (var dt in new[] { 1f / 60f, 1f / 30f })
        {
            FrontRoomsHideCamera.MinTimeScaleForTools = 1f;
            var a = MakeSim(Kind.Closet, dt, 0f, 1.3f, .7f);
            RunHide(a, false);
            var g0 = FirstFrame(a, r => (r.last.mode == "In" || r.last.mode == "Rest") && r.last.tau >= 1.3f - 1e-4f, a.pressInFrame) - a.pressInFrame;
            TearDownSim(a);
            var b = MakeSim(Kind.Closet, dt, 0f, 1.3f, .7f);
            b.gateHoldUntil = .5f;
            RunHide(b, false);
            var g1 = FirstFrame(b, r => (r.last.mode == "In" || r.last.mode == "Rest") && r.last.tau >= 1.3f - 1e-4f, b.pressInFrame) - b.pressInFrame;
            var held = 0;
            var heldAtGate = true;
            var resumed = false;
            foreach (var r in b.rows)
            {
                if (r.last.gateHeld) { held++; heldAtGate &= Mathf.Abs(r.last.tau - .35f) < 1e-4f; }
                else if (held > 0 && r.last.tau > .35f + 1e-4f) resumed = true;
            }
            TearDownSim(b);
            FrontRoomsHideCamera.MinTimeScaleForTools = -1f;
            var grew = (g1 - g0) * dt;
            Check(held > 0 && heldAtGate && resumed && Mathf.Abs(grew - held * dt) <= dt + 1e-4f, "H6j the door gate dt 1/" + Mathf.RoundToInt(1f / dt),
                "held " + held + " frames (" + F(held * dt) + " s) at tau 0.35 " + heldAtGate + ", resumed " + resumed + "; the gate key " + F(grew) + " s later");
        }
    }
}
