using System.Collections.Generic;
using System.Globalization;
using System.Linq;
using FrontRooms.Map;
using UnityEngine;

/// <summary>
/// Hiding (interaction design, the hide side session, 2026-12-17): where the hide spots are (FrontRoomsHideSpots) and the Relay's
/// side (FrontRoomsMapHunter.Hide.cs): a hidden player is never seen or touched, an entry it hears or sees is checked and a player
/// found there is caught, an unheard and unseen entry is safe, an empty check ends, and a lost chase now and then checks the spot
/// nearest where it lost the player. Brief rows, run once with the map interaction tests.
/// </summary>
public static partial class FrontRoomsMapInteractionTests
{
    /// <summary>
    /// The hiding rows alone, a brief check (fr test clone FrontRoomsMapInteractionTests --method RunHideBatch): the same rows the whole
    /// suite runs. Writes Verification/map-interaction-hide.json; throws on a failure, as RunBatch does.
    /// </summary>
    public static void RunHideBatch()
    {
        report = new Report();
        var roots = new List<GameObject>();
        var profiles = new List<FrontRoomsLevelProfile>();
        var ambientMode = RenderSettings.ambientMode;
        var sky = RenderSettings.ambientSkyColor;
        var equator = RenderSettings.ambientEquatorColor;
        var ground = RenderSettings.ambientGroundColor;
        var fog = RenderSettings.fog;
        var skybox = RenderSettings.skybox;
        try
        {
            HideRows(roots, profiles);
        }
        catch (System.Exception e)
        {
            Check(false, "exception: " + e.GetType().Name + " " + e.Message + "\n" + e.StackTrace);
        }
        finally
        {
            foreach (var r in roots)
            {
                if (r == null) continue;
                var w = r.GetComponent<FrontRoomsMapWorld>();
                if (w != null) w.Release();
                UnityEngine.Object.DestroyImmediate(r);
            }
            foreach (var p in profiles) if (p != null) UnityEngine.Object.DestroyImmediate(p);
            RenderSettings.ambientMode = ambientMode;
            RenderSettings.ambientSkyColor = sky;
            RenderSettings.ambientEquatorColor = equator;
            RenderSettings.ambientGroundColor = ground;
            RenderSettings.fog = fog;
            RenderSettings.skybox = skybox;
        }
        var pass = report.failed == 0 && report.passed > 0;
        report.verdict = (pass ? "PASS" : "FAIL") + ": " + report.passed + " passed, " + report.failed + " failed";
        var path = System.IO.Path.Combine(System.IO.Directory.GetParent(Application.dataPath).FullName, "Verification", "map-interaction-hide.json");
        System.IO.Directory.CreateDirectory(System.IO.Path.GetDirectoryName(path));
        System.IO.File.WriteAllText(path, JsonUtility.ToJson(report, true));
        var text = "[MapInteractionTests hide] " + report.verdict + "\n" + string.Join("\n", report.checks.ToArray());
        if (pass) Debug.Log(text); else Debug.LogError(text);
        if (!pass) throw new System.Exception(report.verdict);
    }

    static void HideRows(List<GameObject> roots, List<FrontRoomsLevelProfile> profiles)
    {
        HidePlacementRows(roots);
        HideClosetRow(roots);
        HideStandRow(roots);
        HideNearRow(roots);
        HideDeskPathRow(roots);
        HideClosetWayRow(roots);
        HideRelayWayRow();
        HidePullTargetRow(roots);
        HideFlinchRow(roots);
        HideChairRow(roots);
#if FRONTROOMS_RELAY_V2
        HideRelayRows(roots);
#endif
    }

    // ---------- The closet (12-19, the steel wardrobe) ----------

    // What a hide stands on in the built closet (FrontRoomsHideCloset), whichever hidden view it is set to.
    static void HideClosetRow(List<GameObject> roots)
    {
        const string label = "hide closet: ";
        var inv = CultureInfo.InvariantCulture;
        var holder = new GameObject("MAP INTERACTION TEST / hide closet") { hideFlags = HideFlags.DontSave };
        roots.Add(holder);
        // near the origin, below everything (float steps under 0.1 mm)
        holder.transform.position = new Vector3(0f, -500f, 0f);
        var closet = FrontRoomsHideCloset.Build(holder.transform, new Pose(holder.transform.position, Quaternion.identity));
        var frame = closet.transform;
        var rest = HideClosetDegrees(closet);
        closet.SetOpen(0f, 0f);
        Physics.SyncTransforms();
        var hidden = HideClosetDegrees(closet);

        // 1. The hidden feet and eye are inside it, and no solid of it, nor the drawn doors' inner side (the louvres have no solid), is
        //    within the reach of the near plane's corners from the eye, at the near clip the hide uses, at any look, up to a 32:9 screen.
        var feet = closet.HideLocal;
        var eyeLocal = feet + Vector3.up * FrontRoomsHideSpots.ClosetEyeHeight;
        var inside = closet.Inner.Contains(feet + Vector3.up * .3f) && closet.Inner.Contains(eyeLocal);
        var eye = frame.TransformPoint(eyeLocal);
        var away = float.MaxValue;
        var nearest = "none";
        foreach (var c in closet.GetComponentsInChildren<Collider>())
        {
            var d = c.enabled ? (c.ClosestPoint(eye) - eye).magnitude : float.MaxValue;
            if (d >= away) continue;
            away = d;
            nearest = c.name;
        }
        var tanV = Mathf.Tan(38f * Mathf.Deg2Rad);
        var tanH = tanV * 32f / 9f;
        var reach = FrontRooms3DGame.HideClosetNearClip * Mathf.Sqrt(1f + tanH * tanH + tanV * tanV);
        var drawn = FrontRoomsHideCloset.HideBack - FrontRoomsHideCloset.LeafD;
        Check(inside && away < float.MaxValue && away > reach && drawn > reach,
            label + "the hidden feet and eye inside it " + inside + " (eye x " + feet.x.ToString("0.00", inv) + "); its nearest solid (" + nearest + ") is "
            + away.ToString("0.000", inv) + " m from the eye, the drawn doors " + drawn.ToString("0.000", inv) + " m, and the near plane's corners reach " + reach.ToString("0.000", inv) + " m at the hide's clip ("
            + FrontRooms3DGame.HideClosetNearClip.ToString("0.00", inv) + " m, 32:9, any look)");

        // 2. The moving door stands at 16 degrees at rest and at HiddenDegrees hidden. Hidden, rays from the room (every 2 cm across,
        //    straight in and 30 degrees to either side) pass the doors at their louvres and nowhere else, the 3 and 4.5 mm gaps between
        //    the doors and at the hinges included; and from the hidden eye the room straight out and 30 degrees to either side is seen
        //    through them (the game's sight lines are the eye's). The nudge is refused shut and outside Play, and tells nobody.
        var doorPlane = feet.z + FrontRoomsHideCloset.HideBack;
        var rays = 0;
        var louvred = 0;
        var past = new List<string>();
        for (var i = -21; i <= 21; i++)
        for (var j = 0; j < 9; j++)
        for (var turn = -30; turn <= 30; turn += 30)
        {
            var through = new Vector3(i * .0201f, .15f + j * .22f, doorPlane);
            // clear of the bank's edges by what a slanted ray moves across in the door's thickness, or outside them by it; between, either
            var offBank = Mathf.Abs(Mathf.Abs(through.x) - FrontRoomsHideCloset.LouvreX) - FrontRoomsHideCloset.LouvreHalf;
            var atBank = through.y > FrontRoomsHideCloset.LouvreLow && through.y < FrontRoomsHideCloset.LouvreHigh;
            if (atBank && Mathf.Abs(offBank) < .015f) continue;
            rays++;
            var passed = HideClosetStop(frame, through, Quaternion.Euler(0f, turn, 0f) * Vector3.back) < doorPlane - .03f;
            if (passed && atBank && offBank < 0f) louvred++;
            if (passed != (atBank && offBank < 0f)) past.Add(through.x.ToString("0.000", inv) + " " + through.y.ToString("0.00", inv) + " at " + turn);
        }
        for (var turn = -30; turn <= 30; turn += 30)
        {
            RaycastHit hit;
            if (Physics.Raycast(eye, frame.rotation * Quaternion.Euler(0f, turn, 0f) * Vector3.forward, out hit, 2f, ~0, QueryTriggerInteraction.Ignore))
                past.Add("the hidden eye at " + turn + " (" + hit.collider.name + ")");
        }
        var told = 0;
        System.Action<FrontRoomsHideCloset, Vector3, float, float> hear = (which, edge, degrees, seconds) => told++;
        FrontRoomsHideCloset.Nudged += hear;
        var nudged = closet.Nudge();
        closet.SetOpen(FrontRoomsHideCloset.DefaultOpen, 0f);
        nudged |= closet.Nudge();
        FrontRoomsHideCloset.Nudged -= hear;
        var still = HideClosetDegrees(closet);
        Check(Mathf.Abs(rest - 16f) < .05f && Mathf.Abs(hidden - FrontRoomsHideCloset.HiddenDegrees) < .05f && past.Count == 0 && !nudged && told == 0 && Mathf.Abs(still - rest) < .05f,
            label + "the moving door at " + rest.ToString("0.0", inv) + " degrees at rest (16), " + hidden.ToString("0.0", inv) + " hidden ("
            + FrontRoomsHideCloset.HiddenDegrees.ToString("0.0", inv) + "); hidden, " + louvred + " of " + rays + " rays from the room pass at the louvres, the eye sees out, wrong " + past.Count
            + (past.Count > 0 ? " (" + string.Join("; ", past.Take(6).ToArray()) + ")" : "") + "; a nudge shut or outside Play refused " + !nudged + " (told " + told + ")");

        // 3. The way in as the closet tells it (OpeningWorld, OpeningCentreX) is the moving door's half of the opening: from the jamb, its
        //    hinge within 5 mm of it, to the shut door's edge, from the sill to the head. With the door open a ray through its middle runs
        //    on to the back, and one 1 cm outside any of its four sides stops at the front.
        closet.SetOpen(1f, 0f);
        Physics.SyncTransforms();
        Vector3 centre, outward;
        float half, bottom, top;
        var built = closet.OpeningWorld(out centre, out outward, out half, out bottom, out top);
        var at = frame.InverseTransformPoint(centre);
        var low = bottom - frame.position.y;
        var high = top - frame.position.y;
        var y = (low + high) * .5f;
        var hinge = closet.Hinge.localPosition.x - (at.x - half);
        var agrees = built && Mathf.Abs(at.x - closet.OpeningCentreX) < .001f && Mathf.Abs(at.z - doorPlane) < .001f && Vector3.Dot(outward, frame.forward) > .9999f
            && hinge > 0f && hinge < .005f && HideClosetStop(frame, new Vector3(at.x, y, doorPlane), Vector3.back) < doorPlane - .4f;
        var sides = new[]
        {
            new Vector3(at.x - half - .01f, y, doorPlane), new Vector3(at.x + half + .01f, y, doorPlane),
            new Vector3(at.x, low - .01f, doorPlane), new Vector3(at.x, high + .01f, doorPlane),
        };
        var stopped = sides.Count(side => HideClosetStop(frame, side, Vector3.back) >= doorPlane - .03f);
        Check(agrees && stopped == sides.Length,
            label + "its opening, " + (2f * half).ToString("0.000", inv) + " m wide round x " + at.x.ToString("0.0000", inv) + ", " + low.ToString("0.000", inv) + " to "
            + high.ToString("0.000", inv) + " m up, agrees with the hinge (" + (hinge * 1000f).ToString("0.0", inv) + " mm from its jamb) and opens to the back " + agrees
            + "; a ray 1 cm outside each side is stopped at the front " + stopped + " of " + sides.Length);
    }

    // The moving door's degrees as it stands.
    static float HideClosetDegrees(FrontRoomsHideCloset closet) => Quaternion.Angle(Quaternion.identity, closet.Hinge.localRotation);

    // How deep (closet-local z) a ray from the room gets, from 1 m in front of a point along a way in; minus infinity when nothing stops it.
    static float HideClosetStop(Transform frame, Vector3 through, Vector3 way)
    {
        RaycastHit hit;
        return Physics.Raycast(frame.TransformPoint(through - way), frame.TransformDirection(way), out hit, 3f, ~0, QueryTriggerInteraction.Ignore)
            ? frame.InverseTransformPoint(hit.point).z : float.NegativeInfinity;
    }

    // ---------- The stand height after a hide (12-19) ----------

    // The game's own EndHide on its body (a controller as FrontRooms3DGame makes it) over a floor: the body comes back where a walked
    // body rests, from the first frame on, and the first step after it lifts it by nothing (put on the floor itself, as before, it
    // stood 3 cm low until a step lifted it).
    static void HideStandRow(List<GameObject> roots)
    {
        const string label = "hide stand: ";
        var inv = CultureInfo.InvariantCulture;
        var holder = new GameObject("MAP INTERACTION TEST / hide stand") { hideFlags = HideFlags.DontSave };
        roots.Add(holder);
        // near the origin, below everything: a 20 m floor, its top at y -600
        holder.transform.position = new Vector3(0f, -600f, 0f);
        var floor = holder.AddComponent<BoxCollider>();
        floor.center = new Vector3(0f, -.5f, 0f);
        floor.size = new Vector3(20f, 1f, 20f);
        var body = new GameObject("body");
        body.transform.SetParent(holder.transform, false);
        var cc = body.AddComponent<CharacterController>();
        cc.height = ModuleUnits.PlayerHeight;
        cc.radius = ModuleUnits.PlayerRadius;
        cc.center = new Vector3(0f, ModuleUnits.PlayerHeight * .5f, 0f);
        cc.stepOffset = .3f;
        cc.skinWidth = .03f;
        Physics.SyncTransforms();
        var floorY = holder.transform.position.y;
        var stand = holder.transform.position + new Vector3(0f, 0f, 2f);
        var spot = new FrontRoomsHideSpot(0, FrontRoomsHideKind.Closet, new GridCoord(0, 0), new GridCoord(0, 0), stand, stand - Vector3.forward,
            Vector3.forward, FrontRoomsHideSpots.ClosetEyeHeight, new Bounds(stand, Vector3.one), "stand row");
        // walked there: 0.5 s at the game's walk, then still
        HideStandPut(cc, stand - Vector3.forward * 2f);
        HideStandMoves(cc, 15, Vector3.forward * 3.2f);
        var walked = HideStandMoves(cc, 15, Vector3.zero) - floorY;
        // the game's EndHide, on a game component that never woke (made on an inactive object, as the Relay rows' noise check makes
        // one): the body was the hide's (its controller off, at the hidden feet); EndHide puts it back and turns the controller on, and
        // the game's moves go on from there
        var flags = System.Reflection.BindingFlags.NonPublic | System.Reflection.BindingFlags.Instance;
        var type = typeof(FrontRooms3DGame);
        var gameRoot = new GameObject("MAP INTERACTION TEST / hide stand game") { hideFlags = HideFlags.DontSave };
        gameRoot.SetActive(false);
        roots.Add(gameRoot);
        var game = gameRoot.AddComponent<FrontRooms3DGame>();
        type.GetField("playerRoot", flags).SetValue(game, body.transform);
        type.GetField("playerBody", flags).SetValue(game, cc);
        type.GetField("hideSpot", flags).SetValue(game, spot);
        type.GetField("hidePhase", flags).SetValue(game, FrontRoomsHidePhase.Leaving);
        cc.enabled = false;
        body.transform.position = spot.HidePoint;
        type.GetMethod("EndHide", flags).Invoke(game, null);
        var on = cc.enabled;
        var placed = body.transform.position.y - floorY;
        var first = HideStandMoves(cc, 1, Vector3.zero) - floorY;
        var rest = HideStandMoves(cc, 14, Vector3.zero) - floorY;
        var rise = HideStandStepRise(cc, rest + floorY);
        // a box standing on the stand point (a chair the dress rolled out): put there the controller is shoved; the way out
        // (HideExitFeet) ends beside it, where it is not
        var chair = new GameObject("chair");
        chair.transform.SetParent(holder.transform, false);
        chair.transform.position = stand + Vector3.up * .45f;
        var chairBox = chair.AddComponent<BoxCollider>();
        chairBox.size = new Vector3(.6f, .9f, .6f);
        Physics.SyncTransforms();
        var standShove = HideStandShove(cc, FrontRooms3DGame.HideStandFeet(spot, cc.skinWidth));
        var exit = FrontRooms3DGame.HideExitFeet(spot, cc.skinWidth, cc, null);
        var exitAway = new Vector2(exit.x - stand.x, exit.z - stand.z).magnitude;
        var exitShove = HideStandShove(cc, exit);
        Object.DestroyImmediate(chair);
        Physics.SyncTransforms();
        // and on the floor itself, as before: low until a step
        HideStandPut(cc, stand);
        var floorRest = HideStandMoves(cc, 15, Vector3.zero) - floorY;
        var floorRise = HideStandStepRise(cc, floorRest + floorY);
        Check(walked > .01f && on && Mathf.Abs(placed - walked) < .001f && Mathf.Abs(first - walked) < .001f && Mathf.Abs(rest - walked) < .001f && rise < .001f
            && standShove > .1f && exitAway > .1f && exitShove < .001f,
            label + "over the floor a walked body rests " + HideStandMm(walked, inv) + " mm; the game's EndHide puts it back at " + HideStandMm(placed, inv)
            + " mm (controller on " + on + "), " + HideStandMm(first, inv) + " mm after the first frame, " + HideStandMm(rest, inv) + " mm at rest, and the first step"
            + " lifts it " + HideStandMm(rise, inv) + " mm (on the floor itself: " + HideStandMm(floorRest, inv) + " mm at rest, lifted " + HideStandMm(floorRise, inv)
            + " mm by the step); a box on the stand point: put there the controller is shoved " + HideStandMm(standShove, inv) + " mm, the way out"
            + " ends " + exitAway.ToString("0.00", inv) + " m beside it and is shoved " + HideStandMm(exitShove, inv) + " mm");
    }

    // The controller put at the feet (off, set, on, synced) and the game's first move after a hide (the fall from rest): how far it went.
    static float HideStandShove(CharacterController cc, Vector3 feet)
    {
        HideStandPut(cc, feet);
        cc.Move(Vector3.up * (-9.81f / 30f / 30f));
        return (cc.transform.position - feet).magnitude;
    }

    // The most a step (8 frames at the game's walk) lifts the feet over a height: a one-frame pop shows whole.
    static float HideStandStepRise(CharacterController cc, float from)
    {
        var most = 0f;
        for (var i = 0; i < 8; i++) most = Mathf.Max(most, HideStandMoves(cc, 1, Vector3.forward * 3.2f) - from);
        return most;
    }

    static void HideStandPut(CharacterController cc, Vector3 feet)
    {
        cc.enabled = false;
        cc.transform.position = feet;
        cc.enabled = true;
        Physics.SyncTransforms();
    }

    // Frames of the game's move at 30 fps: the grounded stick (-1 m/s), else the fall, and a walk if given. Returns the feet's height.
    static float HideStandMoves(CharacterController cc, int frames, Vector3 walk)
    {
        const float dt = 1f / 30f;
        var fall = 0f;
        for (var i = 0; i < frames; i++)
        {
            fall = cc.isGrounded ? -1f : fall - 9.81f * dt;
            cc.Move((walk + Vector3.up * fall) * dt);
        }
        return cc.transform.position.y;
    }

    static string HideStandMm(float metres, CultureInfo inv) => (metres * 1000f).ToString("0.0", inv);

    // ---------- The near clip through a hide (12-19, the clip review) ----------

    // Red 12-19: no clipping in any case. The camera's near clip is the hide's (FrontRooms3DGame.HideClosetNearClip) in every phase of
    // a hide and at every kind of spot: going in, in and coming out (a found pull-out and the catch keep the phase), and the game's own
    // once out of the spot (FrontRooms3DGame.HideNearLowered, the rule). The game's own HideNearClip on a camera at the game's 0.06 m,
    // on a game component that never woke (as the stand row makes one): lowered through each phase, put back once out.
    static void HideNearRow(List<GameObject> roots)
    {
        const string label = "hide near: ";
        var inv = CultureInfo.InvariantCulture;
        var holder = new GameObject("MAP INTERACTION TEST / hide near") { hideFlags = HideFlags.DontSave };
        roots.Add(holder);
        // near the origin, below everything
        holder.transform.position = new Vector3(0f, -650f, 0f);
        var at = holder.transform.position;
        var doorway = new Pose(at, Quaternion.identity);
        var closet = FrontRoomsHideCloset.Build(holder.transform, doorway);
        var cell = new GridCoord(0, 0);
        var box = new Bounds(at, Vector3.one);
        var stand = at + Vector3.forward;
        var kinds = new[]
        {
            new FrontRoomsHideSpot(0, FrontRoomsHideKind.Desk, cell, cell, stand, at, Vector3.forward, FrontRoomsHideSpots.DeskEyeHeight, box, "near row desk"),
            new FrontRoomsHideSpot(1, FrontRoomsHideKind.Closet, cell, cell, stand, at, Vector3.forward, FrontRoomsHideSpots.ClosetEyeHeight, box, "near row storage corner"),
            new FrontRoomsHideSpot(2, FrontRoomsHideKind.Closet, cell, cell, stand, at, Vector3.forward, FrontRoomsHideSpots.ClosetEyeHeight, box, "near row office closet",
                false, doorway, closet),
            new FrontRoomsHideSpot(3, FrontRoomsHideKind.Closet, cell, cell, stand, at, Vector3.forward, FrontRoomsHideSpots.ClosetEyeHeight, box, "near row lesson closet",
                false, doorway, closet, true),
        };
        var names = new[] { "a desk", "a storage corner", "an office closet", "a lesson closet" };
        var phases = new[] { FrontRoomsHidePhase.Entering, FrontRoomsHidePhase.Hidden, FrontRoomsHidePhase.Leaving };
        var wrong = new List<string>();
        var lowered = 0;
        var outOfSpot = 0;
        for (var k = 0; k < kinds.Length; k++)
        {
            foreach (var phase in phases)
            {
                if (FrontRooms3DGame.HideNearLowered(phase, kinds[k])) lowered++;
                else wrong.Add(names[k] + " " + phase + " not lowered");
            }
            if (FrontRooms3DGame.HideNearLowered(FrontRoomsHidePhase.None, kinds[k])) wrong.Add(names[k] + " lowered out of it");
            else outOfSpot++;
        }
        if (FrontRooms3DGame.HideNearLowered(FrontRoomsHidePhase.Hidden, null)) wrong.Add("lowered with no spot");
        // The game's own near clip on a camera (the scene's 0.06 m): each phase at the office closet and at the desk, then out.
        var camGo = new GameObject("near camera");
        camGo.transform.SetParent(holder.transform, false);
        var camera = camGo.AddComponent<Camera>();
        camera.enabled = false;
        camera.nearClipPlane = .06f;
        var flags = System.Reflection.BindingFlags.NonPublic | System.Reflection.BindingFlags.Instance;
        var type = typeof(FrontRooms3DGame);
        var gameRoot = new GameObject("MAP INTERACTION TEST / hide near game") { hideFlags = HideFlags.DontSave };
        gameRoot.SetActive(false);
        roots.Add(gameRoot);
        var game = gameRoot.AddComponent<FrontRooms3DGame>();
        type.GetField("cam", flags).SetValue(game, camera);
        var nearClip = type.GetMethod("HideNearClip", flags);
        var seen = new List<string>();
        var gameOk = true;
        foreach (var k in new[] { 2, 0 })
        {
            type.GetField("hideSpot", flags).SetValue(game, kinds[k]);
            foreach (var phase in phases)
            {
                type.GetField("hidePhase", flags).SetValue(game, phase);
                nearClip.Invoke(game, null);
                gameOk &= Mathf.Abs(camera.nearClipPlane - FrontRooms3DGame.HideClosetNearClip) < 1e-6f;
                seen.Add(camera.nearClipPlane.ToString("0.00", inv));
            }
            type.GetField("hidePhase", flags).SetValue(game, FrontRoomsHidePhase.None);
            type.GetField("hideSpot", flags).SetValue(game, null);
            nearClip.Invoke(game, null);
            gameOk &= Mathf.Abs(camera.nearClipPlane - .06f) < 1e-6f;
            seen.Add("out " + camera.nearClipPlane.ToString("0.00", inv));
        }
        Check(wrong.Count == 0 && lowered == kinds.Length * phases.Length && outOfSpot == kinds.Length && gameOk && FrontRooms3DGame.HideClosetNearClip < .06f,
            label + "the hide's near clip (" + FrontRooms3DGame.HideClosetNearClip.ToString("0.00", inv) + " m) going in, in and coming out at " + string.Join(", ", names)
            + ": " + lowered + " of " + (kinds.Length * phases.Length) + " lowered, " + outOfSpot + " of " + kinds.Length + " not out of the spot; the game's camera at an office closet then a desk: "
            + string.Join(" ", seen.ToArray()) + " m (the scene's 0.06 back once out)" + (wrong.Count > 0 ? ": " + string.Join("; ", wrong.ToArray()) : ""));
    }

    // ---------- A desk's crawl (12-19, the clip review) ----------

    // Red 12-19: no clipping in any case. Under a dressed Kit_OfficeDesk the eye's path in (FrontRooms3DGame.HideEyeAt: down to
    // FrontRoomsHideSpots.DuckEye 0.15 m in front of the desk, then under) from each of the 12 stand tries, sampled every 1/240 of
    // the crawl, comes no nearer than 0.0966 m to any collider of the desk or to its render-only cross brace (the near plane's corners
    // reach 0.0916 m at 32:9 with the hide's 0.03 m near clip, and 5 mm), and is no higher than 0.568 m while within 0.097 m in front
    // of the front or behind it (the apron's underside 0.6655 less 0.0916 and 5 mm). Both hidden feet: the knee's middle (today) and
    // D-B's (Red 12-19 18:37, in main since 19:39: FrontRoomsHideDress.OfficeDeskHideEye, desk-local 0.419, 0.50, 0.110), the duck point taken
    // from the spot itself (FrontOut). The one straight line it replaces is measured for the record.
    static void HideDeskPathRow(List<GameObject> roots)
    {
        const string label = "hide desk path: ";
        var inv = CultureInfo.InvariantCulture;
        var holder = new GameObject("MAP INTERACTION TEST / hide desk path") { hideFlags = HideFlags.DontSave };
        roots.Add(holder);
        // near the origin, below everything (float steps under 0.1 mm)
        holder.transform.position = new Vector3(0f, -700f, 0f);
        var deskGo = FrontRoomsKitLibrary.Spawn(FrontRoomsHideSpots.DeskKit, holder.transform, Vector3.zero, 0f, null, true, null, false);
        if (deskGo == null)
        {
            Check(false, label + "no " + FrontRoomsHideSpots.DeskKit + " to build");
            return;
        }
        var knee = FrontRoomsHideDress.DeskKnee(deskGo, true);
        Physics.SyncTransforms();
        var desk = deskGo.transform;
        var colliders = deskGo.GetComponentsInChildren<Collider>(true).Where(c => c.enabled && !c.isTrigger).ToArray();
        // the cross brace, render-only (office_desk.py:200-202): desk-local x 0.185..0.215, y 0.6885..0.7105, z -0.3185..0.314
        var braceMin = new Vector3(.185f, .6885f, -.3185f);
        var braceMax = new Vector3(.215f, .7105f, .314f);
        // the stand tries (FrontRoomsHideSpots: DeskKneeX 0.2, DeskFrontZ 0.381, DeskStandOut, DeskStandAcross)
        const float frontZ = .381f;
        var standOut = new[] { .75f, 1f, .6f, 1.25f };
        var standAcross = new[] { 0f, -.4f, .4f };
        var dbEye = FrontRoomsHideDress.OfficeDeskHideEye;
        var feetX = new[] { knee.center.x, dbEye.x };
        var feetZ = new[] { knee.center.z, dbEye.z };
        var feetName = new[] { "the knee's middle", "D-B's" };
        var eye = Mathf.Min(FrontRoomsHideSpots.DeskEyeHeight, knee.max.y - .12f);
        var cell = new GridCoord(0, 0);
        var parts = new List<string>();
        var allOk = colliders.Length > 0;
        var straightNearest = float.MaxValue;
        for (var f = 0; f < feetX.Length; f++)
        {
            var hide = desk.TransformPoint(new Vector3(feetX[f], 0f, feetZ[f]));
            var frontOut = frontZ - feetZ[f];
            var nearestPart = float.MaxValue;
            var nearestName = "";
            var nearestBrace = float.MaxValue;
            var highest = float.MinValue;
            var duckOut = 0f;
            for (var o = 0; o < standOut.Length; o++)
            for (var a = 0; a < standAcross.Length; a++)
            {
                var stand = desk.TransformPoint(new Vector3(.2f + standAcross[a], 0f, frontZ + standOut[o]));
                var spot = new FrontRoomsHideSpot(0, FrontRoomsHideKind.Desk, cell, cell, stand, hide, desk.forward, eye, new Bounds(hide, Vector3.one), "desk path row",
                    false, Pose.identity, frontOut: frontOut);
                duckOut = desk.InverseTransformPoint(FrontRoomsHideSpots.DuckEye(spot)).z - frontZ;
                var standEye = stand + Vector3.up * (.03f + ModuleUnits.PlayerEye);
                var hideEye = hide + Vector3.up * eye;
                for (var k = 0; k <= 240; k++)
                {
                    var p = FrontRooms3DGame.HideEyeAt(spot, standEye, hideEye, k / 240f);
                    var local = desk.InverseTransformPoint(p);
                    foreach (var c in colliders)
                    {
                        var d = (c.ClosestPoint(p) - p).magnitude;
                        if (d >= nearestPart) continue;
                        nearestPart = d;
                        nearestName = c is BoxCollider ? "the box at " + ((BoxCollider)c).center.ToString("0.000") : c.name;
                    }
                    var gap = new Vector3(Mathf.Max(braceMin.x - local.x, 0f, local.x - braceMax.x), Mathf.Max(braceMin.y - local.y, 0f, local.y - braceMax.y),
                        Mathf.Max(braceMin.z - local.z, 0f, local.z - braceMax.z));
                    nearestBrace = Mathf.Min(nearestBrace, gap.magnitude);
                    if (local.z <= frontZ + .097f) highest = Mathf.Max(highest, local.y);
                    // today's one straight line, for the record
                    var line = Vector3.Lerp(standEye, hideEye, k / 240f);
                    foreach (var c in colliders) straightNearest = Mathf.Min(straightNearest, (c.ClosestPoint(line) - line).magnitude);
                }
            }
            var ok = nearestPart >= .0966f && nearestBrace >= .0966f && highest <= .568f && Mathf.Abs(duckOut - FrontRoomsHideSpots.DeskDuckOut) < .001f;
            allOk &= ok;
            parts.Add(feetName[f] + " (" + feetX[f].ToString("0.000", inv) + ", " + feetZ[f].ToString("0.000", inv) + "): nearest collider " + nearestPart.ToString("0.000", inv)
                + " m (" + nearestName + "), the brace " + nearestBrace.ToString("0.000", inv) + " m, at most " + highest.ToString("0.000", inv) + " m up within 0.097 m of the front, the duck point "
                + duckOut.ToString("0.000", inv) + " m out" + (ok ? "" : " FAIL"));
        }
        Check(allOk, label + "from the 12 stand tries, sampled every 1/240 of the crawl (" + colliders.Length + " colliders; at least 0.0966 m, at most 0.568 m up): "
            + string.Join("; ", parts.ToArray()) + "; the one straight line it replaces comes " + straightNearest.ToString("0.000", inv) + " m from them");
    }

    // ---------- A closet's door and the eye (12-19, the steel wardrobe) ----------

    // A built closet's spot with no map (FrontRoomsHideSpots.ClosetSpotOf needs one): the same points. A lesson closet's stand point is in
    // front of the door that opens, another's in front of the middle.
    static FrontRoomsHideSpot HideClosetSpotFor(FrontRoomsHideCloset closet, int id, string source, bool lesson = false)
    {
        var f = closet.transform;
        var cell = new GridCoord(0, 0);
        return new FrontRoomsHideSpot(id, FrontRoomsHideKind.Closet, cell, cell, f.TransformPoint(new Vector3(lesson ? closet.OpeningCentreX : 0f, 0f, FrontRoomsHideSpots.ClosetStandOut)),
            f.TransformPoint(closet.HideLocal), f.forward, FrontRoomsHideSpots.ClosetEyeHeight, new Bounds(f.position, new Vector3(1f, 2.1f, 1.4f)), source, false,
            new Pose(f.position, f.rotation), closet, lesson);
    }

    // Red 12-19: no clipping in any case. The eye's path (FrontRooms3DGame.HideEyeAt) and the moving door at the game's own times, on one
    // clock, every 1/240 s: the way in from the stand point; the way out to each end a closet's may have (the stand point, 0.25 and
    // 0.5 m past it), from the shut door and from a door still shutting; and the flinch back in from any moment of those; an office
    // closet's and a lesson closet's, whose stand point is nearer the hinge. Never nearer than 0.0966 m (the near plane's corners reach
    // 0.0916 m at 32:9 with the hide's 0.03 m near clip, and 5 mm). The door is taken whole: its boxes leave its louvres out, which are
    // drawn. In the game the closet's own step may come a frame before the eye's, never after it: the door is further on then. And HIDE
    // waits while the door stands wide open beside the walk in (HideDoorInWalk).
    static void HideClosetWayRow(List<GameObject> roots)
    {
        const string label = "hide closet way: ";
        const float step = 1f / 240f, bar = .0966f;
        var inv = CultureInfo.InvariantCulture;
        var holder = new GameObject("MAP INTERACTION TEST / hide closet way") { hideFlags = HideFlags.DontSave };
        roots.Add(holder);
        holder.transform.position = new Vector3(0f, -720f, 0f);
        var closet = FrontRoomsHideCloset.Build(holder.transform, new Pose(holder.transform.position, Quaternion.identity));
        // the door as one slab in its hinge's space
        var low = Vector3.one * 9f;
        var high = -low;
        foreach (var b in closet.Leaf.GetComponentsInChildren<BoxCollider>())
        {
            var middle = closet.Hinge.InverseTransformPoint(b.transform.TransformPoint(b.center));
            low = Vector3.Min(low, middle - b.size * .5f);
            high = Vector3.Max(high, middle + b.size * .5f);
        }
        // how far the eye is from it with the door this far open (outside Play it goes at once)
        System.Func<Vector3, float, float> away = (eye, open01) =>
        {
            closet.SetOpen(open01, 0f);
            var p = closet.Hinge.InverseTransformPoint(eye);
            return new Vector3(Mathf.Max(low.x - p.x, 0f, p.x - high.x), Mathf.Max(low.y - p.y, 0f, p.y - high.y), Mathf.Max(low.z - p.z, 0f, p.z - high.z)).magnitude;
        };
        // the closet's own easing, from where the door stands
        System.Func<float, float, float, float, float> door = (from, to, t, seconds) => Mathf.Lerp(from, to, Mathf.SmoothStep(0f, 1f, t / seconds));
        var ends = new[] { 0f, .25f, .5f };
        var parts = new List<string>();
        var ok = true;
        foreach (var lesson in new[] { false, true })
        {
            var spot = HideClosetSpotFor(closet, 0, "closet way row", lesson);
            var hidden = spot.HidePoint + Vector3.up * spot.EyeHeight;
            var stand = FrontRooms3DGame.HideStandFeet(spot, .03f) + Vector3.up * ModuleUnits.PlayerEye;
            var wayIn = float.MaxValue;
            for (var t = 0f; t <= FrontRooms3DGame.HideEnterSeconds + step * .5f; t += step)
                wayIn = Mathf.Min(wayIn, away(FrontRooms3DGame.HideEyeAt(spot, stand, hidden, Mathf.Clamp01(t / FrontRooms3DGame.HideEnterSeconds)),
                    door(FrontRoomsHideCloset.DefaultOpen, 1f, t, FrontRooms3DGame.HideDoorOpenSeconds)));
            var inside = away(hidden, 0f);
            var wayOut = new float[ends.Length];
            var flinch = float.MaxValue;
            var flinchAt = "";
            for (var e = 0; e < ends.Length; e++)
            {
                wayOut[e] = float.MaxValue;
                var end = stand + spot.Out * ends[e];
                // LEAVE with the door shut (the last one), or this long after it began to shut
                for (var k = 0; k <= 10; k++)
                {
                    var from = door(1f, 0f, k * FrontRooms3DGame.HideDoorShutSeconds / 10f, FrontRooms3DGame.HideDoorShutSeconds);
                    for (var t = 0f; t <= FrontRooms3DGame.HideLeaveSeconds + step * .5f; t += step)
                        wayOut[e] = Mathf.Min(wayOut[e], away(FrontRooms3DGame.HideEyeAt(spot, end, hidden, 1f - Mathf.Clamp01(t / FrontRooms3DGame.HideLeaveSeconds)),
                            door(from, 1f, t, FrontRooms3DGame.HideDoorLeaveSeconds)));
                    // and the Relay's look begins this far into it: the door yanked on, the eye back in (FrontRooms3DGame.HideFlinchIn)
                    for (var began = step * 4f; began < FrontRooms3DGame.HideLeaveSeconds; began += step * 4f)
                    {
                        var open = door(from, 1f, began, FrontRooms3DGame.HideDoorLeaveSeconds);
                        var share = began / FrontRooms3DGame.HideLeaveSeconds;
                        var seconds = Mathf.Max(.05f, FrontRooms3DGame.HideFlinchSeconds * share);
                        for (var t = 0f; t <= seconds + step * .5f; t += step)
                        {
                            var d = away(FrontRooms3DGame.HideEyeAt(spot, end, hidden, 1f - share * (1f - Mathf.Clamp01(t / seconds))), door(open, 1f, t, FrontRooms3DGame.HideDoorYankSeconds));
                            if (d >= flinch) continue;
                            flinch = d;
                            flinchAt = began.ToString("0.00", inv) + " s into a way out " + ends[e].ToString("0.00", inv) + " m past the stand point";
                        }
                    }
                }
            }
            // wide open: HIDE waits beside the wardrobe on the hinge's side, not at the stand point; at rest it waits nowhere
            var beside = spot.StandPoint + new Vector3(-.8f, 0f, -1f);
            closet.SetOpen(.9f, 0f);
            var waits = FrontRooms3DGame.HideDoorInWalk(spot, beside) && !FrontRooms3DGame.HideDoorInWalk(spot, spot.StandPoint);
            closet.SetOpen(FrontRoomsHideCloset.DefaultOpen, 0f);
            waits &= !FrontRooms3DGame.HideDoorInWalk(spot, beside);
            ok &= wayIn >= bar && inside >= bar && wayOut.Min() >= bar && flinch >= bar && waits;
            parts.Add((lesson ? "a lesson closet, its stand point in front of the moving door: " : "an office closet: ") + wayIn.ToString("0.000", inv) + " on the way in, " + inside.ToString("0.000", inv) + " hidden, "
                + string.Join(", ", wayOut.Select((d, e) => d.ToString("0.000", inv) + " to " + ends[e].ToString("0.00", inv) + " m past the stand point").ToArray()) + " on the way out, the door shut or still shutting, "
                + flinch.ToString("0.000", inv) + " in the flinch (" + flinchAt + "); HIDE waits only for a wide open door beside the walk in " + waits);
        }
        Check(ok, label + "the moving door (" + (high.x - low.x).ToString("0.00", inv) + " m wide) from the eye, at least " + bar.ToString("0.0000", inv) + " m, the door open in "
            + FrontRooms3DGame.HideDoorLeaveSeconds.ToString("0.00", inv) + " s on the way out, the eye out in " + FrontRooms3DGame.HideLeaveSeconds.ToString("0.00", inv) + " s: " + string.Join("; ", parts.ToArray()));
    }

    // ---------- The Relay at the spot (12-19, the clip review's D1 A) ----------

    // Red 12-19 21:04 (all as recommended): no LEAVE while it looks into the player's spot or stands within HideRelayNear of the way out's end, and
    // no HIDE while it stands by the walk in (FrontRooms3DGame.HideLeaveOffered, HideRelayInTheWay: the rules, pure).
    static void HideRelayWayRow()
    {
        const string label = "hide relay in the way: ";
        var hidden = FrontRoomsHidePhase.Hidden;
        var leave = FrontRooms3DGame.HideLeaveOffered(hidden, false, false, false) && !FrontRooms3DGame.HideLeaveOffered(hidden, false, false, true)
            && !FrontRooms3DGame.HideLeaveOffered(hidden, true, false, false) && !FrontRooms3DGame.HideLeaveOffered(hidden, false, true, false)
            && !FrontRooms3DGame.HideLeaveOffered(FrontRoomsHidePhase.Leaving, false, false, false);
        var at = new Vector3(3f, 0f, 2f);
        var near = FrontRooms3DGame.HideRelayNear;
        var point = FrontRooms3DGame.HideRelayInTheWay(false, at + Vector3.right * (near - .1f), at, at) && !FrontRooms3DGame.HideRelayInTheWay(false, at + Vector3.right * (near + .1f), at, at)
            && FrontRooms3DGame.HideRelayInTheWay(true, at + Vector3.right * 9f, at, at);
        // beside the middle of a 3 m walk in, and past its end
        var b = at + Vector3.forward * 3f;
        var line = FrontRooms3DGame.HideRelayInTheWay(false, at + new Vector3(near - .1f, 1.7f, 1.5f), at, b) && !FrontRooms3DGame.HideRelayInTheWay(false, at + new Vector3(near + .1f, 0f, 1.5f), at, b)
            && !FrontRooms3DGame.HideRelayInTheWay(false, b + Vector3.forward * (near + .1f), at, b);
        Check(leave && point && line, label + "LEAVE refused while it is there, offered else " + leave + "; within " + near.ToString("0.0", CultureInfo.InvariantCulture)
            + " m of a point " + point + ", of a walk's line " + line);
    }

    // Where its hands reach (FrontRooms3DGame.HidePullTargetFor, the clip review's F6): in front of the spot's own front, and each hand's
    // place there (0.15 m to either side) at least 0.30 m from the hidden eye and under it. A closet's on the middle line of its way in
    // (FrontRoomsHideCloset.OpeningWorld), measured from the planned front, and the Relay's first place 0.60 m off that line at least, away
    // from the hinge: nearer it the hinge-side arm meets the open door.
    static void HidePullTargetRow(List<GameObject> roots)
    {
        const string label = "hide pull target: ";
        var inv = CultureInfo.InvariantCulture;
        var holder = new GameObject("MAP INTERACTION TEST / hide pull target") { hideFlags = HideFlags.DontSave };
        roots.Add(holder);
        holder.transform.position = new Vector3(0f, -750f, 0f);
        var at = holder.transform.position;
        var cell = new GridCoord(0, 0);
        var box = new Bounds(at, Vector3.one);
        var closet = FrontRoomsHideCloset.Build(holder.transform, new Pose(at, Quaternion.identity));
        var dbEye = FrontRoomsHideDress.OfficeDeskHideEye;
        var deskFeet = at + new Vector3(dbEye.x, 0f, dbEye.z);
        var deskFront = FrontRoomsHideDress.OfficeDeskKnee.max.z;
        var spots = new[]
        {
            new FrontRoomsHideSpot(0, FrontRoomsHideKind.Desk, cell, cell, at + Vector3.forward, deskFeet, Vector3.forward, FrontRoomsHideSpots.DeskEyeHeight, box, "pull row desk",
                false, Pose.identity, frontOut: deskFront - dbEye.z),
            HideClosetSpotFor(closet, 1, "pull row closet"),
            new FrontRoomsHideSpot(2, FrontRoomsHideKind.Closet, cell, cell, at + Vector3.forward * 1.1f, at, Vector3.forward, FrontRoomsHideSpots.ClosetEyeHeight, box, "pull row corner"),
        };
        var fronts = new[] { deskFront, 0f, 0f };
        var names = new[] { "desk", "closet", "corner" };
        var parts = new List<string>();
        var ok = true;
        for (var i = 0; i < spots.Length; i++)
        {
            var s = spots[i];
            var eye = s.HidePoint + Vector3.up * s.EyeHeight;
            var target = FrontRooms3DGame.HidePullTargetFor(s);
            var across = Vector3.Cross(Vector3.up, s.Out) * .15f;
            var hand = Mathf.Min((target + across - eye).magnitude, (target - across - eye).magnitude);
            var outside = Vector3.Dot(target - at, s.Out) - fronts[i];
            var anchor = FrontRoomsHideSpots.RelayAnchor(s);
            var reach = Vector3.Dot(anchor - at, s.Out) - fronts[i];
            var fine = hand >= .30f && outside > 0f && target.y < eye.y && (i == 2 || reach >= .999f);
            var aside = "";
            if (s.Closet != null)
            {
                var middle = (target - at).x;
                var off = (anchor - target).x * -Mathf.Sign(s.Closet.Hinge.localPosition.x);
                fine &= Mathf.Abs(middle - s.Closet.OpeningCentreX) < .001f && Mathf.Abs(outside - .20f) < .001f && off >= .599f;
                aside = ", " + off.ToString("0.00", inv) + " m off the middle of the way in (x " + middle.ToString("0.0000", inv) + ")";
            }
            ok &= fine;
            parts.Add(names[i] + ": " + outside.ToString("0.00", inv) + " m in front, " + (target.y - at.y).ToString("0.00", inv) + " m up, the hands " + hand.ToString("0.000", inv)
                + " m from the eye, the Relay " + reach.ToString("0.00", inv) + " m out" + aside + (fine ? "" : " FAIL"));
        }
        Check(ok, label + string.Join("; ", parts.ToArray()));
    }

    // Back in (D1 A): the game's own HideFlinchIn and HideHoldsBody on a game component that never woke, half way out of a desk: the eye
    // runs back along the same path with no jump and rests at the hidden point, and the look ends inside the peek.
    static void HideFlinchRow(List<GameObject> roots)
    {
        const string label = "hide flinch: ";
        var inv = CultureInfo.InvariantCulture;
        var holder = new GameObject("MAP INTERACTION TEST / hide flinch") { hideFlags = HideFlags.DontSave };
        roots.Add(holder);
        holder.transform.position = new Vector3(0f, -800f, 0f);
        var at = holder.transform.position;
        var cell = new GridCoord(0, 0);
        var spot = new FrontRoomsHideSpot(0, FrontRoomsHideKind.Desk, cell, cell, at + Vector3.forward * 1.021f, at, Vector3.forward, FrontRoomsHideSpots.DeskEyeHeight, new Bounds(at, Vector3.one),
            "flinch row desk", false, Pose.identity, frontOut: .271f);
        var body = new GameObject("body");
        body.transform.SetParent(holder.transform, false);
        var cc = body.AddComponent<CharacterController>();
        cc.skinWidth = .03f;
        var flags = System.Reflection.BindingFlags.NonPublic | System.Reflection.BindingFlags.Instance;
        var type = typeof(FrontRooms3DGame);
        var gameRoot = new GameObject("MAP INTERACTION TEST / hide flinch game") { hideFlags = HideFlags.DontSave };
        gameRoot.SetActive(false);
        roots.Add(gameRoot);
        var game = gameRoot.AddComponent<FrontRooms3DGame>();
        System.Action<string, object> set = (name, value) => type.GetField(name, flags).SetValue(game, value);
        set("playerRoot", body.transform);
        set("playerBody", cc);
        set("hideSpot", spot);
        set("hidePhase", FrontRoomsHidePhase.Leaving);
        set("hideExitFeet", FrontRooms3DGame.HideStandFeet(spot, .03f));
        set("hideExitChosen", true);
        set("hideFirstDone", true);
        set("hideRuleDone", true);
        var hold = type.GetMethod("HideHoldsBody", flags);
        const float dt = 1f / 60f;
        var outFrames = Mathf.RoundToInt(FrontRooms3DGame.HideLeaveSecondsFor(spot) * .5f / dt);
        var look = new object[] { dt, 60f, 0f };
        for (var i = 0; i < outFrames; i++) hold.Invoke(game, look);
        var half = body.transform.position;
        var out01 = new Vector2(half.x - at.x, half.z - at.z).magnitude;
        type.GetMethod("HideFlinchIn", flags).Invoke(game, null);
        var last = half;
        var step = 0f;
        var frames = 0;
        for (; frames < 60; frames++)
        {
            hold.Invoke(game, look);
            step = Mathf.Max(step, (body.transform.position - last).magnitude);
            last = body.transform.position;
            if ((float)type.GetField("hideFlinchLeft", flags).GetValue(game) <= 0f) { frames++; break; }
        }
        hold.Invoke(game, look);
        var end = (body.transform.position - at).magnitude;
        var yaw = Mathf.Abs(Mathf.DeltaAngle((float)look[1], 0f));
        var phase = (FrontRoomsHidePhase)type.GetField("hidePhase", flags).GetValue(game);
        Check(out01 > .1f && end < .001f && step < .16f && frames <= 16 && yaw <= 40.01f && phase == FrontRoomsHidePhase.Hidden,
            label + "from " + out01.ToString("0.00", inv) + " m out it is back in in " + frames + " frames (" + (frames * dt).ToString("0.00", inv) + " s), the largest step "
            + (step * 100f).ToString("0.0", inv) + " cm, " + (end * 1000f).ToString("0.0", inv) + " mm from the hidden feet, the look " + yaw.ToString("0", inv) + " deg off the way out, phase " + phase);
    }

    // ---------- A chair in the way (12-19; Red 19:38, D4 21:04) ----------

    // The game's own press (HideOrPush) and HideHoldsBody on a game component that never woke, at a Kit_OfficeDesk with a task chair
    // standing right in the way in: no clear walk in, a push planned; the chair rolls aside first, the hide begins after it, and the
    // crawl's eye path never comes within the near plane's reach of the chair. A second one with the chair beside the way in: no push.
    // A third with the chair before the knee where the body's own line passes it and the picture's would not (review 12-19: that was the
    // dip and the cut): pushed too. Every case through the real rig with the hide camera on it: its path is clear as the hide begins, with the
    // chair still rolling, and the picture keeps off the chair going in, at rest and coming out again with the chair put back in the
    // way (pushed off first, then out). A built closet the same, its
    // door hinged 0.42 m to the hider's left: a chair in front of it, and one where the door swings (in the lane to the hidden feet too),
    // pushed aside first, the leaf never in it; one beside the way in, past the open door: no push, and the leaf never touches it. Then a
    // chair that came to stand before the shut door while they hid, as the Relay yanks it and as they come out: the leaf drives it off.
    static void HideChairRow(List<GameObject> roots)
    {
        const string label = "hide chair: ";
        var inv = CultureInfo.InvariantCulture;
        var parts = new List<string>();
        var ok = true;
        var chairs = new[] { new Vector3(.25f, 0f, .70f), new Vector3(-.85f, 0f, .70f), new Vector3(-.12f, 0f, .72f), new Vector3(-.05f, 0f, .80f), new Vector3(0f, 0f, .80f), new Vector3(.2f, 0f, .52f), new Vector3(.12f, 0f, .60f), new Vector3(-.55f, 0f, .45f), new Vector3(-.95f, 0f, .40f) };
        var where = new[] { "in the way", "beside it", "before the knee", "before the knee, gone in from the open end", "before the knee, gone in from the open end", "jammed in the knee, the player right behind it", "in the way", "where its door swings", "past its open door" };
        for (var n = 0; n < chairs.Length; n++)
        {
            var chairAt = chairs[n];
            var toCloset = n >= 6;
            var beforeKnee = n >= 2 && !toCloset;
            var jammed = n == 5;   // rolled into the knee by the player's own run, the player right behind it
            // two desks' stand point 0.4 m toward the open end, as the game moves it off a chair, the chair turned: the crawl still kneels
            // before the knee, and held off a chair pushed only clear of the walk in, it jumped 0.8 m (review 12-20)
            var standX = n == 3 || n == 4 ? .6f : .2f;
            var blocking = n != 1 && n != 8;
            var holder = new GameObject("MAP INTERACTION TEST / hide chair") { hideFlags = HideFlags.DontSave };
            roots.Add(holder);
            holder.transform.position = new Vector3(0f, -850f, 0f);
            var at = holder.transform.position;
            var floor = holder.AddComponent<BoxCollider>();
            floor.center = new Vector3(0f, -.5f, 0f);
            floor.size = new Vector3(20f, 1f, 20f);
            var deskGo = toCloset ? null : FrontRoomsKitLibrary.Spawn(FrontRoomsHideSpots.DeskKit, holder.transform, Vector3.zero, 0f, null, true, null, false);
            var closet = toCloset ? FrontRoomsHideCloset.Build(holder.transform, new Pose(at, Quaternion.identity)) : null;
            var chairGo = FrontRoomsKitLibrary.Spawn("Kit_TaskChair", holder.transform, chairAt, n >= 7 || jammed ? 180f : standX > .5f ? 130f : 170f, null, true, null, false);
            if (deskGo == null && closet == null || chairGo == null)
            {
                Check(false, label + "no desk, no closet or no chair to build");
                return;
            }
            if (deskGo != null) FrontRoomsHideDress.OpenColliders(deskGo);
            var chair = chairGo.GetComponent<FrontRoomsCasterChair>();
            if (chair == null) chair = chairGo.AddComponent<FrontRoomsCasterChair>();   // Spawn adds it in Play only
            Physics.SyncTransforms();
            var cell = new GridCoord(0, 0);
            var dbEye = FrontRoomsHideDress.OfficeDeskHideEye;
            var spot = toCloset
                ? HideClosetSpotFor(closet, 0, "chair row closet")
                : new FrontRoomsHideSpot(0, FrontRoomsHideKind.Desk, cell, cell, at + new Vector3(standX, 0f, 1.131f), at + new Vector3(dbEye.x, 0f, dbEye.z), Vector3.forward,
                    FrontRoomsHideSpots.DeskEyeHeight, new Bounds(at, new Vector3(1.6f, 1.6f, 1f)), "chair row desk", false, Pose.identity, frontOut: .381f - dbEye.z);
            var body = new GameObject("body");
            body.transform.SetParent(holder.transform, false);
            body.transform.position = at + new Vector3(standX, .03f, jammed ? 1.25f : 2.0f);
            var cc = body.AddComponent<CharacterController>();
            cc.radius = ModuleUnits.PlayerRadius;
            cc.height = ModuleUnits.PlayerHeight;
            cc.center = Vector3.up * (ModuleUnits.PlayerHeight * .5f);
            cc.skinWidth = .03f;
            var camGo = new GameObject("camera");
            camGo.transform.SetParent(body.transform, false);
            camGo.transform.localPosition = Vector3.up * ModuleUnits.PlayerEye;
            camGo.transform.rotation = Quaternion.LookRotation(new Vector3(0f, -.5f, -1f));
            var camera = camGo.AddComponent<Camera>();
            camera.enabled = false;
            camera.fieldOfView = 76f;
            camera.nearClipPlane = .06f;
            camera.aspect = 16f / 9f;
            const float lookDown = 26.6f;
            body.transform.rotation = Quaternion.Euler(0f, 180f, 0f);
            var rig = FrontRoomsCameraRig.Attach(body.transform, camera, ModuleUnits.PlayerEye);
            rig.ResetLayers();
            rig.SetBase(lookDown);
            var flags = System.Reflection.BindingFlags.NonPublic | System.Reflection.BindingFlags.Instance;
            var type = typeof(FrontRooms3DGame);
            var gameRoot = new GameObject("MAP INTERACTION TEST / hide chair game") { hideFlags = HideFlags.DontSave };
            gameRoot.SetActive(false);
            roots.Add(gameRoot);
            var game = gameRoot.AddComponent<FrontRooms3DGame>();
            System.Action<string, object> set = (name, value) => type.GetField(name, flags).SetValue(game, value);
            System.Func<string, object> get = name => type.GetField(name, flags).GetValue(game);
            set("playerRoot", body.transform);
            set("playerBody", cc);
            set("cam", camera);
            set("rig", rig);
            set("phase", System.Enum.Parse(type.GetField("phase", flags).FieldType, "Playing"));
            set("yaw", 180f);
            set("pitch", lookDown);
            set("hideFirstDone", true);
            set("hideRuleDone", true);
            FrontRoomsCasterChair.PlayerOverride = cc;
            // the hide camera on that rig, told of the press as the game's events tell it
            var statics = System.Reflection.BindingFlags.NonPublic | System.Reflection.BindingFlags.Static;
            var told = FrontRoomsHidePhase.None;
            if (FrontRoomsHideCamera.BindForTools(rig) == null)
            {
                FrontRoomsCasterChair.PlayerOverride = null;
                Check(false, label + "the hide camera does not bind");
                return;
            }
            FrontRoomsHideCamera.StateForTools = () => new FrontRoomsHideCamState { phase = (FrontRoomsHidePhase)get("hidePhase"), spot = (FrontRoomsHideSpot)get("hideSpot") };
            var line = (toCloset ? "a closet, " : "a desk, ") + where[n] + ": ";
            var fine = true;
            try
            {
                var walkIn = FrontRooms3DGame.HideEntryClear(spot, cc.skinWidth, cc, null, out _);
                Physics.SyncTransforms();
                type.GetMethod("HideOrPush", flags).Invoke(game, new object[] { spot });
                var pushing = get("hidePushSpot") != null;
                var start = chairGo.transform.position;
                var hold = type.GetMethod("HideHoldsBody", flags);
                const float dt = 1f / 60f;
                var look = new object[] { dt, 180f, lookDown };
                var beganAt = pushing ? -1 : 0;
                var nearest = float.MaxValue;
                var seen = float.MaxValue;
                var fastest = 0f;   // the picture's fastest step (m/s): held off something by the clamp, it hops when it comes free
                var lastDrawn = Vector3.zero;
                var drawn = false;
                var fastestAt = "";
                var hiddenAt = -1;
                var chairBox = chairGo.GetComponent<BoxCollider>();
                var leaf = closet != null ? closet.Leaf.GetComponentsInChildren<BoxCollider>() : new BoxCollider[0];
                var leafIn = 0f;
                var hideEye = spot.HidePoint + Vector3.up * spot.EyeHeight;
                var picture = "never asked";
                var pictureOk = false;
                var pictureAsked = false;
                // the rest of a frame in the game's order: the look on the body, the rig with the hide camera, then the chair (after the game's
                // Update); the picture's distance from the chair as drawn
                System.Func<float> draw = () =>
                {
                    var now = (FrontRoomsHidePhase)get("hidePhase");
                    if (now != told && (now == FrontRoomsHidePhase.Entering || now == FrontRoomsHidePhase.Leaving))
                        typeof(FrontRoomsHideCamera).GetMethod(now == FrontRoomsHidePhase.Entering ? "OnHideEntering" : "OnHideLeaving", statics).Invoke(null, new object[] { spot });
                    told = now;
                    body.transform.rotation = Quaternion.Euler(0f, (float)look[1], 0f);
                    rig.SetBase((float)look[2]);
                    Physics.SyncTransforms();
                    rig.Tick(dt);
                    chair.Step(dt);
                    Physics.SyncTransforms();
                    var p = camera.transform.position;
                    if (drawn && (p - lastDrawn).magnitude / dt > fastest)
                    {
                        fastest = (p - lastDrawn).magnitude / dt;
                        fastestAt = FrontRoomsHideCamera.Last.mode + " " + FrontRoomsHideCamera.Last.table + " " + FrontRoomsHideCamera.Last.tau.ToString("0.00", inv);
                    }
                    lastDrawn = p;
                    drawn = true;
                    return (chairBox.ClosestPoint(p) - p).magnitude;
                };
                draw();
                for (var f = 0; f < 240 && hiddenAt < 0; f++)
                {
                    hold.Invoke(game, look);
                    // outside Play a closet's door goes at once: driven here at the game's pace from the press that began the hide
                    if (closet != null && beganAt >= 0 && (FrontRoomsHidePhase)get("hidePhase") == FrontRoomsHidePhase.Entering)
                        closet.SetOpen(Mathf.Lerp(FrontRoomsHideCloset.DefaultOpen, 1f, Mathf.SmoothStep(0f, 1f, (f - beganAt + 1) * dt / FrontRooms3DGame.HideDoorOpenSeconds)), 0f);
                    else if (closet != null && beganAt < 0) closet.SetOpen(FrontRoomsHideCloset.DefaultOpen, 0f);
                    seen = Mathf.Min(seen, draw());
                    foreach (var part in leaf)
                        if (Physics.ComputePenetration(chairBox, chairBox.transform.position, chairBox.transform.rotation, part, part.transform.position, part.transform.rotation, out _, out var inside))
                            leafIn = Mathf.Max(leafIn, inside);
                    var phase = (FrontRoomsHidePhase)get("hidePhase");
                    if (beganAt < 0 && phase == FrontRoomsHidePhase.Entering) beganAt = f;
                    if (phase == FrontRoomsHidePhase.Hidden) hiddenAt = f;
                    if (phase != FrontRoomsHidePhase.Entering) continue;
                    if (!pictureAsked)
                    {
                        // as BeginIn asks it, on the frame the hide begins
                        pictureAsked = true;
                        pictureOk = FrontRoomsHideCamera.ValidateForTools(spot, false, out var table, out var why);
                        picture = table + (pictureOk ? "" : " (" + why + ")");
                    }
                    var crawl = Mathf.Clamp01(((float)get("hideTime") - (float)get("hideWalkSeconds")) / FrontRooms3DGame.HideEnterSecondsFor(spot));
                    if (crawl <= 0f) continue;
                    var eye = FrontRooms3DGame.HideEyeAt(spot, (Vector3)get("hideEntryFeet") + Vector3.up * ModuleUnits.PlayerEye, hideEye, crawl);
                    nearest = Mathf.Min(nearest, (chairBox.ClosestPoint(eye) - eye).magnitude);
                }
                var rolled = (chairGo.transform.position - start).magnitude;
                var sentBy = chair.LastPush;   // (the way out below sends it off again, a closet's door too)
                var inTable = FrontRoomsHideCamera.Last.table;
                // a desk's picture plays on after Hidden
                for (var f = 0; f < 150; f++)
                {
                    hold.Invoke(game, look);
                    seen = Mathf.Min(seen, draw());
                }
                var restOk = FrontRoomsHideCamera.ValidateForTools(spot, false, out var restTable, out var restWhy);
                // the way out with the chair back in the way (off the Relay's legs, say): the hand sends it off first (a closet's door goes with
                // it), then out; the eye and the picture keep off it, the door never stands in it, the body stands free at the end
                var wayOut = "";
                var outOk = true;
                if (blocking && !jammed)
                {
                    var leafOut = 0f;
                    if (closet != null) closet.SetOpen(0f, 0f);
                    chairGo.transform.position = at + chairAt;
                    chair.Step(dt);
                    Physics.SyncTransforms();
                    var wasAt = chairGo.transform.position;
                    type.GetMethod("BeginLeaveHide", flags).Invoke(game, null);
                    var waited = 0;
                    var outNear = float.MaxValue;
                    var outSeen = float.MaxValue;
                    var outTable = "";
                    var after = 0;
                    for (var f = 0; f < 400 && after < 90; f++)
                    {
                        hold.Invoke(game, look);
                        if (closet != null && after == 0) closet.SetOpen(Mathf.SmoothStep(0f, 1f, (f + 1) * dt / .3f), 0f);
                        outSeen = Mathf.Min(outSeen, draw());
                        foreach (var part in leaf)
                            if (Physics.ComputePenetration(chairBox, chairBox.transform.position, chairBox.transform.rotation, part, part.transform.position, part.transform.rotation, out _, out var inside))
                                leafOut = Mathf.Max(leafOut, inside);
                        var now = (FrontRoomsHidePhase)get("hidePhase");
                        if (now == FrontRoomsHidePhase.Hidden) waited++;
                        else outTable = outTable.Length > 0 ? outTable : FrontRoomsHideCamera.Last.table;
                        if (now == FrontRoomsHidePhase.None) after++;
                        var eye = rig.BaseEye.position;
                        outNear = Mathf.Min(outNear, (chairBox.ClosestPoint(eye) - eye).magnitude);
                    }
                    var outFeet = body.transform.position;
                    var free = FrontRoomsHideSpots.ControllerClear(outFeet - Vector3.up * cc.skinWidth, cc.skinWidth, cc);
                    outOk = after > 0 && free && outNear >= .0966f && outSeen >= .0966f && leafOut <= .015f && !outTable.EndsWith("+cut", System.StringComparison.Ordinal);
                    wayOut = "; out again with the chair back there: out " + (waited * dt).ToString("0.00", inv) + " s after the press, the chair rolled " + (chairGo.transform.position - wasAt).magnitude.ToString("0.00", inv)
                        + " m, the eye " + outNear.ToString("0.000", inv) + " m and the picture " + outSeen.ToString("0.000", inv) + " m from it at least (" + outTable + (closet != null ? ", the door at most " + (leafOut * 1000f).ToString("0", inv) + " mm in it" : "") + "), standing "
                        + new Vector2(outFeet.x - spot.StandPoint.x, outFeet.z - spot.StandPoint.z).magnitude.ToString("0.00", inv) + " m from the stand point, " + (free ? "free" : "in something");
                }
                var most = (FrontRooms3DGame.HideChairStepSeconds + FrontRooms3DGame.HideChairPushSeconds) * 60f + 3f;
                // the walk-in test asks a desk's only: a closet's push comes from the chair in its lane
                fine = hiddenAt > 0 && nearest >= .0966f && seen >= .0966f && leafIn <= .015f && pictureOk && restOk && outOk && fastest <= 6.5f && !inTable.EndsWith("+cut", System.StringComparison.Ordinal) && (blocking ? (toCloset || beforeKnee || !walkIn) && pushing && rolled > .2f && beganAt > 0 && beganAt <= most && (toCloset || sentBy == FrontRoomsChairPush.Hand)
                    : walkIn && !pushing && rolled < .01f);
                line += "a clear walk in without a push " + walkIn + ", pushed first " + pushing + ", the chair rolled " + rolled.ToString("0.00", inv) + " m (" + sentBy + "), the hide began "
                    + (beganAt * dt).ToString("0.00", inv) + " s after the press, hidden after " + (hiddenAt * dt).ToString("0.00", inv) + " s, the eye's path " + nearest.ToString("0.000", inv) + " m from the chair"
                    + (toCloset ? ", the door at most " + (leafIn * 1000f).ToString("0", inv) + " mm in it" : "")
                    + ", the picture's path " + picture + ", drawn " + inTable + " " + seen.ToString("0.000", inv) + " m from it at least, " + fastest.ToString("0.0", inv) + " m/s at most (" + fastestAt + "), once the chair stopped " + restTable + (restOk ? "" : " (" + restWhy + ")") + wayOut;
            }
            finally
            {
                FrontRoomsCasterChair.PlayerOverride = null;
                FrontRoomsHideCamera.UnbindForTools();
                FrontRoomsHideCamera.StateForTools = null;
            }
            ok &= fine;
            parts.Add(line + (fine ? "" : " FAIL"));
            UnityEngine.Object.DestroyImmediate(holder);
            UnityEngine.Object.DestroyImmediate(gameRoot);
        }
        foreach (var leaving in new[] { false, true })
        {
            var line = HideChairBeforeDoor(roots, leaving, out var fine);
            ok &= fine;
            parts.Add(line + (fine ? "" : " FAIL"));
        }
        Check(ok, label + string.Join("; ", parts.ToArray()));
    }

    // A chair before a closet's shut door as the Relay yanks it open (HideDoorYankSeconds), or as they come out (HideDoorLeaveSeconds; the
    // way out ends where the controller fits): the leaf drives it off and never stands in it, and the eye's way out passes clear of it.
    static string HideChairBeforeDoor(List<GameObject> roots, bool leaving, out bool fine)
    {
        fine = false;
        var inv = CultureInfo.InvariantCulture;
        var holder = new GameObject("MAP INTERACTION TEST / hide chair before the door") { hideFlags = HideFlags.DontSave };
        roots.Add(holder);
        holder.transform.position = new Vector3(0f, -850f, 0f);
        var at = holder.transform.position;
        var floor = holder.AddComponent<BoxCollider>();
        floor.center = new Vector3(0f, -.5f, 0f);
        floor.size = new Vector3(20f, 1f, 20f);
        var closet = FrontRoomsHideCloset.Build(holder.transform, new Pose(at, Quaternion.identity));
        var spot = HideClosetSpotFor(closet, 0, "chair before the door");
        var chairGo = FrontRoomsKitLibrary.Spawn("Kit_TaskChair", holder.transform, new Vector3(-.25f, 0f, .35f), 180f, null, true, null, false);
        if (chairGo == null) return "before a closet's shut door: no chair to build";
        var chair = chairGo.GetComponent<FrontRoomsCasterChair>();
        if (chair == null) chair = chairGo.AddComponent<FrontRoomsCasterChair>();   // Spawn adds it in Play only
        // the hidden player keeps the chair awake, their controller off
        var body = new GameObject("body");
        body.transform.SetParent(holder.transform, false);
        body.transform.position = spot.HidePoint;
        var cc = body.AddComponent<CharacterController>();
        cc.enabled = false;
        closet.SetOpen(0f, 0f);
        Physics.SyncTransforms();
        FrontRoomsCasterChair.PlayerOverride = cc;
        try
        {
            const float dt = 1f / 60f;
            chair.Step(dt);
            var start = chairGo.transform.position;
            var box = chairGo.GetComponent<BoxCollider>();
            var leaf = closet.Leaf.GetComponentsInChildren<BoxCollider>();
            var leafIn = 0f;
            var seconds = leaving ? FrontRooms3DGame.HideDoorLeaveSeconds : FrontRooms3DGame.HideDoorYankSeconds;
            var hidden = spot.HidePoint + Vector3.up * spot.EyeHeight;
            var end = FrontRooms3DGame.HideExitFeet(spot, .03f, cc, null);
            var nearest = float.MaxValue;
            for (var f = 1; f <= 60; f++)
            {
                closet.SetOpen(Mathf.SmoothStep(0f, 1f, f * dt / seconds), 0f);
                Physics.SyncTransforms();
                chair.Step(dt);
                Physics.SyncTransforms();
                foreach (var part in leaf)
                    if (Physics.ComputePenetration(box, box.transform.position, box.transform.rotation, part, part.transform.position, part.transform.rotation, out _, out var inside))
                        leafIn = Mathf.Max(leafIn, inside);
                if (!leaving || f * dt > FrontRooms3DGame.HideLeaveSeconds) continue;
                var eye = FrontRooms3DGame.HideEyeAt(spot, end + Vector3.up * ModuleUnits.PlayerEye, hidden, 1f - f * dt / FrontRooms3DGame.HideLeaveSeconds);
                nearest = Mathf.Min(nearest, (box.ClosestPoint(eye) - eye).magnitude);
            }
            var rolled = (chairGo.transform.position - start).magnitude;
            fine = closet.Open01 > .99f && leafIn <= .015f && rolled > .2f && rolled < .9f && nearest >= .0966f;
            return "before a closet's shut door as " + (leaving ? "they come out" : "the Relay yanks it open") + ": rolled " + rolled.ToString("0.00", inv) + " m (" + chair.LastPush + "), the door at most "
                + (leafIn * 1000f).ToString("0", inv) + " mm in it" + (leaving ? ", the eye's way out, to " + (end - spot.StandPoint).magnitude.ToString("0.00", inv) + " m from the stand point, "
                    + nearest.ToString("0.000", inv) + " m from it" : "");
        }
        finally
        {
            FrontRoomsCasterChair.PlayerOverride = null;
            UnityEngine.Object.DestroyImmediate(holder);
        }
    }

    // ---------- Placement ----------

    static void HidePlacementRows(List<GameObject> roots)
    {
        const string label = "hide spots: ";
        var inv = CultureInfo.InvariantCulture;
        var world = World(roots, FrontRoomsLevelProfiles.Resolve(), -481f, "MAP INTERACTION TEST / hide spots");
        world.BuildForCapture();
        Physics.SyncTransforms();
        var chunks = new List<GridCoord>();
        world.BuiltChunks(chunks);
        var spots = new List<FrontRoomsHideSpot>();
        var nextId = 0;
        var desksSeen = 0;
        var storageRooms = 0;
        // In the camera's view (12-18): the game reads a chunk undressed first; read so before the dressed read below.
        var viewSpots = new List<FrontRoomsHideSpot>();
        var viewId = 0;
        // F7 (D4 i), 12-19: where everything drawn stands before the read in view (it must not move: colliders only).
        var drawnBefore = new Dictionary<Renderer, Pose>();
        foreach (var c in chunks)
        {
            var root = world.ChunkRoot(c);
            if (root == null) continue;
            foreach (var r in root.GetComponentsInChildren<Renderer>(true)) drawnBefore[r] = new Pose(r.transform.position, r.transform.rotation);
        }
        foreach (var c in chunks)
        {
            var root = world.ChunkRoot(c);
            if (root != null) FrontRoomsHideSpots.Read(world, c, root, viewSpots, ref viewId, null, false);
        }
        var viewKnees = chunks.Sum(c => world.ChunkRoot(c) != null ? world.ChunkRoot(c).GetComponentsInChildren<FrontRoomsHideKnee>(true).Length : 0);
        var viewClosetsBuilt = chunks.Sum(c => world.ChunkRoot(c) != null ? world.ChunkRoot(c).GetComponentsInChildren<FrontRoomsHideCloset>(true).Length : 0);

        // 0a. F7 (D4 i), 12-19 (r6's D4 option i, Red's call, not made yet: this block goes with the other "F7 (D4 i)" hunks if not
        // taken): read in view, every upright desk's colliders are opened (no box on the kit's root,
        // its parts' colliders on), nothing drawn moves, and HIDE is offered at such a desk (FrontRooms3DGame.HideSpotOffered) only
        // when nothing drawn that is not the desk's own stands in its knee (a renderer of its station holding a point of the knee) and
        // the eye's path in from its walk-in end, sampled every 1/240 of the crawl, keeps 0.0966 m from every collider. Checked here,
        // before the dressed read below rolls the chairs out. The desks stay spots either way (check 0).
        {
            var moved = drawnBefore.Count(p => p.Key != null && ((p.Key.transform.position - p.Value.position).sqrMagnitude > 1e-10f
                || Quaternion.Angle(p.Key.transform.rotation, p.Value.rotation) > .01f));
            var viewDeskTransforms = new List<Transform>();
            var shut = 0;
            foreach (var c in chunks)
            {
                var root = world.ChunkRoot(c);
                if (root == null) continue;
                foreach (var t in root.GetComponentsInChildren<Transform>(true))
                {
                    if (t.name != FrontRoomsHideSpots.DeskKit || !t.gameObject.activeInHierarchy || Vector3.Dot(t.up, Vector3.up) < .9f) continue;
                    viewDeskTransforms.Add(t);
                    if (t.GetComponents<BoxCollider>().Length > 0 || t.Find("desk parts (colliders)") == null) shut++;
                }
            }
            var offeredIn = 0;
            var heldOut = 0;
            var pathOut = 0;
            var badOffer = new List<string>();
            foreach (var s in viewSpots.Where(v => v.Kind == FrontRoomsHideKind.Desk))
            {
                string why;
                var offeredHere = FrontRooms3DGame.HideSpotOffered(s, .03f, null, world, out why);
                var desk = viewDeskTransforms.FirstOrDefault(t =>
                {
                    var l = t.InverseTransformPoint(s.HidePoint);
                    return Mathf.Abs(l.x) <= .762f && Mathf.Abs(l.z) <= .381f && Mathf.Abs(l.y) < .1f;
                });
                var held = desk != null && HideKneeHolds(desk);
                if (!offeredHere)
                {
                    if (s.KneeHeld != null) heldOut++;
                    else pathOut++;
                    continue;
                }
                offeredIn++;
                if (desk == null || held) badOffer.Add(s + (desk == null ? ": no desk found" : ": something drawn in its knee"));
                else if (!HidePathClear(s, FrontRooms3DGame.HideEntryFeet(s, .03f, null, world))) badOffer.Add(s + ": the eye path meets a collider");
            }
            var viewDeskCount = viewSpots.Count(v => v.Kind == FrontRoomsHideKind.Desk);
            Check(viewDeskTransforms.Count > 0 && shut == 0 && moved == 0 && badOffer.Count == 0 && offeredIn + heldOut + pathOut == viewDeskCount,
                label + "undressed offer (F7, D4 i): read in view, " + (viewDeskTransforms.Count - shut) + " of " + viewDeskTransforms.Count + " upright desks have their colliders opened, "
                + moved + " of " + drawnBefore.Count + " drawn things moved; of the " + viewDeskCount + " desk spots " + offeredIn + " are offered (nothing in the knee, the eye path clear), "
                + heldOut + " wait for their dressed read with something in the knee, " + pathOut + " with no clear walk-in end" + (badOffer.Count > 0 ? ": " + string.Join("; ", badOffer.Take(6).ToArray()) : ""));
        }
        // 0b. TW9 (the tutorial line's D2, Red 12-19 19:1x, all as recommended): read in view with the places nobody sees told apart (here: west of the
        // world's middle): closets stand only there, none is left planned, and HIDE is offered at each. The dressed read below keeps them.
        {
            var midX = chunks.Average(c => world.CellCenter(new GridCoord(c.x * MapGrid.ChunkCells + MapGrid.ChunkCells / 2, c.y * MapGrid.ChunkCells)).x);
            var arrival = new List<FrontRoomsHideSpot>();
            var arrivalId = 0;
            foreach (var c in chunks)
            {
                var root = world.ChunkRoot(c);
                if (root != null) FrontRoomsHideSpots.Read(world, c, root, arrival, ref arrivalId, null, false, b => b.center.x < midX);
            }
            Physics.SyncTransforms();
            var made = arrival.Where(v => v.Closet != null).ToList();
            var standing = chunks.Sum(c => world.ChunkRoot(c) != null ? world.ChunkRoot(c).GetComponentsInChildren<FrontRoomsHideCloset>(true).Length : 0);
            var inSight = made.Count(v => v.AimBox.center.x >= midX);
            var leftPlanned = arrival.Count(v => v.Planned);
            var notOffered = made.Count(v => !FrontRooms3DGame.HideSpotOffered(v, .03f, null, world, out _));
            Check(made.Count > 0 && standing == made.Count && inSight == 0 && leftPlanned == 0 && notOffered == 0,
                label + "read in view, nobody looking west (TW9): " + made.Count + " closets built (" + standing + " standing), " + inSight + " of them in sight, " + leftPlanned
                + " left planned, " + notOffered + " not offered");
        }
        foreach (var c in chunks)
        {
            var root = world.ChunkRoot(c);
            if (root == null) continue;
            FrontRoomsHideSpots.Read(world, c, root, spots, ref nextId);
            foreach (var t in root.GetComponentsInChildren<Transform>(true))
                if (t.name == FrontRoomsHideSpots.DeskKit) desksSeen++;
            MapChunk data;
            if (world.Cache == null || !world.Cache.TryGetGenerated(c, out data) || data == null || data.rooms == null) continue;
            for (var r = 0; r < data.rooms.Length; r++)
            {
                var module = data.ModuleOf(r);
                if (module != null && module.backOfHouse && data.RoomIntact(r)) storageRooms++;
            }
        }
        // The read built closets and moved chairs: physics in step before any overlap test.
        Physics.SyncTransforms();
        var desks = spots.Where(s => s.Kind == FrontRoomsHideKind.Desk).ToList();
        var corners = spots.Where(s => s.Kind == FrontRoomsHideKind.Closet && s.Closet == null && !s.Planned).ToList();
        var closets = spots.Where(s => s.Closet != null).ToList();
        var unbuilt = spots.Count(s => s.Planned);
        var withoutClosets = spots.Where(s => s.Closet == null).ToList();

        // 0. In the camera's view (12-18): a chunk read undressed moves no chair, clears no knee and plans or builds no closet, and its
        // desks are the same spots, point for point, as the dressed read gives (the game reads it again, dressed, out of sight).
        var viewDesks = viewSpots.Where(s => s.Kind == FrontRoomsHideKind.Desk)
            .Select(s => s.HidePoint.x.ToString("0.000", inv) + " " + s.HidePoint.z.ToString("0.000", inv)).OrderBy(x => x).ToList();
        var dressedDeskPoints = desks.Select(s => s.HidePoint.x.ToString("0.000", inv) + " " + s.HidePoint.z.ToString("0.000", inv)).OrderBy(x => x).ToList();
        var viewClosetSpots = viewSpots.Count(s => s.Closet != null || s.Planned);
        // A rolled-out chair can move a desk's stand point into a refused cell (or out of one): one read's desks are all in the other's.
        var viewShared = viewDesks.Intersect(dressedDeskPoints).Count();
        Check(viewKnees == 0 && viewClosetsBuilt == 0 && viewClosetSpots == 0 && viewDesks.Count > 0 && viewShared == Mathf.Min(viewDesks.Count, dressedDeskPoints.Count),
            label + "read in view (undressed): " + viewDesks.Count + " desk spots, " + viewShared + " at the same points as the dressed read's " + dressedDeskPoints.Count
            + " (the rest differ by a stand point the rolled-out chairs moved); " + viewKnees + " knees cleared, " + viewClosetsBuilt + " closets built, "
            + viewClosetSpots + " closet spots");

        // 1. The rules hold for every spot read: never a stairwell, the start area, the station, a Run! room or its armed area.
        var broken = new List<string>();
        foreach (var s in spots)
        {
            string why;
            if (!FrontRoomsHideSpots.Allowed(world, s, out why)) broken.Add(s + ": " + why);
            else if (world.InStairwell(s.Cell) || world.InStairwell(s.StandCell) || world.InStartArea(s.Cell) || world.InStation(s.Cell)) broken.Add(s + ": excluded cell");
            else if (world.RunRoomAt(s.Cell) != null || world.RunRoomAt(s.StandCell) != null) broken.Add(s + ": a Run! room");
        }
        Check(spots.Count > 0 && broken.Count == 0 && unbuilt == 0,
            label + spots.Count + " spots over " + chunks.Count + " chunks (" + desks.Count + " under desks of " + desksSeen + " Kit_OfficeDesk, " + corners.Count
            + " storage corners of " + storageRooms + " storage rooms, " + closets.Count + " office closets built, " + unbuilt + " left unbuilt), none in a stairwell, the start area, the station, a Run! room or its armed area"
            + (broken.Count > 0 ? ": " + string.Join("; ", broken.Take(6).ToArray()) : "") + (world.RunRoomsOn ? " (Run! rooms on)" : " (Run! rooms off in this profile)"));

        // 1b. The floor under every clear stand point lies at its height (within 2 mm): a hide puts the body back there raised by its
        // controller's skin (FrontRooms3DGame.HideStandFeet), which is a walked body's rest only on that floor (12-19). A desk whose
        // stand tries all met something ("stand blocked") is listed apart: its stand point is not clear, whatever the floor.
        var offFloor = new List<string>();
        var blockedStands = new List<string>();
        var worstOff = 0f;
        var floored = 0;
        foreach (var s in spots)
        {
            RaycastHit hit;
            var down = Physics.Raycast(s.StandPoint + Vector3.up, Vector3.down, out hit, 2f, ~0, QueryTriggerInteraction.Ignore);
            if (s.Source.EndsWith("stand blocked", System.StringComparison.Ordinal))
            {
                blockedStands.Add("spot " + s.Id + (down ? " (" + hit.collider.name + " " + (hit.point.y - s.StandPoint.y).ToString("0.00", inv) + " m up)" : ""));
                continue;
            }
            floored++;
            if (!down) { offFloor.Add(s + ": no floor"); continue; }
            var off = hit.point.y - s.StandPoint.y;
            worstOff = Mathf.Max(worstOff, Mathf.Abs(off));
            if (Mathf.Abs(off) > .002f) offFloor.Add(s + ": the floor " + (off * 1000f).ToString("0.0", inv) + " mm off");
        }
        Check(floored > 0 && offFloor.Count == 0, label + "the floor under all " + floored + " clear stand points lies at their height (worst "
            + (worstOff * 1000f).ToString("0.0", inv) + " mm, 2 allowed)" + (offFloor.Count > 0 ? ": " + string.Join("; ", offFloor.Take(6).ToArray()) : "")
            + "; desk stands blocked, left out: " + blockedStands.Count + (blockedStands.Count > 0 ? " (" + string.Join(", ", blockedStands.Take(6).ToArray()) + ")" : ""));

        // 1c. No offered spot's way out ends in a shove: the player's controller (as FrontRooms3DGame makes it) put where the end of a
        // hide puts it (FrontRooms3DGame.HideExitFeet: the stand point raised by the skin, or the nearest clear point beside or past it),
        // on, and its first move (the fall from rest) leaves it where it was (12-19: a desk whose chair stood on every stand try shoved it
        // 0.4-0.5 m in one frame). Off and away after, so no later read meets it.
        var shoveHolder = new GameObject("MAP INTERACTION TEST / hide shove body") { hideFlags = HideFlags.DontSave };
        roots.Add(shoveHolder);
        var shoveBody = shoveHolder.AddComponent<CharacterController>();
        shoveBody.height = ModuleUnits.PlayerHeight;
        shoveBody.radius = ModuleUnits.PlayerRadius;
        shoveBody.center = new Vector3(0f, ModuleUnits.PlayerHeight * .5f, 0f);
        shoveBody.stepOffset = .3f;
        shoveBody.skinWidth = .03f;
        shoveBody.enabled = false;
        var shoved = new List<string>();
        var offered = 0;
        var movedOut = 0;
        foreach (var s in spots)
        {
            if (s.Planned) continue;
            offered++;
            var feet = FrontRooms3DGame.HideExitFeet(s, shoveBody.skinWidth, shoveBody, world);
            if ((feet - FrontRooms3DGame.HideStandFeet(s, shoveBody.skinWidth)).sqrMagnitude > 1e-6f) movedOut++;
            shoveBody.enabled = false;
            shoveHolder.transform.position = feet;
            shoveBody.enabled = true;
            Physics.SyncTransforms();
            shoveBody.Move(Vector3.up * (-9.81f / 30f / 30f));
            var moved = (shoveHolder.transform.position - feet).magnitude;
            if (moved > .001f) shoved.Add(s + ": " + (moved * 1000f).ToString("0", inv) + " mm");
        }
        shoveBody.enabled = false;
        shoveHolder.transform.position = new Vector3(0f, -900f, 0f);
        Physics.SyncTransforms();
        Check(offered > 0 && shoved.Count == 0, label + "no way out of the " + offered + " offered spots ends in a shove of the player's controller ("
            + movedOut + " end beside their stand point, where it does not fit)" + (shoved.Count > 0 ? ": " + string.Join("; ", shoved.Take(6).ToArray()) : ""));

        // 1d. The walk in (12-19, the clip review): at every desk HIDE is offered at (FrontRooms3DGame.HideSpotOffered) the walk in ends
        // (FrontRooms3DGame.HideEntryFeet) in the stand point's cell, where the player's controller fits (FrontRoomsHideSpots.ControllerClear)
        // and from whose standing eye the eye's path in, sampled every 1/240 of the crawl, keeps 0.0966 m from every collider. A desk
        // with no such end is not offered but stays a spot: the spots are the read's, as check 0 compares them.
        var walkBad = new List<string>();
        var walkRefused = new List<string>();
        var walkOffered = 0;
        var walkMoved = 0;
        foreach (var s in desks)
        {
            string why;
            if (!FrontRooms3DGame.HideSpotOffered(s, shoveBody.skinWidth, null, world, out why))
            {
                walkRefused.Add("spot " + s.Id + " (" + why + ")");
                continue;
            }
            walkOffered++;
            var entry = FrontRooms3DGame.HideEntryFeet(s, shoveBody.skinWidth, null, world);
            if ((entry - FrontRooms3DGame.HideStandFeet(s, shoveBody.skinWidth)).sqrMagnitude > 1e-6f) walkMoved++;
            if (world.CellOf(entry) != s.StandCell) walkBad.Add(s + ": out of the stand point's cell");
            else if (!FrontRoomsHideSpots.ControllerClear(entry - Vector3.up * shoveBody.skinWidth, shoveBody.skinWidth, null)) walkBad.Add(s + ": the controller does not fit");
            else if (!HidePathClear(s, entry)) walkBad.Add(s + ": the eye path meets a collider");
        }
        Check(desks.Count > 0 && walkOffered > 0 && walkBad.Count == 0 && walkOffered + walkRefused.Count == desks.Count && desks.All(s => spots.Contains(s)),
            label + "walk-in clear: HIDE is offered at " + walkOffered + " of the " + desks.Count + " desk spots, each walk in ending clear for the controller and the eye's path ("
            + walkMoved + " beside or past their stand point); " + walkRefused.Count + " not offered and kept as spots" + (walkRefused.Count > 0 ? " (" + string.Join("; ", walkRefused.Take(4).ToArray()) + ")" : "")
            + (walkBad.Count > 0 ? ": " + string.Join("; ", walkBad.Take(6).ToArray()) : ""));

        // 1e. Where the Relay stands to look in and pull someone out (FrontRoomsHideSpots.RelayAnchor, the clip review's F9): its body (a
        // 0.30 m capsule from 0.40 to 1.95 m) clear there, on built floor beside the stand point, at least 1.00 m in front of the spot;
        // where none of its places is clear, the stand point as before (counted: a desk's chair in front of it).
        var anchorBad = new List<string>();
        var anchorKept = new List<string>();
        var anchored = 0;
        // with room for its boots and shins too (1.24 m across, 1.02 m along its facing: fk/footprint.py), out of the panels beside it
        var stanceClear = 0;
        foreach (var s in desks.Concat(spots.Where(x => x.Closet != null)))
        {
            var a = FrontRoomsHideSpots.RelayAnchor(s, world);
            if ((a - s.StandPoint).sqrMagnitude < 1e-8f) { anchorKept.Add(s.ToString()); continue; }
            anchored++;
            var front = s.Closet != null ? s.Doorway.position : s.HidePoint + s.Out * s.FrontOut;
            if (Vector3.Dot(a - front, s.Out) < .999f) anchorBad.Add(s + ": " + Vector3.Dot(a - front, s.Out).ToString("0.00", inv) + " m out");
            else if (!world.IsBuilt(world.CellOf(a))) anchorBad.Add(s + ": off the map");
            else if (Physics.CheckCapsule(a + Vector3.up * .7f, a + Vector3.up * 1.65f, .3f, ~0, QueryTriggerInteraction.Ignore)) anchorBad.Add(s + ": not clear");
            var toward = s.HidePoint - a;
            toward.y = 0f;
            var stand = Quaternion.LookRotation(toward, Vector3.up);
            if (!Physics.CheckBox(a + stand * new Vector3(0f, .35f, -.03f), new Vector3(.62f, .28f, .51f), stand, ~0, QueryTriggerInteraction.Ignore)) stanceClear++;
        }
        Check(anchored > 0 && anchorBad.Count == 0, label + "the Relay's place in front of a desk or a closet is clear and 1.00 m out or more at " + anchored + " of " + (anchored + anchorKept.Count)
            + " (room for its stance too at " + stanceClear + ")"
            + "; the stand point kept at " + anchorKept.Count + (anchorKept.Count > 0 ? " (" + string.Join("; ", anchorKept.Take(3).ToArray()) + ")" : "")
            + (anchorBad.Count > 0 ? ": " + string.Join("; ", anchorBad.Take(6).ToArray()) : ""));

        // 2. A desk's spot: the hidden feet inside the desk's box (its knee space), the stand point in front of it, out of the box, the way out from one to the other.
        //    Since D-B (12-19: the feet at the knee's open end, FrontRoomsHideDress.OfficeDeskHideEye) a stand try on the pedestal side
        //    runs up to 35 degrees off Out from the feet, so "in front" is a depth, as the closets' depthOk: at least 0.5 m out along Out
        //    (D-B's nearest try is 0.871 m out).
        var badDesk = new List<string>();
        var blocked = 0;
        foreach (var s in desks)
        {
            var hide = s.HidePoint + Vector3.up * .2f;
            var stand = s.StandPoint + Vector3.up * .2f;
            var outward = new Vector3(s.StandPoint.x - s.HidePoint.x, 0f, s.StandPoint.z - s.HidePoint.z);
            if (!s.AimBox.Contains(hide) || s.AimBox.Contains(stand) || Vector3.Dot(outward, s.Out) < .5f) badDesk.Add(s.ToString());
            if (s.Source.Contains("blocked")) blocked++;
        }
        var undressed = 0;
        foreach (var c in chunks)
        {
            var root = world.ChunkRoot(c);
            if (root == null) continue;
            foreach (var tr in root.GetComponentsInChildren<Transform>(true))
                if (tr.name == FrontRoomsHideSpots.DeskKit && Vector3.Dot(tr.up, Vector3.up) >= .9f && !FrontRoomsHideDress.KneeOf(tr).HasValue) undressed++;
        }
        Check(desks.Count > 0 && badDesk.Count == 0 && desks.Count <= desksSeen && undressed == 0,
            label + "each desk spot hides the feet in the desk's box and stands at least 0.5 m out in front of it (" + desks.Count + " spots, " + blocked
            + " with every stand point tried blocked, kept); every upright desk's knee cleared by the dressing (" + undressed + " not)"
            + (badDesk.Count > 0 ? ": " + string.Join("; ", badDesk.Take(6).ToArray()) : ""));

        // 3. Enough in each Office zone for a player under pressure: most of an Office zone's cells lie within 5 cells (15 m) of walking
        //    of a spot's stand point, and the spots per Office zone.
        var officeCells = new List<GridCoord>();
        var perZone = new Dictionary<GridCoord, int>();
        foreach (var c in chunks)
        {
            MapChunk data;
            if (world.Cache == null || !world.Cache.TryGetGenerated(c, out data) || data == null) continue;
            for (var j = 0; j < MapGrid.ChunkCells; j++)
            for (var i = 0; i < MapGrid.ChunkCells; i++)
            {
                var cell = data.Cell(i, j);
                if (!world.IsBuilt(cell) || world.InStartArea(cell) || world.InStairwell(cell)) continue;
                var zone = world.Cache.Generator.ZoneOf(cell);
                if (zone.theme != ZoneTheme.Office) continue;
                officeCells.Add(cell);
                if (!perZone.ContainsKey(zone.id)) perZone[zone.id] = 0;
            }
        }
        foreach (var s in spots)
        {
            var zone = world.Cache.Generator.ZoneOf(s.Cell);
            if (zone.theme == ZoneTheme.Office && perZone.ContainsKey(zone.id)) perZone[zone.id] = perZone[zone.id] + 1;
        }
        // Walking from every stand point at once (open ways and doors, never a wall or a pane), 5 cells out: with the planned closets
        // (as once dressed), and with the spots in use today.
        var reach = HideReach(world, spots, 5);
        var reachLive = HideReach(world, withoutClosets, 5);
        var covered = officeCells.Count(cell => reach.ContainsKey(cell));
        var coveredLive = officeCells.Count(cell => reachLive.ContainsKey(cell));
        var share = officeCells.Count > 0 ? covered / (float)officeCells.Count : 0f;
        var shareLive = officeCells.Count > 0 ? coveredLive / (float)officeCells.Count : 0f;
        var counts = perZone.Values.OrderBy(v => v).ToList();
        var empty = perZone.Count(p => p.Value == 0);
        Check(officeCells.Count > 0 && share >= .75f,
            label + "an Office zone's cells within 5 cells of walking of a spot: " + covered + " of " + officeCells.Count + " (" + (share * 100f).ToString("0", inv) + " %, at least 75 %, with the "
            + closets.Count + " office closets built; " + (shareLive * 100f).ToString("0", inv) + " % with the desks and storage corners alone); "
            + perZone.Count + " Office zones in reach, spots per zone " + (counts.Count > 0 ? counts[0] + " to " + counts[counts.Count - 1] + " (median " + counts[counts.Count / 2] + ")" : "none")
            + ", " + empty + " with none (an Office zone with no furnished room has no desk)");

        // 4. Storage rooms: one back corner each where a clear one stands, facing into the room.
        var badCorner = corners.Where(s => s.Kind != FrontRoomsHideKind.Closet || (s.StandPoint - s.HidePoint).magnitude < .9f || !world.IsBuilt(s.StandCell)).Select(s => s.ToString()).ToList();
        Check(corners.Count <= storageRooms && badCorner.Count == 0 && (storageRooms == 0 || corners.Count > 0),
            label + corners.Count + " storage corners for " + storageRooms + " storage rooms (at most one each; at least one when any is built)"
            + (badCorner.Count > 0 ? ": " + string.Join("; ", badCorner.ToArray()) : ""));

        // 5. The office closets, built: in an Office cell with no door, arch or window side, at most MaxClosetsPerChunk a chunk, the door ajar
        //    at rest, the hidden feet inside it, nothing but its own parts in its volume, the stand point clear (of all but the closet).
        var badCloset = new List<string>();
        var perChunk = new Dictionary<GridCoord, int>();
        foreach (var s in closets)
        {
            var zone = world.Cache.Generator.ZoneOf(s.StandCell);
            var doorway = false;
            foreach (var st in Steps)
            {
                var edge = world.EffectiveEdge(s.StandCell, s.StandCell + st);
                doorway |= edge == EdgeKind.Door || edge == EdgeKind.Arch || edge == EdgeKind.Window;
            }
            var own = s.Closet.transform;
            var blockers = Physics.OverlapBox(s.AimBox.center, s.AimBox.extents - new Vector3(.05f, .05f, .05f), Quaternion.identity, ~0, QueryTriggerInteraction.Ignore)
                .Where(col => !col.transform.IsChildOf(own)).ToArray();
            var standBlockers = Physics.OverlapCapsule(s.StandPoint + Vector3.up * .35f, s.StandPoint + Vector3.up * 1.45f, .27f, ~0, QueryTriggerInteraction.Ignore)
                .Where(col => !col.transform.IsChildOf(own)).ToArray();
            var inside = s.Closet.Inner.Contains(own.InverseTransformPoint(s.HidePoint + Vector3.up * .3f));
            var ajar = Mathf.Abs(s.Closet.Open01 - FrontRoomsHideCloset.DefaultOpen) < .01f;
            var depthOk = Vector3.Dot(s.StandPoint - s.HidePoint, s.Out) > .5f;
            if (zone.theme != ZoneTheme.Office || doorway || blockers.Length > 0 || standBlockers.Length > 0 || !inside || !ajar || !depthOk || s.Kind != FrontRoomsHideKind.Closet)
                badCloset.Add(s + (zone.theme != ZoneTheme.Office ? " not Office" : "") + (doorway ? " doorway" : "") + (blockers.Length > 0 ? " blocked by " + blockers[0].name : "")
                    + (standBlockers.Length > 0 ? " stand blocked by " + standBlockers[0].name : "") + (!inside ? " feet outside" : "") + (!ajar ? " door at " + s.Closet.Open01.ToString("0.00", inv) : "")
                    + (!depthOk ? " faces in" : ""));
            var chunk = MapGrid.ChunkOf(s.StandCell);
            int n;
            perChunk.TryGetValue(chunk, out n);
            perChunk[chunk] = n + 1;
        }
        var crowded = perChunk.Count(p => p.Value > FrontRoomsHideSpots.MaxClosetsPerChunk);
        Check(badCloset.Count == 0 && crowded == 0,
            label + closets.Count + " office closets built in " + perChunk.Count + " chunks (at most " + FrontRoomsHideSpots.MaxClosetsPerChunk + " a chunk), each in an Office cell with no doorway side, its "
            + FrontRoomsHideSpots.ClosetWidth.ToString("0.0", inv) + " x " + FrontRoomsHideSpots.ClosetHeight.ToString("0.0", inv) + " x " + FrontRoomsHideSpots.ClosetDepth.ToString("0.0", inv)
            + " m volume holding only its own parts, the door ajar, the hidden feet inside, the stand point " + FrontRoomsHideSpots.ClosetStandOut.ToString("0.0", inv)
            + " m out and clear, facing out of its wall" + (badCloset.Count > 0 ? ": " + string.Join("; ", badCloset.Take(6).ToArray()) : ""));

        // 6. Reading a chunk again gives the same spots at the same points and builds no closet twice (a chunk read again keeps its own).
        var closetsBefore = chunks.Sum(c => world.ChunkRoot(c) != null ? world.ChunkRoot(c).GetComponentsInChildren<FrontRoomsHideCloset>(true).Length : 0);
        Physics.SyncTransforms();
        var again = new List<FrontRoomsHideSpot>();
        var againId = 0;
        foreach (var c in chunks)
        {
            var root = world.ChunkRoot(c);
            if (root != null) FrontRoomsHideSpots.Read(world, c, root, again, ref againId);
        }
        var closetsAfter = chunks.Sum(c => world.ChunkRoot(c) != null ? world.ChunkRoot(c).GetComponentsInChildren<FrontRoomsHideCloset>(true).Length : 0);
        var firstPoints = spots.Select(s => s.Kind + " " + s.HidePoint.x.ToString("0.000", inv) + " " + s.HidePoint.z.ToString("0.000", inv)).OrderBy(x => x).ToList();
        var againPoints = again.Select(s => s.Kind + " " + s.HidePoint.x.ToString("0.000", inv) + " " + s.HidePoint.z.ToString("0.000", inv)).OrderBy(x => x).ToList();
        var same = firstPoints.SequenceEqual(againPoints) && closetsAfter == closetsBefore;
        Check(same, label + "a second read is the same " + spots.Count + " spots, point for point (" + again.Count + " read), and builds no closet twice ("
            + closetsBefore + " closets before, " + closetsAfter + " after)");

        // 7. A lesson closet (FrontRoomsHideSpots.MarkLesson, 12-18: floor 1's reception, the tutorial line's S3): marked, a closet is a
        // lesson spot where it stands, the same spot while it stands, gone with it. (Its one rule of its own, the station, is the first
        // room's to check: the station stands only on a played floor.)
        var lessonCell = default(GridCoord);
        var lessonFound = false;
        foreach (var c in chunks)
        {
            for (var j = 0; j < MapGrid.ChunkCells && !lessonFound; j++)
            for (var i = 0; i < MapGrid.ChunkCells && !lessonFound; i++)
            {
                var lessonA = new GridCoord(c.x * MapGrid.ChunkCells + i, c.y * MapGrid.ChunkCells + j);
                if (!HideLessonCellOk(world, lessonA)) continue;
                lessonCell = lessonA;
                lessonFound = true;
            }
            if (lessonFound) break;
        }
        var lessonOk = false;
        var lessonText = "no plain built cell";
        if (lessonFound)
        {
            var lessonHolder = new GameObject("hide lesson test");
            lessonHolder.transform.SetParent(world.transform, false);
            var lessonPose = new Pose(world.CellCenter(lessonCell), Quaternion.LookRotation(Vector3.right, Vector3.up));
            var lessonCloset = FrontRoomsHideDress.Closet(lessonHolder.transform, lessonPose, FrontRoomsHideSpots.ClosetWidth, FrontRoomsHideSpots.ClosetHeight,
                FrontRoomsHideSpots.ClosetDepth);
            var lessonMarked = new List<FrontRoomsHideSpot>();
            var lessonId = 9100;
            var lessonBefore = FrontRoomsHideSpots.SyncLessonSpots(world, lessonMarked, ref lessonId);
            FrontRoomsHideSpots.MarkLesson(lessonCloset);
            var lessonAdded = FrontRoomsHideSpots.SyncLessonSpots(world, lessonMarked, ref lessonId);
            var lessonOffered = !lessonBefore && lessonAdded && lessonMarked.Count == 1 && lessonMarked[0].Lesson && lessonMarked[0].Closet == lessonCloset
                && FrontRoomsHideSpots.Allowed(world, lessonMarked[0], out _);
            var lessonFirst = lessonMarked.Count == 1 ? lessonMarked[0] : null;
            var lessonAgain = FrontRoomsHideSpots.SyncLessonSpots(world, lessonMarked, ref lessonId);
            var lessonKept = !lessonAgain && lessonMarked.Count == 1 && lessonMarked[0] == lessonFirst;
            UnityEngine.Object.DestroyImmediate(lessonHolder);
            var lessonRemoved = FrontRoomsHideSpots.SyncLessonSpots(world, lessonMarked, ref lessonId);
            lessonOk = lessonOffered && lessonKept && lessonRemoved && lessonMarked.Count == 0;
            lessonText = "unmarked none (" + !lessonBefore + "), marked offered (" + (lessonOffered ? "a lesson spot" : "no") + "), the same spot kept ("
                + lessonKept + "), gone with the closet (" + lessonMarked.Count + " left)";
        }
        Check(lessonOk, label + "a lesson closet (MarkLesson): " + lessonText);
    }

    // Cells within maxDepth of walking (open ways and doors, never a wall or a pane) of any spot's stand point.
    static Dictionary<GridCoord, int> HideReach(FrontRoomsMapWorld world, List<FrontRoomsHideSpot> from, int maxDepth)
    {
        var reach = new Dictionary<GridCoord, int>();
        var queue = new Queue<GridCoord>();
        foreach (var s in from)
            if (!reach.ContainsKey(s.StandCell)) { reach[s.StandCell] = 0; queue.Enqueue(s.StandCell); }
        while (queue.Count > 0)
        {
            var cell = queue.Dequeue();
            if (reach[cell] >= maxDepth) continue;
            foreach (var st in Steps)
            {
                var n = cell + st;
                if (reach.ContainsKey(n) || !world.IsBuilt(n)) continue;
                var passage = world.PassageBetween(cell, n);
                if (passage == FrontRoomsMapWorld.Passage.Wall || passage == FrontRoomsMapWorld.Passage.Glass) continue;
                reach[n] = reach[cell] + 1;
                queue.Enqueue(n);
            }
        }
        return reach;
    }

    // The eye's path into a spot from a walk-in end (its standing eye: the feet, raised by the skin, then PlayerEye), sampled every
    // 1/240 of the crawl (FrontRooms3DGame.HideEyeAt): nothing within 0.0966 m of any sample (every layer, triggers ignored).
    static bool HidePathClear(FrontRoomsHideSpot s, Vector3 entryFeet)
    {
        var standEye = entryFeet + Vector3.up * ModuleUnits.PlayerEye;
        var hideEye = s.HidePoint + Vector3.up * s.EyeHeight;
        for (var k = 0; k <= 240; k++)
            if (Physics.CheckSphere(FrontRooms3DGame.HideEyeAt(s, standEye, hideEye, k / 240f), .0966f, ~0, QueryTriggerInteraction.Ignore)) return false;
        return true;
    }

    // F7 (D4 i), 12-19: a renderer of the desk's station (its parent's, as the dressing and the read search) that is not the desk's own
    // holds a point of its knee (desk-local: a 5 x 3 x 5 grid 0.05 m inside the knee's sides, 0.10 to 0.60 m up): something drawn stands in it.
    static bool HideKneeHolds(Transform desk)
    {
        var station = desk.parent;
        if (station == null) return false;
        var knee = FrontRoomsHideDress.OfficeDeskKnee;
        var drawn = station.GetComponentsInChildren<Renderer>(false).Where(r => r.enabled && !r.transform.IsChildOf(desk)).ToArray();
        for (var i = 0; i < 5; i++)
        for (var j = 0; j < 3; j++)
        for (var k = 0; k < 5; k++)
        {
            var local = new Vector3(Mathf.Lerp(knee.min.x + .05f, knee.max.x - .05f, i / 4f), Mathf.Lerp(.1f, .6f, j / 2f),
                Mathf.Lerp(knee.min.z + .05f, knee.max.z - .05f, k / 4f));
            var p = desk.TransformPoint(local);
            foreach (var r in drawn)
                if (r.bounds.Contains(p)) return true;
        }
        return false;
    }

    // A plain built cell (no start area, stairwell or station): the placement rows' lesson cell and the Relay rows use it, so it is
    // compiled in every build (12-19: without FRONTROOMS_RELAY_V2 the lesson row could not find it).
    static bool HideCellOk(FrontRoomsMapWorld world, GridCoord c) => world.IsBuilt(c) && !world.InStartArea(c) && !world.InStairwell(c) && !world.InStation(c);

    // A cell for the lesson row's start area: built, plain (no stairwell, station or start area yet) and in no Run! room.
    static bool HideLessonCellOk(FrontRoomsMapWorld world, GridCoord c) => HideCellOk(world, c) && world.RunRoomAt(c) == null;

#if FRONTROOMS_RELAY_V2
    // ---------- The Relay ----------

    // A spot of the tests' own: the stand point at a cell's middle, the hidden feet 0.7 m behind it, the way out along outward.
    static FrontRoomsHideSpot HideTestSpot(FrontRoomsMapWorld world, int id, GridCoord standCell, Vector3 outward)
    {
        outward.y = 0f;
        outward.Normalize();
        var stand = world.CellCenter(standCell);
        var hide = stand - outward * .7f;
        return new FrontRoomsHideSpot(id, FrontRoomsHideKind.Desk, world.CellOf(hide), standCell, stand, hide, outward, FrontRoomsHideSpots.DeskEyeHeight,
            new Bounds(hide + Vector3.up * .4f, new Vector3(1.2f, .8f, 1.2f)), "test");
    }

    static void HideRelayRows(List<GameObject> roots)
    {
        const string label = "hide relay: ";
        var inv = CultureInfo.InvariantCulture;
        var world = World(roots, FrontRoomsLevelProfiles.Resolve(), -483f, "MAP INTERACTION TEST / hide relay");
        world.BuildForCapture();
        Physics.SyncTransforms();
        var body = BodyV3b(roots, "MAP INTERACTION TEST / hide player");
        var spawnCell = world.CellOf(world.SpawnWorldPosition);
        var near = Walk(world, spawnCell, 20).Where(p => HideCellOk(world, p.Key)).OrderBy(p => p.Value).ThenBy(p => p.Key.x).ThenBy(p => p.Key.y).Select(p => p.Key).ToList();
        // A straight run of four open cells (a, a+d, a+2d, a+3d), none excluded, with a clear sight from a's middle to a+2d's: the Relay at
        // one end, the spots further on.
        GridCoord a = default(GridCoord), dir = default(GridCoord);
        var found = false;
        var tried = 0;
        foreach (var c in near)
        {
            foreach (var s in Steps)
            {
                var ok = true;
                for (var k = 1; k <= 3 && ok; k++)
                {
                    var prev = new GridCoord(c.x + s.x * (k - 1), c.y + s.y * (k - 1));
                    var next = new GridCoord(c.x + s.x * k, c.y + s.y * k);
                    ok = HideCellOk(world, next) && world.PassageBetween(prev, next) == FrontRoomsMapWorld.Passage.Open;
                }
                if (!ok) continue;
                // The probe: a Relay at a's middle, its head held forward, sees a player standing at a+2d's middle.
                tried++;
                var probeFeet = world.CellCenter(c);
                var target = world.CellCenter(new GridCoord(c.x + 2 * s.x, c.y + 2 * s.y));
                body.transform.position = target;
                Physics.SyncTransforms();
                var probe = new FrontRoomsMapHunter(world, new FrontRoomsHunterTuning(), body, null, 499);
                probe.DebugPlace(probeFeet, target - probeFeet);
                probe.LookHeldForTools = true;
                probe.Tick(Dt, target, target + Vector3.up * ModuleUnits.PlayerEye, Vector3.forward);
                if (!probe.SeesPlayer) continue;
                a = c;
                dir = s;
                found = true;
                break;
            }
            if (found || tried >= 60) break;
        }
        body.transform.position = Vector3.zero;
        Physics.SyncTransforms();
        if (!found)
        {
            Check(false, label + "no straight run of four open cells with a clear sight near the spawn (" + tried + " tried)");
            return;
        }
        var far = new GridCoord(a.x + 3 * dir.x, a.y + 3 * dir.y);
        var mid = new GridCoord(a.x + 2 * dir.x, a.y + 2 * dir.y);
        var relayFeet = world.CellCenter(a);
        var toSpot = world.CellCenter(far) - relayFeet;
        toSpot.y = 0f;
        // The spot at the far end, its way out toward the Relay.
        var spot = HideTestSpot(world, 1, far, -toSpot);
        var metres = HeardPathV4a(world, world.CellOf(spot.Opening), a, out _);
        var blind = new FrontRoomsHunterTuning { sightRange = 0f };
        var eye = Vector3.up * ModuleUnits.PlayerEye;

        // The hunter ticked with the player hidden in a spot (or at feet, out of it) until a catch or the time runs out.
        System.Func<FrontRoomsMapHunter, FrontRoomsHideSpot, FrontRoomsHidePhase, Vector3, float, System.Func<bool>, int> Run = (h, inSpot, phase, feet, seconds, stop) =>
        {
            var frames = 0;
            for (var t = 0f; t < seconds; t += Dt)
            {
                h.SetHiding(inSpot, phase);
                h.Tick(Dt, feet, feet + eye, Vector3.forward);
                world.TickDoorsForTools(Dt);
                frames++;
                if (stop != null && stop()) break;
            }
            return frames;
        };

        // 1. Heard going in: it hunts to the spot, looks in for HideCheckSeconds and finds the player there, pulls them out for
        //    HidePullOutSeconds (a desk here: 1.6 s), in CheckHide and deaf meanwhile, then the catch (CaughtHow HeardGoingIn since TW10,
        //    12-19 20:25: a heard check's pull-out says why the hide failed; it was Sight before). LEAVE is refused
        //    while it pulls them out (FrontRooms3DGame.HideLeaveOffered).
        {
            var h = new FrontRoomsMapHunter(world, blind, body, null, 501);
            h.DebugPlace(relayFeet);
            h.SetHideSpots(new[] { spot });
            var frames = 0;
            var caught = false;
            var caughtAt = -1;
            var foundAt = -1;
            h.Caught += () => { caught = true; caughtAt = frames; };
            h.HideCheckEnded += (endSpot1, endFound1) => { if (endFound1 && foundAt < 0) foundAt = frames; };
            h.SetHiding(spot, FrontRoomsHidePhase.Entering);
            var heard = h.HideNoise(spot, Mathf.Max(1f, metres * 1.5f));
            var hunted = h.State == HunterState.Hunt && h.HideCheckSpot == spot && h.HideCheckWhy == "heard";
            var checkAt = -1;
            var held = true;
            var noised = false;
            var deaf = false;
            for (var t = 0f; t < 30f && !caught; t += Dt)
            {
                h.SetHiding(spot, t < .6f ? FrontRoomsHidePhase.Entering : FrontRoomsHidePhase.Hidden);
                h.Tick(Dt, spot.HidePoint, spot.HidePoint + Vector3.up * spot.EyeHeight, Vector3.forward);
                world.TickDoorsForTools(Dt);
                frames++;
                if (checkAt < 0 && h.State == HunterState.CheckHide) checkAt = frames;
                if (caught || foundAt < 0) continue;
                held &= h.State == HunterState.CheckHide && h.HidePullSpot == spot && h.HidePullLeft > 0f;
                if (noised) continue;
                // A loud noise right beside it as the pull-out begins: deaf to it.
                noised = true;
                h.Noise(spot.Opening, 30f);
                deaf = h.LastHeard == FrontRoomsRelayHeard.Deaf && h.State == HunterState.CheckHide;
            }
            var lookSeconds = checkAt >= 0 && foundAt >= 0 ? (foundAt - checkAt + 1) * Dt : -1f;
            var pullSeconds = foundAt >= 0 && caughtAt >= 0 ? (caughtAt - foundAt) * Dt : -1f;
            var pullWant = FrontRoomsMapHunter.HidePullOutSeconds(spot);
            var atStand = new Vector2(h.Position.x - spot.StandPoint.x, h.Position.z - spot.StandPoint.z).magnitude;
            // its own place in front of the spot (the clip review's F8, F9)
            var place = FrontRoomsHideSpots.RelayAnchor(spot, world, body);
            var atPlace = new Vector2(h.Position.x - place.x, h.Position.z - place.z).magnitude;
            var leave = FrontRooms3DGame.HideLeaveOffered(FrontRoomsHidePhase.Hidden, false, false) && !FrontRooms3DGame.HideLeaveOffered(FrontRoomsHidePhase.Hidden, false, true);
            Check(heard && hunted && checkAt >= 0 && caught && h.HideCatches == 1 && h.CaughtHow == FrontRoomsCaughtHow.HeardGoingIn && Mathf.Abs(lookSeconds - FrontRoomsMapHunter.HideCheckSeconds) <= 3f * Dt
                && Mathf.Abs(pullSeconds - pullWant) <= 3f * Dt && held && deaf && leave && atStand < 2f && atPlace < .35f,
                label + "heard going in (" + metres.ToString("0.0", inv) + " m of path, loudness x1.5): it hunts to the spot " + hunted + ", looks in for " + lookSeconds.ToString("0.00", inv)
                + " s (" + FrontRoomsMapHunter.HideCheckSeconds.ToString("0.0", inv) + "), " + atStand.ToString("0.0", inv) + " m from the stand point (" + atPlace.ToString("0.00", inv) + " m from its place), finds the player and pulls them out for "
                + pullSeconds.ToString("0.00", inv) + " s (" + pullWant.ToString("0.0", inv) + ", a desk), in CheckHide throughout " + held + ", deaf to a noise beside it " + deaf
                + ", LEAVE refused meanwhile " + leave + ", then the catch " + caught + " (" + h.CaughtHow + "); " + h.LastHideReport);
        }

        // 2. Unheard and unseen going in: safe. No check, no catch, for 20 s hidden.
        {
            var h = new FrontRoomsMapHunter(world, blind, body, null, 503);
            h.DebugPlace(relayFeet);
            h.SetHideSpots(new[] { spot });
            var caught = false;
            h.Caught += () => caught = true;
            h.SetHiding(spot, FrontRoomsHidePhase.Entering);
            var heard = h.HideNoise(spot, Mathf.Max(.5f, metres * .5f));
            var why = h.LastHeard;
            var checks = false;
            Run(h, spot, FrontRoomsHidePhase.Hidden, spot.HidePoint, 20f, () => { checks |= h.State == HunterState.CheckHide; return caught; });
            Check(!heard && why == FrontRoomsRelayHeard.OutOfRange && !checks && !caught && h.HideChecks == 0,
                label + "unheard (loudness x0.5: " + why + ") and unseen going in is safe: no check " + !checks + ", no catch " + !caught + " in 20 s hidden");
        }

        // 3. Heard, but out before the look ends: the check is empty and it leaves (the give-up beat), no catch.
        {
            var h = new FrontRoomsMapHunter(world, blind, body, null, 505);
            h.DebugPlace(relayFeet);
            h.SetHideSpots(new[] { spot });
            var caught = false;
            h.Caught += () => caught = true;
            h.SetHiding(spot, FrontRoomsHidePhase.Entering);
            h.HideNoise(spot, Mathf.Max(1f, metres * 1.5f));
            Run(h, spot, FrontRoomsHidePhase.Hidden, spot.HidePoint, 30f, () => h.State == HunterState.CheckHide);
            var checking = h.State == HunterState.CheckHide;
            var away = FarFeetV3b(world, spot.StandPoint, 24f);
            body.transform.position = away;
            Physics.SyncTransforms();
            Run(h, null, FrontRoomsHidePhase.None, away, 5f, () => caught || h.State != HunterState.CheckHide);
            Check(checking && !caught && h.State == HunterState.Listen && h.HideChecks == 1 && h.HideCatches == 0,
                label + "heard, then out before the look ended: the check was under way " + checking + ", it ends empty in " + h.State + " (the give-up beat), no catch " + !caught + "; " + h.LastHideReport);
            body.transform.position = Vector3.zero;
            Physics.SyncTransforms();
        }

        // 4. Hidden: never seen and never touched, in the open in front of it; the phone up shows the player again.
        {
            var h = new FrontRoomsMapHunter(world, new FrontRoomsHunterTuning(), body, null, 507);
            var feet = world.CellCenter(mid);
            h.DebugPlace(relayFeet, feet - relayFeet);
            h.LookHeldForTools = true;
            var here = HideTestSpot(world, 2, mid, relayFeet - feet);
            h.SetHideSpots(new[] { here });
            body.transform.position = feet;
            Physics.SyncTransforms();
            h.DebugRefreshSight(feet, feet + eye, Vector3.forward);
            h.Tick(Dt, feet, feet + eye, Vector3.forward);
            var seenOpen = h.SeesPlayer;
            h.SetHiding(here, FrontRoomsHidePhase.Hidden);
            var seenHidden = 0;
            var touched = 0;
            for (var k = 0; k < 30; k++)
            {
                h.Tick(Dt, feet, feet + eye, Vector3.forward);
                if (h.SeesPlayer) seenHidden++;
                if (h.TouchingPlayer) touched++;
            }
            var close = new FrontRoomsMapHunter(world, new FrontRoomsHunterTuning(), body, null, 509);
            var closeFeet = feet + (relayFeet - feet).normalized * 1f;
            close.DebugPlace(closeFeet, feet - closeFeet);
            close.LookHeldForTools = true;
            close.SetHideSpots(new[] { here });
            close.SetHiding(here, FrontRoomsHidePhase.Hidden);
            for (var k = 0; k < 30; k++)
            {
                close.Tick(Dt, feet, feet + eye, Vector3.forward);
                if (close.SeesPlayer) seenHidden++;
                if (close.TouchingPlayer) touched++;
            }
            h.HidePhoneUp = true;
            var seenPhone = 0;
            for (var k = 0; k < 6; k++)
            {
                h.SetHiding(here, FrontRoomsHidePhase.Hidden);
                h.Tick(Dt, feet, feet + eye, Vector3.forward);
                if (h.SeesPlayer) seenPhone++;
            }
            Check(seenOpen && seenHidden == 0 && touched == 0 && seenPhone > 0,
                label + "in the open " + (feet - relayFeet).magnitude.ToString("0.0", inv) + " m ahead it sees the player " + seenOpen + "; hidden there, seen " + seenHidden
                + " and touched " + touched + " of 60 ticks (at 6 m and at 1 m); with the phone up, seen again on " + seenPhone + " of 6 ticks");
            body.transform.position = Vector3.zero;
            Physics.SyncTransforms();
        }

        // 5. Seen going in: it comes and checks the spot, and the player there is caught.
        {
            var h = new FrontRoomsMapHunter(world, new FrontRoomsHunterTuning(), body, null, 511);
            var feet = world.CellCenter(mid);
            h.DebugPlace(relayFeet, feet - relayFeet);
            h.LookHeldForTools = true;
            var here = HideTestSpot(world, 3, mid, relayFeet - feet);
            h.SetHideSpots(new[] { here });
            var caught = false;
            h.Caught += () => caught = true;
            body.transform.position = feet;
            Physics.SyncTransforms();
            var seenIn = 0;
            for (var t = 0f; t < .6f; t += Dt)
            {
                h.SetHiding(here, FrontRoomsHidePhase.Entering);
                h.Tick(Dt, feet, feet + eye, Vector3.forward);
                if (h.SeesPlayer) seenIn++;
            }
            h.SetHiding(here, FrontRoomsHidePhase.Hidden);
            var why = h.HideCheckWhy;
            var pending = h.HideCheckSpot == here;
            body.transform.position = Vector3.zero;
            Physics.SyncTransforms();
            var found5 = false;
            h.HideCheckEnded += (endSpot5, endFound5) => found5 |= endFound5;
            Run(h, here, FrontRoomsHidePhase.Hidden, here.HidePoint, 20f, () => caught || found5);
            // Found: the player comes out in its face (the game refuses LEAVE then, and a find as they come out holds them at the stand
            // point): the pull-out neither sees nor touches them, and the catch comes at its end.
            var seenPull = 0;
            Run(h, here, FrontRoomsHidePhase.Leaving, here.StandPoint, 5f, () =>
            {
                if (h.SeesPlayer || h.TouchingPlayer) seenPull++;
                return caught;
            });
            Check(seenIn > 0 && pending && why == "seen" && found5 && seenPull == 0 && caught && h.HideCatches == 1,
                label + "seen going in (" + seenIn + " ticks of the entry in sight): it means to check the spot " + pending + " (" + why + "), finds the player there " + found5
                + ", sees or touches them coming out in its face during the pull-out on " + seenPull + " ticks, and the catch comes at its end " + caught + "; " + h.LastHideReport);
        }

        // 6. A lost chase: with the share at 1 it first checks the spot nearest where it lost the player (the player there is caught); at 0 it never
        //    does; a player in a farther spot is not found by that check, and the full search goes on.
        {
            var lost = world.CellCenter(mid);
            var nearest = HideTestSpot(world, 4, mid, relayFeet - lost);
            var fartherCell = near.FirstOrDefault(c => c != mid && c != a && CellsApartV4a(c, mid) >= 2 && CellsApartV4a(c, mid) <= 3 && HeardPathV4a(world, c, mid, out _) <= 4 * MapGrid.CellSize);
            var farther = HideTestSpot(world, 5, fartherCell, relayFeet - world.CellCenter(fartherCell));
            var both = new[] { farther, nearest };
            int checks1, catches1, checks0, checksFar, catchesFar;
            bool caught1, caught0, caughtFar;
            HunterState afterFar;
            string report1, reportFar;
            LostHideRun(world, body, relayFeet, lost, both, nearest, 1f, Run, 513, out checks1, out catches1, out caught1, out report1, out _);
            LostHideRun(world, body, relayFeet, lost, both, nearest, 0f, Run, 515, out checks0, out _, out caught0, out _, out _);
            LostHideRun(world, body, relayFeet, lost, both, farther, 1f, Run, 517, out checksFar, out catchesFar, out caughtFar, out reportFar, out afterFar);
            Check(fartherCell != default(GridCoord) && checks1 == 1 && catches1 == 1 && caught1 && checks0 == 0 && !caught0 && checksFar == 1 && catchesFar == 0 && !caughtFar
                && afterFar == HunterState.Search,
                label + "a lost chase at " + mid + ": share 1 checks the nearest spot first and catches the player there " + caught1 + " (" + report1 + "); share 0 checks none ("
                + checks0 + " checks, caught " + caught0 + "); the player in a farther spot (" + fartherCell + ") is not found by it (" + checksFar + " check, caught " + caughtFar
                + "), the full search goes on (" + afterFar + "; " + reportFar + ")");
        }

        // 7. Red 12-19, how much it saw before the entry decides. Unseen going in with the meter at HideSuspectMeter or more: it searches the
        //    HideSearchSpots spots nearest where it last saw the player, the nearest first (the player in the nearest is caught; in one past
        //    them, it checks them all and leaves); a glimpse (the meter under it): it walks on.
        {
            var seenAt = world.CellCenter(mid);
            var ring = Walk(world, mid, 4).Where(p => HideCellOk(world, p.Key) && p.Key != a).OrderBy(p => p.Value).ThenBy(p => p.Key.x).ThenBy(p => p.Key.y)
                .Select(p => p.Key).Take(HideSearchSpotsPlusOne).ToList();
            var spots = new List<FrontRoomsHideSpot>();
            for (var i = 0; i < ring.Count; i++) spots.Add(HideTestSpot(world, 20 + i, ring[i], relayFeet - world.CellCenter(ring[i])));
            var enough = spots.Count == HideSearchSpotsPlusOne;
            // The plan as it makes it (it hangs on where it saw them, never on where the player is): first a dry entry.
            var plan = enough ? TierRun(world, body, relayFeet, seenAt, spots, spots[0], .5f, Run, 521).plan : new List<FrontRoomsHideSpot>();
            var outside = spots.FirstOrDefault(s => !plan.Contains(s));
            var first = plan.Count > 0 ? plan[0] : null;
            var inNearest = first != null ? TierRun(world, body, relayFeet, seenAt, spots, first, .5f, Run, 523) : default(TierResult);
            var inOutside = outside != null ? TierRun(world, body, relayFeet, seenAt, spots, outside, .5f, Run, 525) : default(TierResult);
            var glimpse = first != null ? TierRun(world, body, relayFeet, seenAt, spots, first, .2f, Run, 527) : default(TierResult);
            Check(enough && plan.Count == FrontRoomsMapHunter.HideSearchSpots && outside != null
                && inNearest.searches == 1 && inNearest.checks == 1 && inNearest.caught
                && inOutside.searches == 1 && inOutside.checks == FrontRoomsMapHunter.HideSearchSpots && !inOutside.caught && inOutside.after == HunterState.Listen
                && glimpse.searches == 0 && glimpse.checks == 0 && !glimpse.caught,
                label + "an unseen entry after it saw the player (meter 0.50): it searches the " + plan.Count + " spots nearest where it saw them; the player in the nearest is caught "
                + inNearest.caught + " (" + inNearest.checks + " check); in a spot past them, " + inOutside.checks + " checks, caught " + inOutside.caught + ", then it leaves (" + inOutside.after
                + "; " + inOutside.report + "); a glimpse (meter 0.20): " + glimpse.checks + " checks, " + glimpse.searches + " searches, caught " + glimpse.caught + " (" + glimpse.report + ")");

            // TW9: the spots within reach of the player, as the level line's guarantee asks for them: the nearest first, nothing past the reach,
            // the ones HIDE is offered at and no others, and no more than asked for.
            var asked = new FrontRoomsMapHunter(world, new FrontRoomsHunterTuning(), body, null, 529);
            asked.SetHideSpots(spots);
            var feet = spots.Count > 0 ? spots[0].StandPoint : Vector3.zero;
            System.Func<FrontRoomsHideSpot, float> apart = v => new Vector2(v.StandPoint.x - feet.x, v.StandPoint.z - feet.z).magnitude;
            var want = spots.Where(v => apart(v) <= FrontRoomsMapHunter.HideNearMetres && FrontRoomsHideSpots.Allowed(world, v, out _) && FrontRooms3DGame.HideSpotOffered(v, .03f, body, world, out _))
                .OrderBy(apart).ThenBy(v => v.Id).ToList();
            var got = new FrontRoomsHideSpot[8];
            var gotCount = asked.OfferedHideSpotsNear(feet, FrontRoomsMapHunter.HideNearMetres, got);
            var two = new FrontRoomsHideSpot[2];
            var twoCount = asked.OfferedHideSpotsNear(feet, FrontRoomsMapHunter.HideNearMetres, two);
            FrontRoomsHideSpot one, none;
            var anyNear = asked.OfferedHideSpotNear(feet, out one);
            var anyFar = asked.OfferedHideSpotNear(feet + Vector3.up * 6f, out none);
            Check(want.Count > 0 && gotCount == Mathf.Min(8, want.Count) && got.Take(gotCount).SequenceEqual(want.Take(gotCount)) && twoCount == Mathf.Min(2, want.Count)
                && two.Take(twoCount).SequenceEqual(want.Take(twoCount)) && anyNear && one == want[0] && !anyFar && none == null,
                label + "spots within reach (TW9): " + gotCount + " of " + want.Count + " within " + FrontRoomsMapHunter.HideNearMetres.ToString("0", inv) + " m, the nearest first ("
                + string.Join(", ", got.Take(gotCount).Select(v => apart(v).ToString("0.0", inv)).ToArray()) + " m); asked for two, " + twoCount + "; the nearest alone " + (one != null ? one.ToString() : "none")
                + "; from another floor's height " + (none != null ? none.ToString() : "none"));
        }
    }

    const int HideSearchSpotsPlusOne = FrontRoomsMapHunter.HideSearchSpots + 1;

    struct TierResult
    {
        public List<FrontRoomsHideSpot> plan;
        public int searches, checks;
        public bool caught;
        public HunterState after;
        public string report;
    }

    // One entry unseen (blind), the meter read as given, where it last saw the player set; until a catch, it leaves, or 60 s.
    static TierResult TierRun(FrontRoomsMapWorld world, CapsuleCollider body, Vector3 relayFeet, Vector3 seenAt, List<FrontRoomsHideSpot> spots, FrontRoomsHideSpot playerIn, float meter,
        System.Func<FrontRoomsMapHunter, FrontRoomsHideSpot, FrontRoomsHidePhase, Vector3, float, System.Func<bool>, int> run, int seed)
    {
        var h = new FrontRoomsMapHunter(world, new FrontRoomsHunterTuning { sightRange = 0f }, body, null, seed);
        h.DebugPlace(relayFeet);
        h.SetHideSpots(spots);
        h.HideEntryMeterForTools = meter;
        h.DebugLastSeenForTools(seenAt);
        var gotCaught = false;
        h.Caught += () => gotCaught = true;
        run(h, playerIn, FrontRoomsHidePhase.Entering, playerIn.HidePoint, .6f, null);
        h.SetHiding(playerIn, FrontRoomsHidePhase.Hidden);
        var r = new TierResult { plan = h.HideSearchPlan, report = h.LastHideReport };
        var searching = h.HideSearches > 0;
        // A search runs until a catch or it leaves (no check left, nor a walk to one); none, 20 s show it walks on.
        run(h, playerIn, FrontRoomsHidePhase.Hidden, playerIn.HidePoint, searching ? 60f : 20f, () => gotCaught
            || (searching && h.HideCheckSpot == null && h.State != HunterState.CheckHide && h.State != HunterState.Hunt));
        r.searches = h.HideSearches;
        r.checks = h.HideChecks;
        r.caught = gotCaught;
        r.after = h.State;
        if (r.report == null || r.report.Length == 0) r.report = h.LastHideReport;
        else r.report += " | " + h.LastHideReport;
        return r;
    }

    // One lost chase: the Relay locks on at the lost point (blind, so the chase is lost), the player hidden in a spot; until a catch or 30 s.
    static void LostHideRun(FrontRoomsMapWorld world, CapsuleCollider body, Vector3 relayFeet, Vector3 lostAt, FrontRoomsHideSpot[] spots, FrontRoomsHideSpot playerIn, float share,
        System.Func<FrontRoomsMapHunter, FrontRoomsHideSpot, FrontRoomsHidePhase, Vector3, float, System.Func<bool>, int> run, int seed,
        out int checks, out int catches, out bool caught, out string report, out HunterState after)
    {
        var h = new FrontRoomsMapHunter(world, new FrontRoomsHunterTuning { sightRange = 0f }, body, null, seed);
        h.DebugPlace(relayFeet);
        h.SetHideSpots(spots);
        h.HideCheckShareForTools = share;
        var gotCaught = false;
        h.Caught += () => gotCaught = true;
        h.SetHiding(playerIn, FrontRoomsHidePhase.Hidden);
        h.DebugLockOn(lostAt);
        var checkSeen = false;
        var afterCheck = HunterState.Dormant;
        run(h, playerIn, FrontRoomsHidePhase.Hidden, playerIn.HidePoint, 30f, () =>
        {
            if (h.State == HunterState.CheckHide) checkSeen = true;
            else if (checkSeen && afterCheck == HunterState.Dormant) afterCheck = h.State;
            return gotCaught || (checkSeen && afterCheck != HunterState.Dormant);
        });
        checks = h.HideChecks;
        catches = h.HideCatches;
        caught = gotCaught;
        report = h.LastHideReport;
        after = afterCheck;
    }
#endif
}
