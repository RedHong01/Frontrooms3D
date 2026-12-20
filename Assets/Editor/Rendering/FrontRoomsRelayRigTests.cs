using System;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.Linq;
using System.Reflection;
using System.Text;
using UnityEditor;
using UnityEditor.SceneManagement;
using UnityEngine;

/// <summary>
/// Hunter B "Night Shift" rig checks (research/hunter/production_b/10_plan.md section 6, T5 and T6). Edit mode, headless,
/// no menu item and no InitializeOnLoad hook:
///   Unity -batchmode -projectPath <project> -buildTarget OSXUniversal -executeMethod FrontRoomsRelayRigTests.RunBatch -quit [-hbTestOut dir]
/// Default output: <project>/Verification/hunter_b/tests (tests.json, log.txt, lens_series.csv).
///   A1  the public API and every serialised field of FrontRoomsRelayRig as at base 64b9de9c (signatures by reflection)
///   A2  the production body binds: 3 skinned LODs on 36 bones, the Creature_* materials, the last LOD never culled,
///       the 16 primitives kept in the hierarchy and hidden (not destroyed)
///   A3  fallback: useProductionBody off -> no body, the primitives draw again
///   P1  pose envelope (BakeMesh of LOD0): low / std / tall x neck long / face +0.3: the ceiling pin (top within
///       0.05 m under the ceiling), PressesCeiling, the lens height bands
///   D1  door sequence: DoorSqueeze 0 -> 1 -> 0 while walking: door weight 1, phase approaching -> leaving, back to 0
///   C1  the catch (clip pass 12-19): straight at 0.40 / 0.55 / 0.70 / 1.30 m, from the side (45 and 90 deg), in a 2.4 m room
///       and at crouched eyes (0.95 / 0.50 m): the lens >= 0.29 m and every LOD0 vertex >= 0.188 m from the camera (the near
///       rectangle reaches 0.183 m on 32:9 at near 0.06)
///   C2  a camera inside the body (the player standing in it): the body stands off until every LOD0 vertex is >= 0.188 m away
///   P2  the found pull-out never clips (desk with the D-B eye from its place on the eye's line and from 0.60 m beside it, the old
///       closet's yanked leaf, the steel wardrobe as FrontRoomsHideCloset builds it, a storage corner; 2.9 and 2.4 m; the places and
///       targets of FrontRoomsHideSpots.RelayAnchor and FrontRooms3DGame.HidePullTargetFor): every LOD0 vertex >= 0.188 m and every
///       glove vertex >= 0.28 m from the hidden eye, none inside the spot's parts (colliders, the render-only jambs, the wardrobe's
///       doors whole with their louvres), the boots on the floor, the gloves over it, the full reach
///   W1  V3: an arm that would stand in a collider beside it (the yanked leaf by the hanging glove, 2.4 m room) turns off it
///   W3  the same off a wall of the map's one chunk collider, its ceiling leaving the Listen glove on the tile
///   W2  V5d: the stand-back: a partition and a wall ahead, no LOD0 vertex inside them
///   G4  no allocation with every guard working (a near camera, a pull-out, colliders, physics on)
///   K1  a caster chair shoved at 1 m/s rolls 0.2-0.45 m on the carpet and settles; one Pushed, no Bumped
///   K2  shoved at 2 m/s at a wall it stops short of it (never inside), bumps, and rolls back a little
///   K3  the player's controller walking into a chair pushes it ahead, never more than 2 cm inside it
///   K4  the Relay walking into a chair: its legs push it, no leg vertex more than 2 cm inside it
///   K5  the Relay's shove: a chair between it and the spot is swept out of the corridor by the boot on its side (no arm vertex in
///       the chair; the boot at most 5 cm into its coarse box at the base)
///   K6  no allocation while chairs roll, a player pushes and the Relay walks among them
///   L1  photosafety: a hostile 60 s state script: <= 3 transitions (>= 10 % of full) in any sliding 1 s window,
///       for the lens and for the light
///   L2  Reduce Flashing: every swing of 10 % or more lasts >= 0.5 s
///   L3  no radar: the same script with the camera at 2 m and at 30 m gives identical lens and light series
///   L4  steady levels: Listen 0.06 (light off), Walk 0.25 (light on, desktop), Run 1.0 (light on)
///   L5  the shed standby (A97 item 7): InShed lifts Listen's and Search's standby 0.06 -> 0.15 in 0.8 s, back in 1.0 s, never
///       above 0.15, never a transition; Reduce Flashing: every swing a ramp; Walk untouched
///   E1  CeilingBrush: <= 2/s, >= 0.5 s apart, only while pressed and moving (none in Tall, none standing)
///   E2  Squeeze without colliders (the fallback rule): at the start and at each +0.3 of DoorSqueeze
///   E3  Step: alternating feet, at the planted boot, cadence = ground speed / step length
///   G1  no allocation per Tick after the first frames
///   G2  rig tick cost (wall time; compare only relatively when the machine is loaded)
/// Under FRONTROOMS_RELAY_V2 (relay_rig_v2, production_b/20_build.md); without it one check, V0, that none of this compiled:
///   H1  the walk head: the hood on LookPoint, nothing below the neck moves for it
///   H2  the neck's limit: a target right round the body; the map's limit; the top speed
///   H3  no pop: every state change in one run, a continuous head and hood
///   H4  a doorway: the hood comes forward on the door keys' line
///   S1  the square-up: reached in 0.2 s, the hood up, the glove off the tile, the beat over 1.7 s, body turned to the player
///   S2  the square-up inside every ceiling, both necks; the 0.7 m catch's clearance from it
///   S3  the freeze: feet planted mid-stride, a turn stepped
///   S4  the "almost" stop: a share of the pose, the glove where it was, the head tracked, not latched
///   S5  the lens through holds: by state only, 2 m and 30 m alike, a hold changes nothing in it
///   S6  plain Listen does not turn the lens on a viewer it has not noticed (behind it, or through a lite: A42); a hold does
///   G3  no allocation with holds and a target every frame
/// </summary>
public static class FrontRoomsRelayRigTests
{
    const float Dt = 1f / 60f;
    static readonly CultureInfo IC = CultureInfo.InvariantCulture;
    static readonly StringBuilder Log = new StringBuilder();
    sealed class Result { public string name; public bool pass; public string detail; }
    static readonly List<Result> Results = new List<Result>();
    static string outDir;
    static readonly FieldInfo FaceField = typeof(FrontRoomsRelayRig).GetField("faceLift", BindingFlags.NonPublic | BindingFlags.Instance);
    static readonly FieldInfo UseField = typeof(FrontRoomsRelayRig).GetField("useProductionBody", BindingFlags.NonPublic | BindingFlags.Instance);

    public static void RunBatch()
    {
        var args = Environment.GetCommandLineArgs();
        outDir = Path.Combine(Directory.GetParent(Application.dataPath).FullName, "Verification", "hunter_b", "tests");
        for (var i = 0; i < args.Length - 1; i++) if (args[i] == "-hbTestOut") outDir = args[i + 1];
        Directory.CreateDirectory(outDir);
        Results.Clear();
        Log.Length = 0;
        EditorSceneManager.NewScene(NewSceneSetup.EmptyScene, NewSceneMode.Single);
        var reducedBefore = FrontRoomsSettings.ReduceFlashing;
        try
        {
            Run("A1 public API and serialised fields = base 64b9de9c", A1Api);
            Run("A2 the production body binds", A2Bind);
            Run("A3 fallback: useProductionBody off", A3Fallback);
            Run("P1 pose envelope: ceiling pin, PressesCeiling, lens heights", P1Envelope);
            Run("D1 door sequence from DoorSqueeze", D1Door);
            Run("C1 the catch: camera clearance, 0.40-1.30 m, side, 2.4 m room, crouched eyes", C1Catch);
            Run("C2 a camera inside the body: the stand-off", C2Inside);
            Run("P2 the found pull-out never clips (desk, closet, wardrobe, corner; 2.9 / 2.4 m)", P2PullOut);
            Run("W1 an arm off a collider beside it (the yanked leaf, V3)", W1ArmOffLeaf);
            Run("W2 the stand-back from a partition and a wall ahead (V5d)", W2StandBack);
            Run("W3 an arm off a wall of the chunk's collider, the glove still on the tile", W3ChunkWall);
            Run("W4 a closet's door pulled open in front of it swings clear of it", W4DoorSwing);
            Run("W5 walking past a panel's end: no arm in it, no arm jumps", W5PanelEnd);
            Run("W6 the door break: every blow lands on the leaf", W6BreakDoor);
            Run("W7 a catch beside a wall or in a corner: no arm jumps", W7CatchByWall);
            Run("F1 the boots on the carpet at every ceiling, standing and walking", F1Boots);
            Run("G4 no allocation with every guard working", G4AllocGuards);
            Run("K1 a caster chair rolls and stops on the carpet", K1Roll);
            Run("K2 a chair at a wall: stops short, bumps", K2Wall);
            Run("K3 the player's body pushes a chair", K3PlayerPush);
            Run("K4 the Relay's legs push a chair", K4RelayLegs);
            Run("K5 the Relay shoves a chair out of its way", K5Shove);
            Run("K6 no allocation with chairs rolling", K6AllocChairs);
            Run("K7 a door's leaf pushes a chair out of its way", K7Leaf);
            Run("K8 walking along desks into a chair wedged against them", K8Wedged);
            Run("K9 through a doorway with a chair standing in it", K9Doorway);
            Run("L1 photosafety: <= 3 transitions per sliding 1 s", () => L1Photosafe(false));
            Run("L2 Reduce Flashing: swings last >= 0.5 s", () => L1Photosafe(true));
            Run("L3 no radar: camera at 2 m vs 30 m", L3NoRadar);
            Run("L4 steady lens levels and the light", L4Levels);
            Run("L5 the shed standby: 0.06 -> 0.15 in 0.8 s, back in 1.0 s", L5Shed);
            Run("E1 CeilingBrush rate and gating", E1Brush);
            Run("E2 Squeeze: start and every +0.3 (fallback rule)", E2Squeeze);
            Run("E3 Step: alternating, at the boot, cadence from ground speed", E3Step);
            Run("G1 no allocation per Tick", G1Alloc);
            Run("G2 rig tick cost", G2Cost);
#if FRONTROOMS_RELAY_V2
            Run("H1 walk head: hood on LookPoint, body on its heading", H1WalkHead);
            Run("H2 the neck's limit, a target all round", H2Limit);
            Run("H3 no pop across every state change", H3NoPop);
            Run("H4 a doorway: the hood forward on the keys' line", H4Door);
            Run("S1 square-up: pose, glove, beat, the body's turn", S1SquareUp);
            Run("S2 square-up inside every ceiling, the clearance", S2Envelope);
            Run("S3 the freeze: planted mid-stride, a turn stepped", S3Freeze);
            Run("S4 the almost stop", S4Almost);
            Run("S5 the lens through holds: state only", S5Lens);
            Run("S6 no reveal at a viewer it has not noticed", S6Reveal);
            Run("G3 no allocation with holds", G3Alloc);
#else
            Run("V0 define off: no hold API compiled", V0Off);
#endif
        }
        finally
        {
            SetReduced(reducedBefore);
            FrontRoomsRelayBody.ViewerOverride = null;
            FrontRoomsRelayBody.PhysicsInEditMode = false;
        }
        var json = new StringBuilder("{\n \"results\": [\n");
        for (var i = 0; i < Results.Count; i++)
            json.Append("  {\"name\": ").Append(Q(Results[i].name)).Append(", \"pass\": ").Append(Results[i].pass ? "true" : "false")
                .Append(", \"detail\": ").Append(Q(Results[i].detail)).Append(i < Results.Count - 1 ? "},\n" : "}\n");
        json.Append(" ],\n \"passed\": ").Append(Results.Count(r => r.pass)).Append(",\n \"failed\": ").Append(Results.Count(r => !r.pass)).Append("\n}\n");
        File.WriteAllText(Path.Combine(outDir, "tests.json"), json.ToString());
        File.WriteAllText(Path.Combine(outDir, "log.txt"), Log.ToString());
        Debug.Log("[RelayRigTests] DONE " + Results.Count(r => r.pass) + "/" + Results.Count + " passed -> " + outDir);
    }

    static void Run(string name, Func<string> test)
    {
        string detail;
        bool pass;
        try
        {
            detail = test();
            pass = !detail.StartsWith("FAIL", StringComparison.Ordinal);
        }
        catch (Exception e)
        {
            pass = false;
            detail = "FAIL exception " + e.GetType().Name + ": " + e.Message + " " + e.StackTrace;
        }
        ResetShared();
        Results.Add(new Result { name = name, pass = pass, detail = detail });
        Log.AppendLine((pass ? "PASS " : "FAIL ") + name + " :: " + detail);
        Debug.Log("[RelayRigTests] " + (pass ? "PASS " : "FAIL ") + name + " :: " + detail);
    }

    // After every check (the clip pass, 12-19): a check that failed or threw leaves no viewer, physics flag, player or object behind.
    static void ResetShared()
    {
        FrontRoomsRelayBody.ViewerOverride = null;
        FrontRoomsRelayBody.PhysicsInEditMode = false;
        FrontRoomsCasterChair.PlayerOverride = null;
        FrontRoomsCasterChair.PlayerVelocityOverride = null;
        FrontRoomsCasterChair.InEditMode = false;
        foreach (var go in UnityEngine.SceneManagement.SceneManager.GetActiveScene().GetRootGameObjects()) UnityEngine.Object.DestroyImmediate(go);
    }

    static string Q(string s) => "\"" + (s ?? "").Replace("\\", "\\\\").Replace("\"", "\\\"").Replace("\n", " ") + "\"";
    static string F(float v) => v.ToString("0.000", IC);

    static void SetReduced(bool on)
    {
        var m = typeof(FrontRoomsSettings).GetMethod("SetReduceFlashing", BindingFlags.Public | BindingFlags.Static);
        if (m != null) m.Invoke(null, new object[] { on });
    }

    static FrontRoomsRelayRig NewRig(string name = "Hunter")
    {
        var go = new GameObject(name);
        var rig = go.AddComponent<FrontRoomsRelayRig>();
        rig.Configure(FrontRoomsSurfaces.Lit("Relay / body", new Color32(0x2B, 0x29, 0x28, 255)), FrontRoomsSurfaces.Lit("Relay / blank head", new Color32(0xD8, 0xD4, 0xC8, 255)), FrontRoomsSurfaces.Lit("Relay / detail", new Color32(0xA9, 0x9E, 0x78, 255)));
        return rig;
    }

    static FrontRoomsRelayBody BodyOf(FrontRoomsRelayRig rig) => rig.GetComponentInChildren<FrontRoomsRelayBody>(true);

    static void Kill(FrontRoomsRelayRig rig) { if (rig != null) UnityEngine.Object.DestroyImmediate(rig.gameObject); }

    // ------------------------------------------------------------------ A
    static string A1Api()
    {
        var t = typeof(FrontRoomsRelayRig);
        var missing = new List<string>();
        void Need(bool ok, string what) { if (!ok) missing.Add(what); }
        Need(t.IsSealed && t.IsPublic && typeof(MonoBehaviour).IsAssignableFrom(t), "public sealed MonoBehaviour");
        Need(t.GetCustomAttributes(typeof(ExecuteAlways), false).Length == 1, "[ExecuteAlways]");
        var ms = typeof(FrontRoomsRelayRig.MotionState);
        Need(string.Join(",", Enum.GetNames(ms)) == "IdleListen,Walk,Run,BreakDoor,Stagger,Search", "MotionState members in order");
        var pub = BindingFlags.Public | BindingFlags.Instance;
        void Ev(string n, Type type) { var e = t.GetEvent(n, pub); Need(e != null && e.EventHandlerType == type, "event " + n); }
        Ev("Step", typeof(Action<int, Vector3>));
        Ev("CeilingBrush", typeof(Action<Vector3>));
        Ev("Squeeze", typeof(Action<Vector3, float>));
        void Prop(string n, Type type, bool set) { var p = t.GetProperty(n, pub); Need(p != null && p.PropertyType == type && p.CanRead && (!set || (p.SetMethod != null && p.SetMethod.IsPublic)), "property " + n); }
        Prop("RaisesSteps", typeof(bool), false);
        Prop("CeilingHeight", typeof(float), true);
        Prop("DoorSqueeze", typeof(float), true);
        Prop("PressesCeiling", typeof(bool), true);
        foreach (var n in new[] { "Body", "Head", "ArmLeft", "ArmRight", "LegLeft", "LegRight" }) Prop(n, typeof(Transform), false);
        Prop("State", ms, false);
        void Meth(string n, Type ret, params Type[] ps) { var m = t.GetMethod(n, pub, null, ps, null); Need(m != null && m.ReturnType == ret, "method " + n + "(" + string.Join(",", ps.Select(p => p.Name)) + ")"); }
        Meth("SetListenTarget", typeof(void), typeof(Vector3?));
        Meth("DoorBlow", typeof(void), typeof(int), typeof(int));
        Meth("Configure", typeof(void), typeof(Material), typeof(Material), typeof(Material));
        Meth("EnsureRig", typeof(void));
        Meth("TickAnimation", typeof(void), typeof(float), ms, typeof(bool), typeof(float));
        var priv = BindingFlags.NonPublic | BindingFlags.Instance;
        void Field(string n, Type type) { var f = t.GetField(n, priv); Need(f != null && f.FieldType == type && f.GetCustomAttributes(typeof(SerializeField), false).Length == 1, "serialised field " + n); }
        foreach (var n in new[] { "bodyMaterial", "headMaterial", "detailMaterial" }) Field(n, typeof(Material));
        foreach (var n in new[] { "rootBone", "pelvis", "spine", "chest", "neck", "head", "armL", "forearmL", "handL", "armR", "forearmR", "handR", "thighL", "shinL", "footL", "thighR", "shinR", "footR" }) Field(n, typeof(Transform));
        Field("previewState", ms);
        Field("previewSpeed", typeof(float));
        Field("bodyScale", typeof(float));
        var rig = NewRig();
        Need(Mathf.Approximately(rig.CeilingHeight, 2.9f), "CeilingHeight default 2.9");
        Need(rig.RaisesSteps, "RaisesSteps true");
        Kill(rig);
        return missing.Count == 0 ? "all 3 events, 11 properties, 5 methods, 24 serialised fields and the enum match the base" : "FAIL missing/changed: " + string.Join("; ", missing);
    }

    static string A2Bind()
    {
        var rig = NewRig();
        var body = BodyOf(rig);
        if (body == null || !body.Bound) { Kill(rig); return "FAIL no production body (Resources/Creatures/Relay_NightShift + _Poses.json)"; }
        var smr = body.Renderers;
        var issues = new List<string>();
        if (smr.Length != 3) issues.Add(smr.Length + " skinned renderers");
        foreach (var r in smr)
        {
            if (r.bones.Length != 36) issues.Add(r.name + " " + r.bones.Length + " bones");
            var mats = r.sharedMaterials;
            if (mats.Length != 3 || mats[0] == null || mats[0].name != "Creature_TwillSpruce" || mats[1] == null || mats[1].name != "Creature_LensOpal" || mats[2] == null || mats[2].name != "Creature_TapeSilver")
                issues.Add(r.name + " materials " + string.Join(",", mats.Select(m => m != null ? m.name : "null")));
        }
        var lod = body.GetComponentInChildren<LODGroup>(true);
        if (lod == null) issues.Add("no LODGroup");
        else
        {
            var lods = lod.GetLODs();
            if (lods.Length != 3 || lods[lods.Length - 1].screenRelativeTransitionHeight != 0f) issues.Add("LODs " + lods.Length + " last " + (lods.Length > 0 ? F(lods[lods.Length - 1].screenRelativeTransitionHeight) : "-"));
        }
        var prims = rig.GetComponentsInChildren<MeshRenderer>(true).Where(r => r.GetComponentInParent<FrontRoomsRelayBody>() == null).ToArray();
        if (prims.Length != 16) issues.Add(prims.Length + " primitives (want 16 kept)");
        if (prims.Any(r => !r.forceRenderingOff)) issues.Add("a primitive still draws");
        var tris = smr.Where(r => r.name.EndsWith("_LOD0", StringComparison.Ordinal)).Select(r => r.sharedMesh.triangles.Length / 3).FirstOrDefault();
        if (tris > 12000) issues.Add("LOD0 " + tris + " tris > 12k");
        var detail = "3 LODs (LOD0 " + tris + " tris), 36 bones, materials ok, last LOD 0 (never culled), 16 primitives kept and hidden, body scale " + F(body.ModelScale);
        Kill(rig);
        return issues.Count == 0 ? detail : "FAIL " + string.Join("; ", issues);
    }

    static string A3Fallback()
    {
        var rig = NewRig();
        UseField.SetValue(rig, false);
        rig.EnsureRig();
        rig.TickAnimation(Dt, FrontRoomsRelayRig.MotionState.Walk, true, 1f);
        var body = BodyOf(rig);
        var prims = rig.GetComponentsInChildren<MeshRenderer>(true);
        var drawing = prims.Count(r => !r.forceRenderingOff);
        UseField.SetValue(rig, true);
        rig.EnsureRig();
        var back = BodyOf(rig) != null;
        Kill(rig);
        if (body != null) return "FAIL the body stayed with useProductionBody off";
        if (drawing != 16) return "FAIL " + drawing + " of 16 primitives draw";
        return "off: no body, 16 primitives draw; on again: body back " + back;
    }

    // ------------------------------------------------------------------ P / D / C
    static float BakeTop(FrontRoomsRelayBody body, out float minDistTo, Vector3 point)
    {
        var mesh = new Mesh();
        var top = float.MinValue;
        minDistTo = float.MaxValue;
        foreach (var r in body.Renderers)
        {
            if (!r.name.EndsWith("_LOD0", StringComparison.Ordinal)) continue;
            r.BakeMesh(mesh, true);
            var m = r.transform.localToWorldMatrix;
            foreach (var v in mesh.vertices)
            {
                var w = m.MultiplyPoint3x4(v);
                top = Mathf.Max(top, w.y);
                minDistTo = Mathf.Min(minDistTo, (w - point).magnitude);
            }
        }
        UnityEngine.Object.DestroyImmediate(mesh);
        return top;
    }

    static void Settle(FrontRoomsRelayRig rig, float h, float face, FrontRoomsRelayRig.MotionState s, float seconds = 3f)
    {
        FaceField.SetValue(rig, face);
        rig.CeilingHeight = h;
        rig.DoorSqueeze = 0f;
        var n = Mathf.RoundToInt(seconds / Dt);
        for (var i = 0; i < n; i++) rig.TickAnimation(Dt, s, false, 1f);
    }

    static string P1Envelope()
    {
        var rig = NewRig();
        var body = BodyOf(rig);
        if (body == null) { Kill(rig); return "FAIL no body"; }
        var lines = new List<string>();
        var fails = new List<string>();
        // lens height bands: plan section 1.3 (module values) minus the pin (<= 0.12 m)
        var cases = new[] { new[] { 2.4f, 0f, 1.20f, 1.55f }, new[] { 2.4f, 1f, 1.50f, 1.85f }, new[] { 2.9f, 0f, 1.62f, 1.90f }, new[] { 2.9f, 1f, 1.92f, 2.20f }, new[] { 5.4f, 0f, 2.75f, 3.05f } };
        foreach (var c in cases)
        {
            Settle(rig, c[0], c[1], FrontRoomsRelayRig.MotionState.Walk);
            var top = BakeTop(body, out _, Vector3.zero);
            var lens = body.LensWorld.y;
            var pinned = c[0] < 4f;
            var ok = true;
            if (pinned && (top > c[0] + .005f || top < c[0] - .08f)) { ok = false; fails.Add("h " + c[0] + " top " + F(top)); }
            if (pinned != rig.PressesCeiling) { ok = false; fails.Add("h " + c[0] + " PressesCeiling " + rig.PressesCeiling); }
            if (!pinned && (top < 3.10f || top > 3.32f)) { ok = false; fails.Add("tall top " + F(top)); }
            if (lens < c[2] || lens > c[3]) { ok = false; fails.Add("h " + c[0] + " face " + c[1] + " lens " + F(lens)); }
            lines.Add("h " + F(c[0]) + " face " + F(c[1]) + ": top " + F(top) + " (markers " + F(body.Top) + ", pin " + F(body.PinOffset) + "), presses " + rig.PressesCeiling + ", lens " + F(lens) + (ok ? "" : " X"));
        }
        Kill(rig);
        return (fails.Count == 0 ? "" : "FAIL " + string.Join("; ", fails) + " | ") + string.Join(" | ", lines);
    }

    static string D1Door()
    {
        var rig = NewRig();
        var body = BodyOf(rig);
        if (body == null) { Kill(rig); return "FAIL no body"; }
        Settle(rig, 2.9f, 0f, FrontRoomsRelayRig.MotionState.Walk, 1f);
        const float v = 2.6f;
        var s = -1.5f;
        var maxW = 0f;
        var sawApproach = false; var sawLeave = false; var orderOk = true;
        var lastS = -10f;
        while (s < 1.6f)
        {
            s += v * Dt;
            rig.transform.position += rig.transform.forward * v * Dt;
            rig.DoorSqueeze = Mathf.Clamp01(1f - Mathf.Abs(s) / .6f);
            rig.TickAnimation(Dt, FrontRoomsRelayRig.MotionState.Walk, true, 1f);
            maxW = Mathf.Max(maxW, body.DoorWeight);
            if (body.DoorWeight > .5f)
            {
                if (body.DoorPhaseS < 0f) { sawApproach = true; if (sawLeave) orderOk = false; }
                else sawLeave = true;
                if (body.DoorPhaseS < lastS - .05f) orderOk = false;
                lastS = body.DoorPhaseS;
            }
        }
        for (var i = 0; i < 60; i++) { rig.transform.position += rig.transform.forward * v * Dt; rig.DoorSqueeze = 0f; rig.TickAnimation(Dt, FrontRoomsRelayRig.MotionState.Walk, true, 1f); }
        var after = body.DoorWeight;
        Kill(rig);
        var detail = "max door weight " + F(maxW) + ", approaching then leaving " + (sawApproach && sawLeave && orderOk) + ", weight after " + F(after);
        return maxW > .95f && sawApproach && sawLeave && orderOk && after < .05f ? detail : "FAIL " + detail;
    }

    static string C1Catch()
    {
        var lines = new List<string>();
        var fails = new List<string>();
        // h, face, distance, bearing (deg off the facing), eye height
        var cases = new[]
        {
            new[] { 2.9f, 0f, .40f, 0f, 1.62f }, new[] { 2.9f, 0f, .55f, 0f, 1.62f }, new[] { 2.9f, 0f, .70f, 0f, 1.62f }, new[] { 2.9f, 0f, 1.30f, 0f, 1.62f },
            new[] { 2.9f, 1f, .40f, 0f, 1.62f }, new[] { 2.9f, 1f, .70f, 0f, 1.62f }, new[] { 2.9f, 1f, 1.30f, 0f, 1.62f },
            new[] { 2.9f, 0f, .55f, 45f, 1.62f }, new[] { 2.9f, 0f, .70f, 90f, 1.62f }, new[] { 2.9f, 0f, .55f, -90f, 1.62f },
            new[] { 2.4f, 0f, .70f, 0f, 1.62f }, new[] { 2.4f, 0f, .40f, 0f, 1.62f },
            new[] { 2.9f, 0f, .70f, 0f, .95f }, new[] { 2.9f, 0f, .70f, 0f, .50f }, new[] { 2.4f, 0f, .70f, 0f, .95f },
            new[] { 2.4f, 0f, .50f, -45f, 1.62f },
        };
        foreach (var c in cases)
        {
            var rig = NewRig();
            var body = BodyOf(rig);
            var cam = new GameObject("viewer").transform;
            FrontRoomsRelayBody.ViewerOverride = cam;
            rig.transform.SetPositionAndRotation(Vector3.zero, Quaternion.identity);
            var dir = Quaternion.AngleAxis(c[3], Vector3.up) * Vector3.forward;
            cam.position = dir * c[2] + Vector3.up * c[4];
            cam.rotation = Quaternion.LookRotation(-dir);
            Settle(rig, c[0], c[1], FrontRoomsRelayRig.MotionState.Run, 2f);
            BakeTop(body, out var minDist, cam.position);
            var lensDist = Vector3.Distance(body.LensWorld, cam.position);
            // never thrown back further than the near catch needs (0.14 m at most in the FK at 0.40 m and more; past every vertex at
            // once it was 0.90 m for the side catch in a low room)
            var ok = lensDist >= .29f && minDist >= .188f && body.StandOffNow <= .40f;
            var tag = "h " + F(c[0]) + " face " + F(c[1]) + " d " + F(c[2]) + " at " + c[3].ToString("0", IC) + " deg eye " + F(c[4]);
            if (!ok) fails.Add(tag + ": lens " + F(lensDist) + " min vertex " + F(minDist) + " stand-off " + F(body.StandOffNow));
            lines.Add(tag + ": lens " + F(lensDist) + ", nearest " + F(minDist) + ", head push " + F(body.HeadPush) + ", stand-off " + F(body.StandOffNow));
            FrontRoomsRelayBody.ViewerOverride = null;
            UnityEngine.Object.DestroyImmediate(cam.gameObject);
            Kill(rig);
        }
        return (fails.Count == 0 ? "" : "FAIL " + string.Join("; ", fails) + " | ") + string.Join(" | ", lines);
    }

    // ------------------------------------------------------------------ clip pass 12-19 (C2, P2, W1, W2, G4)
    static Mesh clipMesh;
    static readonly List<Vector3> ClipVerts = new List<Vector3>();

    // LOD0 baked to world (as BakeTop), into ClipVerts
    static void BakeWorld(FrontRoomsRelayBody body)
    {
        if (clipMesh == null) clipMesh = new Mesh();
        ClipVerts.Clear();
        foreach (var r in body.Renderers)
        {
            if (!r.name.EndsWith("_LOD0", StringComparison.Ordinal)) continue;
            r.BakeMesh(clipMesh, true);
            var m = r.transform.localToWorldMatrix;
            var vs = clipMesh.vertices;
            for (var i = 0; i < vs.Length; i++) ClipVerts.Add(m.MultiplyPoint3x4(vs[i]));
            return;
        }
    }

    // per LOD0 vertex, its dominant bone's kind: 1 glove (hand, fingers, thumb), 2 leg (thigh, shin, foot, toe), 3 arm (the rest of it), 0 other
    static int[] VertexKinds(FrontRoomsRelayBody body)
    {
        foreach (var r in body.Renderers)
        {
            if (!r.name.EndsWith("_LOD0", StringComparison.Ordinal)) continue;
            var w = r.sharedMesh.boneWeights;
            var bones = r.bones;
            var kinds = new int[w.Length];
            for (var i = 0; i < w.Length; i++)
            {
                var b = w[i].boneIndex0;
                var n = b >= 0 && b < bones.Length && bones[b] != null ? bones[b].name : "";
                if (n.StartsWith("hand_", StringComparison.Ordinal) || n.StartsWith("fingers_", StringComparison.Ordinal) || n.StartsWith("thumb_", StringComparison.Ordinal)) kinds[i] = 1;
                else if (n.StartsWith("thigh_", StringComparison.Ordinal) || n.StartsWith("shin_", StringComparison.Ordinal) || n.StartsWith("foot_", StringComparison.Ordinal) || n.StartsWith("toe_", StringComparison.Ordinal)) kinds[i] = 2;
                else if (n.StartsWith("upperarm_", StringComparison.Ordinal) || n.StartsWith("forearm", StringComparison.Ordinal)) kinds[i] = 3;
            }
            return kinds;
        }
        return new int[0];
    }

    // how deep a world point is inside a box (> 0 inside, metres to its nearest face)
    static float Inside(BoxCollider b, Vector3 w)
    {
        var l = b.transform.InverseTransformPoint(w) - b.center;
        var h = b.size * .5f;
        return Mathf.Min(h.x - Mathf.Abs(l.x), Mathf.Min(h.y - Mathf.Abs(l.y), h.z - Mathf.Abs(l.z)));
    }

    static BoxCollider Box(GameObject root, string name, Vector3 centre, Vector3 size, Quaternion rot, bool collider)
    {
        var go = new GameObject(name);
        go.transform.SetParent(root.transform, false);
        go.transform.SetPositionAndRotation(centre, rot);
        var b = go.AddComponent<BoxCollider>();
        b.size = size;
        b.enabled = collider;   // a render-only part: measured, never seen by the guard
        return b;
    }

    static string C2Inside()
    {
        var lines = new List<string>();
        var fails = new List<string>();
        foreach (var s in new[] { FrontRoomsRelayRig.MotionState.IdleListen, FrontRoomsRelayRig.MotionState.Walk, FrontRoomsRelayRig.MotionState.Search })
        {
            var rig = NewRig();
            var body = BodyOf(rig);
            var cam = new GameObject("viewer").transform;
            FrontRoomsRelayBody.ViewerOverride = cam;
            rig.transform.SetPositionAndRotation(Vector3.zero, Quaternion.identity);
            // the player's eye at the Relay's own feet (r2 2.4: LEAVE into it at the stand point), looking at the spot
            cam.position = new Vector3(0f, 1.65f, .03f);
            cam.rotation = Quaternion.LookRotation(Vector3.forward);
            Settle(rig, 2.9f, 0f, s, 1f);
            BakeTop(body, out var minDist, cam.position);
            var ok = minDist >= .188f;
            if (!ok) fails.Add(s + ": min vertex " + F(minDist));
            lines.Add(s + ": nearest " + F(minDist) + " m, stand-off " + F(body.StandOffNow) + " m");
            FrontRoomsRelayBody.ViewerOverride = null;
            UnityEngine.Object.DestroyImmediate(cam.gameObject);
            Kill(rig);
        }
        return (fails.Count == 0 ? "" : "FAIL " + string.Join("; ", fails) + " | ") + string.Join(" | ", lines);
    }

    sealed class PullCase
    {
        public string name;
        public bool desk;
        public float seconds, h;
        public Vector3 eye, hide, anchor, target;
        public GameObject root;
        public readonly List<BoxCollider> boxes = new List<BoxCollider>();
    }

    // The spots as the clip audit measured them (r2/r3; W/structures_assets/relay_clip/fk/pull.py): world = the spot's own frame.
    static PullCase DeskCase(float h, float aside)
    {
        var c = new PullCase { name = "desk D-B" + (aside != 0f ? " from " + F(aside) + " m beside" : "") + " h " + F(h), desk = true, seconds = 1.6f, h = h };
        c.root = new GameObject("P2 desk");
        var id = Quaternion.identity;
        // Kit_OfficeDesk's parts (FrontRoomsHideDress.PartCentres / PartSizes), the knee opening facing +z
        c.boxes.Add(Box(c.root, "top", new Vector3(0f, .725f, 0f), new Vector3(1.524f, .03f, .762f), id, true));
        c.boxes.Add(Box(c.root, "pedestal", new Vector3(-.492f, .355f, .071f), new Vector3(.38f, .71f, .56f), id, true));
        c.boxes.Add(Box(c.root, "modesty", new Vector3(0f, .496f, -.333f), new Vector3(1.42f, .33f, .02f), id, true));
        foreach (var lx in new[] { .712f, -.712f })
            foreach (var lz in new[] { .331f, -.331f })
                c.boxes.Add(Box(c.root, "leg", new Vector3(lx, .363f, lz), new Vector3(.04f, .71f, .04f), id, true));
        c.boxes.Add(Box(c.root, "apron", new Vector3(.197f, .688f, .327f), new Vector3(.99f, .045f, .025f), id, true));
        c.boxes.Add(Box(c.root, "brace", new Vector3(.20f, .699f, -.002f), new Vector3(.030f, .022f, .6325f), id, true));   // a collider in main since 12-19
        c.boxes.Add(Box(c.root, "cubicle panel", new Vector3(0f, .76f, -.381f - .012f - .02f), new Vector3(5f, 1.52f, .04f), id, true));
        Box(c.root, "floor", new Vector3(0f, -.05f, 0f), new Vector3(10f, .1f, 10f), id, true);
        c.hide = new Vector3(.419f, 0f, .110f);
        c.eye = c.hide + Vector3.up * .50f;
        // FrontRoomsHideSpots.RelayAnchor: 1.00 m in front of the desk's front, on the eye's line or up to 0.60 m beside it;
        // FrontRooms3DGame.HidePullTargetFor: 0.05 m in front of it, 0.40 m up (both the clip review's F6 / F9)
        c.anchor = new Vector3(.419f + aside, 0f, .381f + 1.00f);
        c.target = new Vector3(.419f, .40f, .381f + .05f);
        return c;
    }

    static PullCase ClosetCase(float h)
    {
        var c = new PullCase { name = "closet (leaf 100 deg, F9 1.15 m out, 0.45 m off) h " + F(h), desk = false, seconds = 1.4f, h = h };
        c.root = new GameObject("P2 closet");
        var id = Quaternion.identity;
        // closet-local, +z out of its front toward the room; the hinge on the left as seen from the room (closet-local x -0.31)
        var a = 100f * Mathf.Deg2Rad;
        var d = new Vector3(Mathf.Cos(a), 0f, Mathf.Sin(a));      // the shut leaf runs +x from the hinge; open, it swings out to +z
        var hinge = new Vector3(-.31f, 0f, 0f);
        var leafRot = Quaternion.LookRotation(Vector3.Cross(Vector3.up, d), Vector3.up);
        c.boxes.Add(Box(c.root, "door leaf", hinge + d * .307f + Vector3.up * .985f, new Vector3(.614f, 1.95f, .044f), leafRot, true));
        c.boxes.Add(Box(c.root, "jamb hinge (render only)", new Vector3(-.33f, 1.0f, -.02f), new Vector3(.04f, 2.0f, .06f), id, false));
        c.boxes.Add(Box(c.root, "jamb latch (render only)", new Vector3(.33f, 1.0f, -.02f), new Vector3(.04f, 2.0f, .06f), id, false));
        c.boxes.Add(Box(c.root, "head", new Vector3(0f, 2.0f, -.02f), new Vector3(.80f, .06f, .06f), id, true));
        c.boxes.Add(Box(c.root, "front L", new Vector3(-.55f, 1.0f, -.025f), new Vector3(.40f, 2.0f, .05f), id, true));
        c.boxes.Add(Box(c.root, "front R", new Vector3(.55f, 1.0f, -.025f), new Vector3(.40f, 2.0f, .05f), id, true));
        Box(c.root, "floor", new Vector3(0f, -.05f, 0f), new Vector3(10f, .1f, 10f), id, true);
        c.hide = new Vector3(0f, 0f, -.14f);
        c.eye = c.hide + Vector3.up * .95f;
        c.anchor = new Vector3(.45f, 0f, 1.15f);
        c.target = new Vector3(0f, .65f, .20f);
        return c;
    }

    // The steel wardrobe (Red 12-19 18:37, H-A) as the game has it: FrontRoomsHideCloset's own boxes (both doors, the jambs, head and
    // base, sides, back, top and shelf), its moving door pulled 100 degrees open, the Relay at the first of its places and the hands'
    // target as the game gives them. Its louvres have no collider: each door is measured whole besides, as it is drawn.
    static PullCase WardrobeCase(float h)
    {
        var c = new PullCase { desk = false, seconds = 1.4f, h = h };
        c.root = new GameObject("P2 wardrobe");
        Box(c.root, "floor", new Vector3(0f, -.05f, 0f), new Vector3(10f, .1f, 10f), Quaternion.identity, true);
        var closet = FrontRoomsHideCloset.Build(c.root.transform, Pose.identity);
        closet.SetOpen(1f, 0f);
        foreach (var b in closet.GetComponentsInChildren<BoxCollider>()) if (b.enabled) c.boxes.Add(b);
        c.boxes.Add(WholeDoor(closet.Leaf));
        c.boxes.Add(WholeDoor(closet.transform.Find("leaf fixed")));
        // its hide spot, as FrontRoomsHideSpots.ClosetSpotOf makes it (that one needs a map)
        var cell = new FrontRooms.Map.GridCoord(0, 0);
        var spot = new FrontRoomsHideSpot(0, FrontRoomsHideKind.Closet, cell, cell, Vector3.forward * FrontRoomsHideSpots.ClosetStandOut, closet.HideLocal, Vector3.forward,
            FrontRoomsHideSpots.ClosetEyeHeight, new Bounds(Vector3.up, Vector3.one * 2f), "P2 wardrobe", false, Pose.identity, closet);
        c.hide = spot.HidePoint;
        c.eye = c.hide + Vector3.up * spot.EyeHeight;
        c.anchor = FrontRoomsHideSpots.RelayAnchor(spot);
        c.target = FrontRooms3DGame.HidePullTargetFor(spot);
        c.name = "steel wardrobe (its door 100 deg, the Relay at x " + F(c.anchor.x) + " z " + F(c.anchor.z) + ", the hands to x " + F(c.target.x) + " z " + F(c.target.z) + ") h " + F(h);
        return c;
    }

    // A wardrobe's door whole, as it is drawn (its louvres have no collider): measured, never seen by a guard. It turns with the door.
    static BoxCollider WholeDoor(Transform door)
    {
        var low = Vector3.one * 9f;
        var high = -low;
        foreach (var b in door.GetComponents<BoxCollider>())
        {
            low = Vector3.Min(low, b.center - b.size * .5f);
            high = Vector3.Max(high, b.center + b.size * .5f);
        }
        return Box(door.gameObject, door.name + " whole", door.TransformPoint((low + high) * .5f), high - low, door.rotation, false);
    }

    static PullCase CornerCase(float h)
    {
        var c = new PullCase { name = "storage corner h " + F(h), desk = false, seconds = 1.4f, h = h };
        c.root = new GameObject("P2 corner");
        var id = Quaternion.identity;
        c.boxes.Add(Box(c.root, "wall x", new Vector3(-.05f, 1.4f, 1.5f), new Vector3(.1f, 2.8f, 3f), id, true));
        c.boxes.Add(Box(c.root, "wall z", new Vector3(1.5f, 1.4f, -.05f), new Vector3(3f, 2.8f, .1f), id, true));
        Box(c.root, "floor", new Vector3(0f, -.05f, 0f), new Vector3(10f, .1f, 10f), id, true);
        var o = new Vector3(1f, 0f, 1f).normalized;
        c.hide = new Vector3(.55f, 0f, .55f);
        c.eye = c.hide + Vector3.up * .95f;
        c.anchor = c.hide + o * 1.10f;
        c.target = c.hide + o * .35f + Vector3.up * .55f;
        return c;
    }

    static string P2PullOut()
    {
        var lines = new List<string>();
        var fails = new List<string>();
        var cases = new List<Func<PullCase>> { () => DeskCase(2.9f, 0f), () => DeskCase(2.4f, 0f), () => DeskCase(2.3f, .40f), () => DeskCase(2.9f, -.60f), () => DeskCase(2.9f, .60f), () => ClosetCase(2.9f), () => ClosetCase(2.4f),
            () => WardrobeCase(2.9f), () => WardrobeCase(2.4f), () => CornerCase(2.9f) };
        FrontRoomsRelayBody.PhysicsInEditMode = true;
        try
        {
            foreach (var make in cases)
            {
                var c = make();
                Physics.SyncTransforms();
                var rig = NewRig();
                var body = BodyOf(rig);
                var kinds = VertexKinds(body);
                var cam = new GameObject("viewer").transform;
                FrontRoomsRelayBody.ViewerOverride = cam;
                var face = c.hide - c.anchor;
                face.y = 0f;
                rig.transform.SetPositionAndRotation(c.anchor, Quaternion.LookRotation(face));
                cam.position = c.eye;
                cam.rotation = Quaternion.LookRotation(-face);
                rig.PullOut = -1f;
                Settle(rig, c.h, 0f, FrontRoomsRelayRig.MotionState.IdleListen, 1f);
                float near = 9f, nearGlove = 9f, deepest = -9f, feet = 9f, gloveLow = 9f, keptL = 1f, keptR = 1f;
                float nearU = 0f, gloveU = 0f, deepU = 0f;
                float offL = 9f, offR = 9f, upL = 0f, upR = 0f;   // at the grab: each hand from where it reaches (PullSide to its side), and its height
                var deepName = "-";
                var n = Mathf.RoundToInt(c.seconds / Dt);
                for (var i = 0; i <= n; i++)
                {
                    var u = i / (float)n;
                    rig.PullOut = u;
                    rig.PullLow = c.desk;
                    rig.PullTarget = c.target;
                    rig.TickAnimation(Dt, FrontRoomsRelayRig.MotionState.IdleListen, false, 1f);
                    // at the opening from the grab on (u 0.30): before it the hanging arm may touch an open leaf beside it
                    if (u >= .30f) { keptL = Mathf.Min(keptL, body.PullReachLeft); keptR = Mathf.Min(keptR, body.PullReachRight); }
                    if (u >= .28f && u <= .44f)
                    {
                        var across = rig.transform.right * FrontRoomsRelayBody.PullSide;
                        var hl = rig.transform.TransformPoint(body.BoneModel("hand_L"));
                        var hr = rig.transform.TransformPoint(body.BoneModel("hand_R"));
                        var dl = Vector3.Distance(hl, c.target - across);
                        var dr = Vector3.Distance(hr, c.target + across);
                        if (dl < offL) { offL = dl; upL = hl.y; }
                        if (dr < offR) { offR = dr; upR = hr.y; }
                    }
                    if (i % 2 != 0 && i != n) continue;
                    BakeWorld(body);
                    for (var v = 0; v < ClipVerts.Count; v++)
                    {
                        var w = ClipVerts[v];
                        var k = v < kinds.Length ? kinds[v] : 0;
                        var d = (w - c.eye).magnitude;
                        if (d < near) { near = d; nearU = u; }
                        if (k == 1 && d < nearGlove) { nearGlove = d; gloveU = u; }
                        if (k == 2) feet = Mathf.Min(feet, w.y);
                        if (k == 1) gloveLow = Mathf.Min(gloveLow, w.y);
                        foreach (var b in c.boxes)
                        {
                            var dep = Inside(b, w);
                            if (dep > deepest) { deepest = dep; deepU = u; deepName = b.name; }
                        }
                    }
                }
                // the hands really get there: within 0.36 m of what each reaches for (the gloves stop 0.30 m from the eye), under the desk's top
                var ok = near >= .188f && nearGlove >= .28f && deepest <= .005f && feet >= -.03f && gloveLow >= 0f && keptL >= .7f && keptR >= .7f
                    && offL <= .36f && offR <= .36f && (!c.desk || upL <= .55f && upR <= .55f);
                var line = c.name + ": nearest " + F(near) + " (u " + F(nearU) + "), glove " + F(nearGlove) + " (u " + F(gloveU) + "), deepest in a part " + F(deepest) + " (" + deepName + ", u " + F(deepU) + "), boots " + F(feet) + ", gloves over the floor " + F(gloveLow) + ", reach kept L " + F(keptL) + " R " + F(keptR);
                line += ", the hands " + F(offL) + " / " + F(offR) + " m from what they reach for, " + F(upL) + " / " + F(upR) + " m up";
                lines.Add(line);
                if (!ok) fails.Add(line);
                FrontRoomsRelayBody.ViewerOverride = null;
                UnityEngine.Object.DestroyImmediate(cam.gameObject);
                Kill(rig);
                UnityEngine.Object.DestroyImmediate(c.root);
            }
        }
        finally { FrontRoomsRelayBody.PhysicsInEditMode = false; }
        return (fails.Count == 0 ? "" : "FAIL " + string.Join("; ", fails) + " | ") + string.Join(" | ", lines);
    }

    // Between two room poses (2.4 to 2.9 m, 4.0 to 5.2 m, a deep lamp over the body) the mix of both left the boots up to 49 mm under
    // the carpet (the clip probe, 12-19 22:5x: 47 mm at the desks).
    // A divider panel (1.52 m and 1.65 m tall) across its way, its end 0.32-0.60 m off its line, to either side: the gloves and the elbows
    // never move further in a frame than an arm that turns back at twice TuckBackSpeed does.
    static string W5PanelEnd()
    {
        var lines = new List<string>();
        var fails = new List<string>();
        FrontRoomsRelayBody.PhysicsInEditMode = true;
        try
        {
            foreach (var h in new[] { 2.4f, 2.9f })
                foreach (var tall in new[] { 1.52f, 1.65f })
                    foreach (var off in new[] { .34f, .42f, .52f })
                        foreach (var side in new[] { 1f, -1f })
                        {
                            var root = new GameObject("W5 room");
                            Box(root, "floor", new Vector3(0f, -.05f, 0f), new Vector3(20f, .1f, 20f), Quaternion.identity, true);
                            Box(root, "panel", new Vector3(side * (off + .762f), tall * .5f, 0f), new Vector3(1.524f, tall, .064f), Quaternion.identity, true);
                            Physics.SyncTransforms();
                            var rig = NewRig();
                            var body = BodyOf(rig);
                            rig.transform.SetPositionAndRotation(new Vector3(0f, 0f, -2.6f), Quaternion.identity);
                            Settle(rig, h, 0f, FrontRoomsRelayRig.MotionState.Walk, .3f);
                            var bones = new[] { "hand_L", "hand_R", "forearm_L", "forearm_R" };
                            var was = new Vector3[bones.Length];
                            for (var k = 0; k < bones.Length; k++) was[k] = body.BoneModel(bones[k]);
                            var most = 0f;
                            var at = "";
                            for (var i = 0; i < 110; i++)
                            {
                                rig.transform.position += Vector3.forward * (2.6f * Dt);
                                Physics.SyncTransforms();
                                rig.TickAnimation(Dt, FrontRoomsRelayRig.MotionState.Walk, true, 1f);
                                for (var k = 0; k < bones.Length; k++)
                                {
                                    var p = body.BoneModel(bones[k]);
                                    var d = (p - was[k]).magnitude;
                                    was[k] = p;
                                    if (d <= most) continue;
                                    most = d;
                                    at = bones[k] + " " + F(rig.transform.position.z) + " m from it, tuck L " + F(body.ArmTuckLeft) + " R " + F(body.ArmTuckRight);
                                }
                            }
                            var line = "h " + F(h) + " panel " + F(tall) + " off " + F(side * off) + ": " + F(most) + " m in a frame (" + at + ")";
                            lines.Add(line);
                            if (most > .26f) fails.Add(line);   // 10 deg a frame of an arm 1.1 m long, and its own swing
                            Kill(rig);
                            UnityEngine.Object.DestroyImmediate(root);
                        }
        }
        finally { FrontRoomsRelayBody.PhysicsInEditMode = false; }
        return (fails.Count == 0 ? "" : "FAIL " + string.Join("; ", fails) + " | ") + string.Join(" | ", lines);
    }

    // It hammers a shut leaf 0.45 m ahead of its feet (the hunter's place), the wall over the door as the map has it, both room heights: at
    // each blow the right glove's front is at the leaf's face, never through it, and the arm never jumps.
    static string W6BreakDoor()
    {
        var lines = new List<string>();
        var fails = new List<string>();
        FrontRoomsRelayBody.PhysicsInEditMode = true;
        try
        {
            foreach (var h in new[] { 2.4f, 2.6f, 2.9f })
            {
                var root = new GameObject("W6 room");
                Box(root, "floor", new Vector3(0f, -.05f, 0f), new Vector3(20f, .1f, 20f), Quaternion.identity, true);
                var leaf = Box(root, "Door leaf", new Vector3(0f, 1.02f, .475f), new Vector3(.91f, 2.04f, .05f), Quaternion.identity, true);
                Box(root, "wall over", new Vector3(0f, (2.1f + h) * .5f, .475f), new Vector3(3f, h - 2.1f, .12f), Quaternion.identity, true);
                Box(root, "wall left", new Vector3(-.98f, h * .5f, .475f), new Vector3(1f, h, .12f), Quaternion.identity, true);
                Box(root, "wall right", new Vector3(.98f, h * .5f, .475f), new Vector3(1f, h, .12f), Quaternion.identity, true);
                Physics.SyncTransforms();
                var rig = NewRig();
                var body = BodyOf(rig);
                var kinds = VertexKinds(body);
                // it walks up to the door and starts at once
                rig.transform.SetPositionAndRotation(new Vector3(0f, 0f, -2.6f), Quaternion.identity);
                Settle(rig, h, 0f, FrontRoomsRelayRig.MotionState.Walk, .3f);
                for (var i = 1; i <= 60; i++)
                {
                    rig.transform.position = new Vector3(0f, 0f, -2.6f * (1f - i / 60f));
                    Physics.SyncTransforms();
                    rig.TickAnimation(Dt, FrontRoomsRelayRig.MotionState.Walk, true, 1f);
                }
                var worstGap = -9f;
                var top = -9f;
                var deepest = -9f;
                var most = 0f;
                var was = body.BoneModel("hand_R");
                for (var blow = 0; blow < 4; blow++)
                    for (var i = 0; i < 54; i++)
                    {
                        if (i == 0) rig.DoorBlow(blow, 5);
                        rig.TickAnimation(Dt, FrontRoomsRelayRig.MotionState.BreakDoor, false, 1f);
                        var p = body.BoneModel("hand_R");
                        most = Mathf.Max(most, (p - was).magnitude);
                        was = p;
                        top = Mathf.Max(top, Mathf.Max(p.y, Mathf.Max(body.BoneModel("forearm_R").y, body.BoneModel("fingers_R").y)) * body.transform.lossyScale.y);
                        if (blow == 0 || i != 3 && i != 10) continue;
                        BakeWorld(body);
                        var front = -9f;
                        for (var v = 0; v < ClipVerts.Count && v < kinds.Length; v++)
                        {
                            deepest = Mathf.Max(deepest, Inside(leaf, ClipVerts[v]));
                            if (kinds[v] == 1 && ClipVerts[v].x > 0f) front = Mathf.Max(front, ClipVerts[v].z);
                        }
                        if (i == 3) worstGap = Mathf.Max(worstGap, .45f - front);
                    }
                var line = "h " + F(h) + ": the glove at most " + F(worstGap) + " m short of the leaf at a blow, deepest in it " + F(deepest) + " m, " + F(most) + " m in a frame, the arm's highest joint " + F(h - top) + " m under the ceiling, stood back " + F(body.BreakBack) + " m";
                lines.Add(line);
                if (worstGap > .16f || deepest > .02f || most > .35f || top > h - .02f) fails.Add(line);
                Kill(rig);
                UnityEngine.Object.DestroyImmediate(root);
            }
        }
        finally { FrontRoomsRelayBody.PhysicsInEditMode = false; }
        return (fails.Count == 0 ? "" : "FAIL " + string.Join("; ", fails) + " | ") + string.Join(" | ", lines);
    }

    // A chase that ends in a 3 m cell (its floor, ceiling and three walls one chunk collider), the player beside a wall, in a corner or before
    // the far wall: over the last 2.35 m no glove jumps and no arm comes near the eye (review 12-20: in four such catches of five a glove
    // went up to 2.5 m and back from frame to frame, the wall's turn and the camera's each throwing the arm into the other).
    static string W7CatchByWall()
    {
        var lines = new List<string>();
        var fails = new List<string>();
        FrontRoomsRelayBody.PhysicsInEditMode = true;
        try
        {
            foreach (var h in new[] { 2.4f, 2.9f })
                foreach (var at in new[] { new Vector2(.45f, 1.9f), new Vector2(2.55f, 2.2f), new Vector2(.41f, 2.31f), new Vector2(2.5f, 2.5f), new Vector2(1.5f, 2.55f) })
                {
                    var root = new GameObject("W7 cell");
                    var go = new GameObject("Collision");
                    go.transform.SetParent(root.transform, false);
                    var mesh = BoxMesh(new[]
                    {
                        new Bounds(new Vector3(1.5f, -.08f, 0f), new Vector3(9f, .16f, 9f)), new Bounds(new Vector3(1.5f, h + .08f, 0f), new Vector3(9f, .16f, 9f)),
                        new Bounds(new Vector3(0f, h * .5f, 1.5f), new Vector3(.16f, h, 3f)), new Bounds(new Vector3(3f, h * .5f, 1.5f), new Vector3(.16f, h, 3f)),
                        new Bounds(new Vector3(1.5f, h * .5f, 3f), new Vector3(3f, h, .16f)),
                    });
                    go.AddComponent<MeshCollider>().sharedMesh = mesh;
                    Physics.SyncTransforms();
                    var eye = new GameObject("W7 eye").transform;
                    eye.SetParent(root.transform, false);
                    eye.position = new Vector3(at.x, 1.62f, at.y);
                    FrontRoomsRelayBody.ViewerOverride = eye;
                    var player = new Vector3(at.x, 0f, at.y);
                    var way = (player - new Vector3(1.5f, 0f, .05f)).normalized;
                    var rig = NewRig();
                    var body = BodyOf(rig);
                    var kinds = VertexKinds(body);
                    rig.transform.SetPositionAndRotation(player - way * 3.9f, Quaternion.LookRotation(way));
                    Settle(rig, h, 0f, FrontRoomsRelayRig.MotionState.Run, .2f);
                    Vector3 wasL = body.BoneModel("fingers_L"), wasR = body.BoneModel("fingers_R");
                    var jump = 0f;
                    var when = 0f;
                    var near = 9f;
                    for (var off = 3.9f; off > .7f;)
                    {
                        off = Mathf.Max(.7f, off - 4.2f * Dt);
                        rig.transform.position = player - way * off;
                        Physics.SyncTransforms();
                        rig.TickAnimation(Dt, FrontRoomsRelayRig.MotionState.Run, true, 1f);
                        Vector3 l = body.BoneModel("fingers_L"), r = body.BoneModel("fingers_R");
                        var d = Mathf.Max((l - wasL).magnitude, (r - wasR).magnitude);
                        wasL = l;
                        wasR = r;
                        if (off > 2.35f) continue;
                        if (d > jump) { jump = d; when = off; }
                        BakeWorld(body);
                        for (var v = 0; v < ClipVerts.Count && v < kinds.Length; v++)
                            if (kinds[v] == 1 || kinds[v] == 3) near = Mathf.Min(near, (ClipVerts[v] - eye.position).magnitude);
                    }
                    var line = "h " + F(h) + " player at " + F(at.x) + ", " + F(at.y) + ": a glove " + F(jump) + " m in a frame at most (" + F(when) + " m off), an arm " + F(near) + " m from the eye at least";
                    lines.Add(line);
                    if (jump > .6f || near < .15f) fails.Add(line);   // (0.585 m once, in a corner of a 2.4 m room, two frames before the catch)
                    Kill(rig);
                    FrontRoomsRelayBody.ViewerOverride = null;
                    UnityEngine.Object.DestroyImmediate(root);
                    UnityEngine.Object.DestroyImmediate(mesh);
                }
        }
        finally
        {
            FrontRoomsRelayBody.PhysicsInEditMode = false;
            FrontRoomsRelayBody.ViewerOverride = null;
        }
        return (fails.Count == 0 ? "" : "FAIL " + string.Join("; ", fails) + " | ") + string.Join(" | ", lines);
    }

    static string F1Boots()
    {
        var lines = new List<string>();
        var fails = new List<string>();
        foreach (var h in new[] { 2.4f, 2.5f, 2.6f, 2.65f, 2.75f, 2.9f, 3.4f, 4.3f, 4.6f, 4.9f, 5.4f })
        {
            var rig = NewRig();
            var body = BodyOf(rig);
            var kinds = VertexKinds(body);
            rig.transform.SetPositionAndRotation(Vector3.zero, Quaternion.identity);
            float still = 9f, listen = 9f, walk = 9f, high = -9f;
            Settle(rig, h, 0f, FrontRoomsRelayRig.MotionState.Walk, 1.2f);
            BootsLow(body, kinds, ref still, ref high);
            Settle(rig, h, 0f, FrontRoomsRelayRig.MotionState.IdleListen, 1f);
            BootsLow(body, kinds, ref listen, ref high);
            for (var i = 0; i < 90; i++)
            {
                rig.transform.position += Vector3.forward * (1.6f * Dt);
                rig.CeilingHeight = h;
                rig.TickAnimation(Dt, FrontRoomsRelayRig.MotionState.Walk, true, 1f);
                if (i < 30 || i % 2 != 0) continue;
                var none = 0f;
                BootsLow(body, kinds, ref walk, ref none);
            }
            var line = "h " + F(h) + ": still " + F(still) + ", listening " + F(listen) + ", walking " + F(walk);
            lines.Add(line);
            if (still < -.02f || listen < -.02f || walk < -.025f || high > .02f) fails.Add(line + " (standing sole at most " + F(high) + ")");
            Kill(rig);
        }
        return (fails.Count == 0 ? "" : "FAIL " + string.Join("; ", fails) + " | ") + "the boots' lowest point over the floor (m): " + string.Join(" | ", lines);
    }

    static void BootsLow(FrontRoomsRelayBody body, int[] kinds, ref float low, ref float high)
    {
        BakeWorld(body);
        var y = 9f;
        for (var v = 0; v < ClipVerts.Count && v < kinds.Length; v++) if (kinds[v] == 2) y = Mathf.Min(y, ClipVerts[v].y);
        low = Mathf.Min(low, y);
        high = Mathf.Max(high, y);
    }

    static string W1ArmOffLeaf()
    {
        var lines = new List<string>();
        var fails = new List<string>();
        FrontRoomsRelayBody.PhysicsInEditMode = true;
        try
        {
            // a 2.9 m room's IdleListen lifts the right glove onto a tile (above the leaf): Walk standing still hangs both arms there
            foreach (var h in new[] { 2.4f, 2.9f })
                foreach (var s in new[] { FrontRoomsRelayRig.MotionState.IdleListen, FrontRoomsRelayRig.MotionState.Walk })
                {
                    var rig = NewRig();
                    var body = BodyOf(rig);
                    var kinds = VertexKinds(body);
                    rig.transform.SetPositionAndRotation(Vector3.zero, Quaternion.identity);
                    // a yanked leaf standing along the facing through the hanging right glove (the clip audit's FK: 0.02 m in a 2.4 m room)
                    var root = new GameObject("W1 leaf");
                    var leaf = Box(root, "door leaf", new Vector3(.40f, .985f, .55f), new Vector3(.044f, 1.95f, .80f), Quaternion.identity, true);
                    Physics.SyncTransforms();
                    Settle(rig, h, 0f, s, 1f);
                    BakeWorld(body);
                    var deepest = -9f;
                    for (var v = 0; v < ClipVerts.Count; v++) if (v < kinds.Length && (kinds[v] == 1 || kinds[v] == 3)) deepest = Mathf.Max(deepest, Inside(leaf, ClipVerts[v]));
                    var line = "h " + F(h) + " " + s + ": arm's deepest in the leaf " + F(deepest) + ", tuck L " + F(body.ArmTuckLeft) + " R " + F(body.ArmTuckRight) + " deg";
                    lines.Add(line);
                    if (deepest > .005f) fails.Add(line);
                    UnityEngine.Object.DestroyImmediate(root);
                    Kill(rig);
                }
        }
        finally { FrontRoomsRelayBody.PhysicsInEditMode = false; }
        return (fails.Count == 0 ? "" : "FAIL " + string.Join("; ", fails) + " | ") + string.Join(" | ", lines);
    }

    // It walks up to its place in front of a built closet (the first of FrontRoomsHideSpots.RelayAnchor's), its door shut, and the
    // look begins: the door flies open in 0.2 s; found empty it falls back to ajar (HideDoorDropSeconds), the Relay standing on, or walking off past its hinge
    // or straight away. No vertex of it stands in the door at any moment, and it has leaned in again at the end of the look.
    static string W4DoorSwing()
    {
        var lines = new List<string>();
        var fails = new List<string>();
        FrontRoomsRelayBody.PhysicsInEditMode = true;
        try
        {
            foreach (var h in new[] { 2.9f, 2.4f })
            foreach (var leave in new[] { 0, 1, 2 })
            {
                var root = new GameObject("W4 closet");
                Box(root, "floor", new Vector3(0f, -.05f, 0f), new Vector3(12f, .1f, 12f), Quaternion.identity, true);
                var closet = FrontRoomsHideCloset.Build(root.transform, new Pose(Vector3.zero, Quaternion.identity));
                closet.SetOpen(0f, 0f);
                var spot = FrontRoomsHideSpotFor(closet);
                var place = FrontRoomsHideSpots.RelayAnchor(spot);
                var face = spot.HidePoint - place;
                face.y = 0f;
                Physics.SyncTransforms();
                var rig = NewRig();
                var body = BodyOf(rig);
                rig.transform.SetPositionAndRotation(place - face.normalized * 1.6f, Quaternion.LookRotation(face));
                Settle(rig, h, 0f, FrontRoomsRelayRig.MotionState.Walk, .5f);
                var leaf = new[] { WholeDoor(closet.Leaf) };
                var deepest = -9f;
                var at = 0f;
                var most = 0f;
                const int walk = 60, look = 84, shut = 60;   // 1 s of walk, 1.4 s of look, 1 s of the door going back
                var atRest = 0f;
                var off = leave == 1 ? closet.Hinge.position - spot.HidePoint : spot.Out;
                off.y = 0f;
                if (leave == 1) off -= spot.Out * Vector3.Dot(off, spot.Out);
                FrontRoomsHideCloset lookedIn = null;
                for (var i = 1; i <= walk + look + shut; i++)
                {
                    var t = (i - walk) * Dt;
                    var moving = i <= walk || i > walk + look && leave > 0;
                    if (i <= walk) rig.transform.position = place - face.normalized * (1.6f * (1f - i / (float)walk));
                    else if (i <= walk + look) closet.SetOpen(Mathf.SmoothStep(0f, 1f, t / .2f), 0f);
                    else
                    {
                        if (i == walk + look + 1) atRest = body.WalkBack;
                        closet.SetOpen(Mathf.SmoothStep(1f, FrontRoomsHideCloset.DefaultOpen, (i - walk - look) * Dt / FrontRooms3DGame.HideDoorDropSeconds), 0f);
                        if (moving) rig.transform.SetPositionAndRotation(rig.transform.position + off.normalized * (2.6f * Dt), Quaternion.RotateTowards(rig.transform.rotation, Quaternion.LookRotation(off), 360f * Dt));
                    }
                    Physics.SyncTransforms();
                    rig.DoorAhead = FrontRoomsRelayRig.SwingAhead(ref lookedIn, i <= walk + look ? spot : null, false, rig.transform.position);
                    rig.TickAnimation(Dt, moving ? FrontRoomsRelayRig.MotionState.Walk : i > walk + look ? FrontRoomsRelayRig.MotionState.Search : FrontRoomsRelayRig.MotionState.IdleListen, moving, 1f);
                    most = Mathf.Max(most, body.WalkBack);
                    if (t > .5f && i <= walk + look && i % 6 != 0) continue;
                    BakeWorld(body);
                    foreach (var v in ClipVerts)
                        foreach (var b in leaf)
                        {
                            var d = Inside(b, v);
                            if (d > deepest) { deepest = d; at = t; }
                        }
                }
                var line = "h " + F(h) + (leave == 0 ? ", stands on" : leave == 1 ? ", off past the hinge" : ", straight away") + ": deepest in the door " + F(deepest) + " m (" + F(at) + " s into the look), held back "
                    + F(most) + " m at most, " + F(atRest) + " at the end of the look";
                lines.Add(line);
                if (deepest > .003f || atRest > .12f) fails.Add(line);
                Kill(rig);
                UnityEngine.Object.DestroyImmediate(root);
            }
        }
        finally { FrontRoomsRelayBody.PhysicsInEditMode = false; }
        return (fails.Count == 0 ? "" : "FAIL " + string.Join("; ", fails) + " | ") + string.Join(" | ", lines);
    }

    // A built closet's hide spot with no map (FrontRoomsHideSpots.ClosetSpotOf needs one): the same points.
    static FrontRoomsHideSpot FrontRoomsHideSpotFor(FrontRoomsHideCloset closet)
    {
        var f = closet.transform;
        return new FrontRoomsHideSpot(0, FrontRoomsHideKind.Closet, new FrontRooms.Map.GridCoord(0, 0), new FrontRooms.Map.GridCoord(0, 0), f.position + f.forward * FrontRoomsHideSpots.ClosetStandOut,
            f.TransformPoint(closet.HideLocal), f.forward, FrontRoomsHideSpots.ClosetEyeHeight, new Bounds(f.position, Vector3.one), "test closet", false,
            new Pose(f.position, f.rotation), closet);
    }

    // The map's chunk collision: one non-convex MeshCollider named "Collision" that holds the floor, the walls and the ceiling.
    static string W3ChunkWall()
    {
        var lines = new List<string>();
        var fails = new List<string>();
        FrontRoomsRelayBody.PhysicsInEditMode = true;
        try
        {
            foreach (var h in new[] { 2.4f, 2.9f })
                foreach (var side in new[] { 1f, -1f })
                {
                    var root = new GameObject("W3 chunk");
                    var go = new GameObject("Collision");
                    go.transform.SetParent(root.transform, false);
                    var parts = new[]
                    {
                        new Bounds(new Vector3(0f, -.08f, 0f), new Vector3(9f, .16f, 9f)), new Bounds(new Vector3(0f, h + .08f, 0f), new Vector3(9f, .16f, 9f)),
                        new Bounds(new Vector3(side * .65f, h * .5f, 0f), new Vector3(.12f, h, 9f)),   // a wall 0.59 m beside the feet
                    };
                    var mesh = BoxMesh(parts);
                    go.AddComponent<MeshCollider>().sharedMesh = mesh;
                    var wall = Box(root, "the wall, for measuring", parts[2].center, parts[2].size, Quaternion.identity, false);
                    Physics.SyncTransforms();
                    var rig = NewRig();
                    var body = BodyOf(rig);
                    var kinds = VertexKinds(body);
                    rig.transform.SetPositionAndRotation(Vector3.zero, Quaternion.identity);
                    Settle(rig, h, 0f, FrontRoomsRelayRig.MotionState.IdleListen, 1f);
                    BakeWorld(body);
                    var deepest = -9f;
                    var gloveTop = -9f;
                    for (var v = 0; v < ClipVerts.Count && v < kinds.Length; v++)
                    {
                        if (kinds[v] == 1) gloveTop = Mathf.Max(gloveTop, ClipVerts[v].y);
                        if (kinds[v] == 1 || kinds[v] == 3) deepest = Mathf.Max(deepest, Inside(wall, ClipVerts[v]));
                    }
                    var line = "h " + F(h) + " wall on the " + (side > 0f ? "right" : "left") + ": arm's deepest in it " + F(deepest) + ", tuck L " + F(body.ArmTuckLeft) + " R " + F(body.ArmTuckRight)
                        + " deg, the glove's top " + F(h - gloveTop) + " m under the ceiling";
                    lines.Add(line);
                    // along a wall 0.35 and 0.5 m beside its feet, then it stops to listen: the arm comes out of the wall, no jump
                    foreach (var off in new[] { .35f, .5f })
                    {
                        rig.transform.position = new Vector3(side * (.59f - off), 0f, -2.6f);
                        Settle(rig, h, 0f, FrontRoomsRelayRig.MotionState.Walk, .3f);
                        var hand = side > 0f ? "hand_R" : "hand_L";
                        var last = body.BoneModel(hand);
                        var jump = 0f;
                        var when = 0f;
                        for (var i = 0; i < 120; i++)
                        {
                            var going = i < 72;
                            if (going) rig.transform.position += Vector3.forward * (2.6f * Dt);
                            Physics.SyncTransforms();
                            rig.TickAnimation(Dt, going ? FrontRoomsRelayRig.MotionState.Walk : FrontRoomsRelayRig.MotionState.IdleListen, going, 1f);
                            var p = body.BoneModel(hand);
                            if ((p - last).magnitude > jump) { jump = (p - last).magnitude; when = (i - 72) * Dt; }
                            last = p;
                        }
                        var walked = "h " + F(h) + " wall " + F(off) + " m on the " + (side > 0f ? "right" : "left") + ", walking along it, then listening: the hand " + F(jump) + " m in a frame at most (" + F(when) + " s from the stop)";
                        lines.Add(walked);
                        if (jump > .45f) fails.Add(walked);
                    }
                    // the ceiling is in the same collider: the Listen glove (the right one, 2.9 m) stays on its tile unless the wall is on its side
                    if (deepest > .01f || h > 2.8f && side < 0f && (h - gloveTop > .05f || Mathf.Abs(body.ArmTuckRight) > .01f)) fails.Add(line);
                    Kill(rig);
                    UnityEngine.Object.DestroyImmediate(root);
                    UnityEngine.Object.DestroyImmediate(mesh);
                }
        }
        finally { FrontRoomsRelayBody.PhysicsInEditMode = false; }
        return (fails.Count == 0 ? "" : "FAIL " + string.Join("; ", fails) + " | ") + string.Join(" | ", lines);
    }

    static Mesh BoxMesh(Bounds[] boxes)
    {
        var v = new List<Vector3>();
        var t = new List<int>();
        foreach (var b in boxes)
            for (var axis = 0; axis < 3; axis++)
                for (var s = -1; s <= 1; s += 2)
                {
                    var n = Vector3.zero; n[axis] = s;
                    var u = Vector3.zero; u[(axis + 1) % 3] = 1f;
                    var w = Vector3.Cross(n, u);
                    var c = b.center + Vector3.Scale(n, b.extents);
                    var eu = Vector3.Scale(u, b.extents);
                    var ew = Vector3.Scale(w, b.extents);
                    var k = v.Count;
                    v.Add(c - eu - ew); v.Add(c - eu + ew); v.Add(c + eu + ew); v.Add(c + eu - ew);
                    // outward faces, whichever way round the cross product left them
                    var front = Vector3.Dot(Vector3.Cross(v[k + 1] - v[k], v[k + 2] - v[k]), n) > 0f;
                    if (front) t.AddRange(new[] { k, k + 1, k + 2, k, k + 2, k + 3 });
                    else t.AddRange(new[] { k, k + 2, k + 1, k, k + 3, k + 2 });
                }
        var mesh = new Mesh();
        mesh.SetVertices(v);
        mesh.SetTriangles(t, 0);
        mesh.RecalculateBounds();
        return mesh;
    }

    static string W2StandBack()
    {
        var lines = new List<string>();
        var fails = new List<string>();
        FrontRoomsRelayBody.PhysicsInEditMode = true;
        try
        {
            // a 1.52 m cubicle panel 0.55 m ahead of the boots; a full wall 0.70 m ahead (the std hood leads by about 0.8 m)
            var walls = new[] { new[] { .55f, 1.52f }, new[] { .70f, 2.8f } };
            foreach (var wv in walls)
                foreach (var s in new[] { FrontRoomsRelayRig.MotionState.IdleListen, FrontRoomsRelayRig.MotionState.Walk })
                {
                    var rig = NewRig();
                    var body = BodyOf(rig);
                    rig.transform.SetPositionAndRotation(Vector3.zero, Quaternion.identity);
                    var root = new GameObject("W2 wall");
                    var wall = Box(root, "partition", new Vector3(0f, wv[1] * .5f, wv[0] + .025f), new Vector3(3f, wv[1], .05f), Quaternion.identity, true);
                    Physics.SyncTransforms();
                    Settle(rig, 2.9f, 0f, s, 1.5f);
                    BakeWorld(body);
                    var deepest = -9f;
                    for (var v = 0; v < ClipVerts.Count; v++) deepest = Mathf.Max(deepest, Inside(wall, ClipVerts[v]));
                    var line = "wall " + F(wv[0]) + " m ahead, " + F(wv[1]) + " m tall, " + s + ": deepest " + F(deepest) + ", stood back " + F(body.WalkBack) + " m";
                    lines.Add(line);
                    if (deepest > .005f) fails.Add(line);
                    UnityEngine.Object.DestroyImmediate(root);
                    Kill(rig);
                }
            // the floor 1 charge: at 4.2 m/s to a dead stop 0.8 m from a pane, then it searches: the body stands back what it needs there, no more
            {
                var rig = NewRig();
                var body = BodyOf(rig);
                rig.transform.SetPositionAndRotation(new Vector3(0f, 0f, -5f), Quaternion.identity);
                var root = new GameObject("W2 pane");
                Box(root, "pane", new Vector3(0f, 1.175f, .04f), new Vector3(1.47f, 1.72f, .08f), Quaternion.identity, true);
                Physics.SyncTransforms();
                Settle(rig, 2.9f, 0f, FrontRoomsRelayRig.MotionState.Run, .2f);
                while (rig.transform.position.z < -.8f - 1e-5f)
                {
                    rig.transform.position = new Vector3(0f, 0f, Mathf.Min(-.8f, rig.transform.position.z + 4.2f * Dt));
                    rig.TickAnimation(Dt, FrontRoomsRelayRig.MotionState.Run, true, 1f);
                }
                var most = 0f;
                for (var i = 0; i < 90; i++)
                {
                    // (as the set piece drives it: one frame of Walk on the spot, then Search)
                    rig.TickAnimation(Dt, i == 0 ? FrontRoomsRelayRig.MotionState.Walk : FrontRoomsRelayRig.MotionState.Search, false, 1f);
                    most = Mathf.Max(most, body.WalkBack);
                }
                var line = "a run to a dead stop 0.8 m from a pane: stood back " + F(most) + " m at most, " + F(body.WalkBack) + " m at rest";
                lines.Add(line);
                if (most > body.WalkBack + .05f) fails.Add(line);
                UnityEngine.Object.DestroyImmediate(root);
                Kill(rig);
            }
        }
        finally { FrontRoomsRelayBody.PhysicsInEditMode = false; }
        return (fails.Count == 0 ? "" : "FAIL " + string.Join("; ", fails) + " | ") + string.Join(" | ", lines);
    }

    // ------------------------------------------------------------------ the caster chairs (K1-K6)
    // A Kit_TaskChair as Spawn builds it for these checks: the sidecar's one box collider on the root (centre (-0.003, 0.467, -0.030),
    // size (0.617, 0.933, 0.654), Resources/Props/Models/Kit_TaskChair.json) and the component; a floor under it.
    static FrontRoomsCasterChair NewChair(GameObject root, Vector3 at, float yaw)
    {
        var go = new GameObject("Kit_TaskChair (test)");
        go.transform.SetParent(root.transform, false);
        go.transform.SetPositionAndRotation(at, Quaternion.Euler(0f, yaw, 0f));
        var b = go.AddComponent<BoxCollider>();
        b.center = new Vector3(-.003f, .467f, -.030f);
        b.size = new Vector3(.617f, .933f, .654f);
        return go.AddComponent<FrontRoomsCasterChair>();
    }

    static GameObject ChairRoom(string name)
    {
        var root = new GameObject(name);
        Box(root, "floor", new Vector3(0f, -.05f, 0f), new Vector3(20f, .1f, 20f), Quaternion.identity, true);
        return root;
    }

    // how deep a world point is in a chair's box collider (> 0 inside)
    static float InsideChair(FrontRoomsCasterChair c, Vector3 w)
    {
        var b = c.GetComponent<BoxCollider>();
        return Inside(b, w);
    }

    static int k1Pushed, k1Bumped;
    static void K1OnPush(FrontRoomsCasterChair c, FrontRoomsChairPush why, Vector3 p) => k1Pushed++;
    static void K1OnBump(FrontRoomsCasterChair c, FrontRoomsChairHit what, Vector3 p, float s) => k1Bumped++;

    static string K1Roll()
    {
        var root = ChairRoom("K1 room");
        var chair = NewChair(root, Vector3.zero, 0f);
        Physics.SyncTransforms();
        k1Pushed = k1Bumped = 0;
        FrontRoomsCasterChair.Pushed += K1OnPush;
        FrontRoomsCasterChair.Bumped += K1OnBump;
        float travelled;
        bool settledAtEnd;
        try
        {
            chair.Shove(new Vector3(1f, 0f, 0f), 0f, FrontRoomsChairPush.Other, chair.BackPoint(new Vector3(-1f, 0f, 0f)));
            for (var i = 0; i < 120; i++) { chair.Step(Dt); Physics.SyncTransforms(); }
            travelled = chair.transform.position.x;
            settledAtEnd = chair.Settled;
        }
        finally
        {
            FrontRoomsCasterChair.Pushed -= K1OnPush;
            FrontRoomsCasterChair.Bumped -= K1OnBump;
            UnityEngine.Object.DestroyImmediate(root);
        }
        var detail = "rolled " + F(travelled) + " m, settled at the end " + settledAtEnd + ", Pushed " + k1Pushed + ", Bumped " + k1Bumped;
        return travelled >= .2f && travelled <= .45f && settledAtEnd && k1Pushed == 1 && k1Bumped == 0 ? detail : "FAIL " + detail;
    }

    static string K2Wall()
    {
        var root = ChairRoom("K2 room");
        var wall = Box(root, "wall", new Vector3(.75f, 1f, 0f), new Vector3(.1f, 2f, 3f), Quaternion.identity, true);
        var chair = NewChair(root, Vector3.zero, 0f);
        Physics.SyncTransforms();
        var deepest = -9f;
        var maxX = 0f;
        for (var i = 0; i < 120; i++)
        {
            if (i == 0) chair.Shove(new Vector3(2f, 0f, 0f), 0f, FrontRoomsChairPush.Other, chair.BackPoint(new Vector3(-1f, 0f, 0f)));
            chair.Step(Dt);
            Physics.SyncTransforms();
            maxX = Mathf.Max(maxX, chair.transform.position.x);
            // the chair's box corners and edges against the wall
            var cb = chair.GetComponent<BoxCollider>();
            for (var cx = -1; cx <= 1; cx++)
                for (var cy = -1; cy <= 1; cy++)
                    for (var cz = -1; cz <= 1; cz++)
                    {
                        var lp = cb.center + Vector3.Scale(cb.size * .5f, new Vector3(cx, cy, cz));
                        if (lp.y < .06f) continue;   // the casters' plane: the swept box starts 0.05 m over the floor
                        deepest = Mathf.Max(deepest, Inside(wall, chair.transform.TransformPoint(lp)));
                    }
        }
        var bumps = chair.Bumps;
        var endX = chair.transform.position.x;
        UnityEngine.Object.DestroyImmediate(root);
        var detail = "furthest " + F(maxX) + " m (the wall's face at " + F(.70f - .3085f + .003f) + " for the pivot), end " + F(endX) + ", deepest in the wall " + F(deepest) + ", bumps " + bumps;
        return deepest <= .002f && bumps >= 1 ? detail : "FAIL " + detail;
    }

    // The player's body takes a step, and the chairs read its true speed (in edit mode CharacterController.velocity is 0: review 12-20, with it
    // these checks pushed chairs that took no speed and no turn from the body).
    static void WalkBody(CharacterController cc, Vector3 step, float dt)
    {
        var was = cc.transform.position;
        cc.Move(step);
        FrontRoomsCasterChair.PlayerVelocityOverride = (cc.transform.position - was) / dt;
    }

    static string K3PlayerPush()
    {
        var root = ChairRoom("K3 room");
        var chair = NewChair(root, new Vector3(0f, 0f, 1.2f), 180f);
        var pgo = new GameObject("player");
        pgo.transform.SetParent(root.transform, false);
        var cc = pgo.AddComponent<CharacterController>();
        cc.radius = .30f; cc.height = 1.75f; cc.center = new Vector3(0f, .875f, 0f); cc.skinWidth = .03f; cc.stepOffset = .30f;
        pgo.transform.position = Vector3.zero;
        FrontRoomsCasterChair.PlayerOverride = cc;
        Physics.SyncTransforms();
        var deepest = -9f;
        var start = chair.transform.position;
        try
        {
            for (var i = 0; i < 150; i++)
            {
                WalkBody(cc, Vector3.forward * 1.4f * Dt, Dt);
                chair.Step(Dt);
                Physics.SyncTransforms();
                // the player's capsule axis points at chest height vs the chair's box
                var c = pgo.transform.TransformPoint(cc.center);
                var l = chair.transform.InverseTransformPoint(new Vector3(c.x, chair.transform.position.y + .47f, c.z)) - chair.GetComponent<BoxCollider>().center;
                var h = chair.GetComponent<BoxCollider>().size * .5f;
                var dx = Mathf.Max(0f, Mathf.Abs(l.x) - h.x);
                var dz = Mathf.Max(0f, Mathf.Abs(l.z) - h.z);
                var gap = Mathf.Sqrt(dx * dx + dz * dz) - cc.radius;
                if (Mathf.Abs(l.x) <= h.x && Mathf.Abs(l.z) <= h.z) gap = -cc.radius - Mathf.Min(h.x - Mathf.Abs(l.x), h.z - Mathf.Abs(l.z));
                deepest = Mathf.Max(deepest, -gap);
            }
        }
        finally { FrontRoomsCasterChair.PlayerOverride = null; }
        var moved = (chair.transform.position - start).magnitude;
        var lastMover = chair.LastPush;
        UnityEngine.Object.DestroyImmediate(root);
        var detail = "the chair moved " + F(moved) + " m ahead of the player (" + lastMover + "), the player's capsule at most " + F(deepest) + " m inside its footprint";
        var ok = moved >= .5f && deepest <= .02f && lastMover == FrontRoomsChairPush.Body;
        // pressed 0.2 m off its middle for a second at the walk it turns, as much at 30 frames a second as at 60
        foreach (var fps in new[] { 60, 30 })
        {
            root = ChairRoom("K3 turn");
            chair = NewChair(root, new Vector3(.2f, 0f, .75f), 180f);
            pgo = new GameObject("player");
            pgo.transform.SetParent(root.transform, false);
            cc = pgo.AddComponent<CharacterController>();
            cc.radius = .30f; cc.height = 1.75f; cc.center = new Vector3(0f, .875f, 0f); cc.skinWidth = .03f; cc.stepOffset = .30f;
            FrontRoomsCasterChair.PlayerOverride = cc;
            Physics.SyncTransforms();
            var dt = 1f / fps;
            try
            {
                for (var i = 0; i < fps; i++) { WalkBody(cc, Vector3.forward * 3.2f * dt, dt); chair.Step(dt); Physics.SyncTransforms(); }
            }
            finally { FrontRoomsCasterChair.PlayerOverride = null; }
            var turned = Mathf.Abs(Mathf.DeltaAngle(180f, chair.transform.eulerAngles.y));
            UnityEngine.Object.DestroyImmediate(root);
            detail += ", pressed off its middle it turns " + F(turned) + " deg in a second at " + fps + " fps";
            ok &= turned > 5f && turned < 45f;
        }
        return ok ? detail : "FAIL " + detail;
    }

    static string K4RelayLegs()
    {
        var root = ChairRoom("K4 room");
        var rig = NewRig();
        var body = BodyOf(rig);
        var kinds = VertexKinds(body);
        rig.transform.SetPositionAndRotation(Vector3.zero, Quaternion.identity);
        var chair = NewChair(root, new Vector3(.15f, 0f, 1.4f), 200f);
        Physics.SyncTransforms();
        Settle(rig, 2.9f, 0f, FrontRoomsRelayRig.MotionState.Walk, .5f);
        var start = chair.transform.position;
        var deepest = -9f;
        for (var i = 0; i < 150; i++)
        {
            rig.transform.position += Vector3.forward * 1.5f * Dt;
            rig.TickAnimation(Dt, FrontRoomsRelayRig.MotionState.Walk, true, 1f);
            chair.Step(Dt);
            Physics.SyncTransforms();
            if (i % 3 != 0) continue;
            BakeWorld(body);
            for (var v = 0; v < ClipVerts.Count; v++)
                if (v < kinds.Length && kinds[v] == 2 && ClipVerts[v].y > .06f) deepest = Mathf.Max(deepest, InsideChair(chair, ClipVerts[v]));
        }
        var moved = (chair.transform.position - start).magnitude;
        var mover = chair.LastPush;
        Kill(rig);
        UnityEngine.Object.DestroyImmediate(root);
        var detail = "the Relay walked 3.75 m through the chair's place: the chair moved " + F(moved) + " m (" + mover + "), a leg vertex at most " + F(deepest) + " m inside it";
        return moved >= .3f && deepest <= .02f && mover == FrontRoomsChairPush.RelayLeg ? detail : "FAIL " + detail;
    }

    static string K5Shove()
    {
        // standing there already, and as in play: walked in at a hunt's pace, the look beginning on the tick it arrives
        var standing = K5Case(false);
        var arriving = K5Case(true);
        return (standing.StartsWith("FAIL") || arriving.StartsWith("FAIL") ? "FAIL " : "") + "standing: " + standing + " | walked in: " + arriving;
    }

    static string K5Case(bool walkIn)
    {
        var root = ChairRoom("K5 room");
        var rig = NewRig();
        var body = BodyOf(rig);
        var kinds = VertexKinds(body);
        rig.transform.SetPositionAndRotation(Vector3.zero, Quaternion.identity);
        // the desk's knee 2 m ahead; a chair rolled out in front of it, a little to the Relay's right, where its steering stops the
        // 0.30 m capsule (the footprint's edge about 0.32 m ahead of the feet)
        var spot = new Vector3(0f, 0f, 2.0f);
        var chair = NewChair(root, new Vector3(.20f, 0f, .65f), 165f);
        Physics.SyncTransforms();
        FrontRoomsRelayBody.PhysicsInEditMode = true;
        var deepest = -9f;
        var legDeepest = -9f;
        float off;
        bool pushed;
        var found = false;
        try
        {
            if (walkIn)
            {
                const float pace = 2.6f;
                const int steps = 48;
                rig.transform.position = Vector3.back * (pace * Dt * steps);
                Settle(rig, 2.9f, 0f, FrontRoomsRelayRig.MotionState.Walk, .3f);
                for (var i = 1; i <= steps; i++)
                {
                    rig.transform.position = Vector3.back * (pace * Dt * (steps - i));
                    if (i < steps) rig.TickAnimation(Dt, FrontRoomsRelayRig.MotionState.Walk, true, 1f);
                }
                Physics.SyncTransforms();
            }
            else Settle(rig, 2.9f, 0f, FrontRoomsRelayRig.MotionState.IdleListen, .5f);
            found = FrontRoomsCasterChair.Blocking(rig.transform.position, spot, FrontRoomsRelayRig.ShoveCorridor) == chair;
            var accepted = body.ShoveChair(chair, spot);
            found = found && accepted;
            for (var i = 0; i < 90; i++)
            {
                rig.TickAnimation(Dt, FrontRoomsRelayRig.MotionState.IdleListen, false, 1f);
                chair.Step(Dt);
                Physics.SyncTransforms();
                if (i % 2 != 0) continue;
                BakeWorld(body);
                for (var v = 0; v < ClipVerts.Count; v++)
                {
                    if (v >= kinds.Length) continue;
                    if (kinds[v] == 1 || kinds[v] == 3) deepest = Mathf.Max(deepest, InsideChair(chair, ClipVerts[v]));
                    // the boot meets the base at the box's edge (the box is the chair's coarse collider): 5 cm allowed there
                    else if (kinds[v] == 2 && ClipVerts[v].y > .06f) legDeepest = Mathf.Max(legDeepest, InsideChair(chair, ClipVerts[v]));
                }
            }
            pushed = body.ShovePushed;
            for (var i = 0; i < 60; i++) { chair.Step(Dt); Physics.SyncTransforms(); }
            // how far the footprint ended from the corridor's line (x = 0)
            off = Mathf.Abs(chair.transform.position.x) - .33f;
        }
        finally { FrontRoomsRelayBody.PhysicsInEditMode = false; }
        var mover = chair.LastPush;
        Kill(rig);
        UnityEngine.Object.DestroyImmediate(root);
        var detail = "in the corridor and reachable " + found + ", pushed " + pushed + " (" + mover + "), the footprint ended " + F(off) + " m off the corridor's line, an arm vertex at most " + F(deepest) + " m and a leg vertex " + F(legDeepest) + " m inside the chair's box";
        return found && pushed && mover == FrontRoomsChairPush.RelayShove && off >= .12f && deepest <= .02f && legDeepest <= .05f ? detail : "FAIL " + detail;
    }

    // A 1.0 m doorway in a wall, one chair askew in it (or two in line), the player making for its middle at the walk and at the run: past it
    // within 2.5 s of the first touch, never stuck (review 12-20: a wedged chair held them up for over 3 s in 27 % of tries).
    static string K9Doorway()
    {
        var cases = 0;
        var slowest = 0f;
        var at = "";
        var bad = 0;
        var which = "";
        foreach (var pace in new[] { 3.2f, 5.2f })
            foreach (var two in new[] { false, true })
                foreach (var yaw in new[] { 20f, 61f, 120f, 165f, 211f, 250f, 300f })
                    foreach (var x in new[] { -.15f, .05f, .25f })
                    {
                        cases++;
                        var root = ChairRoom("K9 room");
                        Box(root, "wall left", new Vector3(-2.5f, 1.2f, 0f), new Vector3(4f, 2.4f, .16f), Quaternion.identity, true);
                        Box(root, "wall right", new Vector3(2.5f, 1.2f, 0f), new Vector3(4f, 2.4f, .16f), Quaternion.identity, true);
                        var chair = NewChair(root, new Vector3(x, 0f, .12f), yaw);
                        var other = two ? NewChair(root, new Vector3(x * .5f, 0f, -.75f), yaw + 70f) : null;
                        var pgo = new GameObject("player");
                        pgo.transform.SetParent(root.transform, false);
                        var cc = pgo.AddComponent<CharacterController>();
                        cc.radius = .30f; cc.height = 1.75f; cc.center = new Vector3(0f, .875f, 0f); cc.skinWidth = .03f; cc.stepOffset = .30f;
                        pgo.transform.position = new Vector3(0f, .03f, 1.6f);
                        FrontRoomsCasterChair.PlayerOverride = cc;
                        Physics.SyncTransforms();
                        var met = -1f;
                        var past = -1f;
                        var furthest = 9f;
                        try
                        {
                            for (var i = 0; i < 360 && past < 0f; i++)
                            {
                                // (dead straight, a body that an askew chair has slid past the jamb walks into the wall)
                                var p0 = pgo.transform.position;
                                var way = Mathf.Abs(p0.x) > .15f && p0.z > .35f ? new Vector3(-p0.x, 0f, .3f - p0.z).normalized : Vector3.back;
                                WalkBody(cc, way * (pace * Dt), Dt);
                                chair.Step(Dt);
                                if (other != null) other.Step(Dt);
                                Physics.SyncTransforms();
                                var z = pgo.transform.position.z;
                                if (met < 0f && z < .85f) met = i * Dt;
                                furthest = Mathf.Min(furthest, z);
                                if (z < -1.6f) past = i * Dt;
                            }
                        }
                        finally { FrontRoomsCasterChair.PlayerOverride = null; }
                        UnityEngine.Object.DestroyImmediate(root);
                        var took = past < 0f ? 9f : past - met;
                        if (took > slowest) { slowest = took; at = "yaw " + F(yaw) + " x " + F(x) + (two ? " two chairs " : " ") + F(pace) + " m/s"; }
                        if (took > 2.5f && ++bad <= 8) which += " [yaw " + F(yaw) + " x " + F(x) + (two ? " two" : " one") + " " + F(pace) + ": " + F(took) + " s, reached z " + F(furthest) + "]";
                    }
        var detail = cases + " tries: the slowest " + F(slowest) + " s from the first touch to 1.6 m past the wall (" + at + "); " + bad + " bad" + which;
        return bad == 0 ? detail : "FAIL " + detail;
    }

    // A row of desks (one box, its front at z 0), a chair standing askew against it, the player walking along the desks into it at the walk
    // and at the run, 60 and 30 frames a second: the body never goes into the chair, the chair never jumps, the body is never thrown back
    // (review 12-20: 17 % of such walks went 0.15 to 0.6 m into it, the chair then jumping as far).
    static string K8Wedged()
    {
        var cases = 0;
        var worstIn = 0f;
        var worstJump = 0f;
        var worstBack = 0f;
        var at = "";
        var rolled = 0f;
        var bad = 0;
        var which = "";
        foreach (var fps in new[] { 60, 30 })
            foreach (var pace in new[] { 3.2f, 5.2f })
                foreach (var yaw in new[] { 130f, 150f, 170f, 200f, 215f, 235f })
                    foreach (var slant in new[] { 0f, 20f, 45f })
                        foreach (var off in new[] { .35f, .6f })
                        {
                            cases++;
                            var dt = 1f / fps;
                            var root = ChairRoom("K8 room");
                            Box(root, "desks", new Vector3(0f, .3705f, -.381f), new Vector3(20f, .741f, .762f), Quaternion.identity, true);
                            var chair = NewChair(root, Vector3.zero, yaw);
                            Physics.SyncTransforms();
                            var box = chair.GetComponent<BoxCollider>();
                            var low = 9f;
                            foreach (var sx in new[] { -.5f, .5f })
                                foreach (var sz in new[] { -.5f, .5f })
                                    low = Mathf.Min(low, box.transform.TransformPoint(box.center + new Vector3(box.size.x * sx, 0f, box.size.z * sz)).z);
                            chair.transform.position = new Vector3(0f, 0f, .02f - low);
                            var pgo = new GameObject("player");
                            pgo.transform.SetParent(root.transform, false);
                            var cc = pgo.AddComponent<CharacterController>();
                            cc.radius = .30f; cc.height = 1.75f; cc.center = new Vector3(0f, .875f, 0f); cc.skinWidth = .03f; cc.stepOffset = .30f;
                            var way = new Vector3(-Mathf.Cos(slant * Mathf.Deg2Rad), 0f, -Mathf.Sin(slant * Mathf.Deg2Rad));
                            pgo.transform.position = new Vector3(.35f, .03f, off) - way * 1.2f;
                            FrontRoomsCasterChair.PlayerOverride = cc;
                            Physics.SyncTransforms();
                            float deep = 0f, jump = 0f, back = 0f;
                            try
                            {
                                var n = Mathf.RoundToInt(3.2f / pace * 1.4f * fps);
                                for (var i = 0; i < n; i++)
                                {
                                    var was = pgo.transform.position;
                                    var chairWas = chair.transform.position;
                                    WalkBody(cc, way * (pace * dt), dt);
                                    chair.Step(dt);
                                    Physics.SyncTransforms();
                                    back = Mathf.Max(back, -Vector3.Dot(pgo.transform.position - was, way));
                                    jump = Mathf.Max(jump, (chair.transform.position - chairWas).magnitude - pace * dt * 1.6f);
                                    var c = pgo.transform.position;
                                    var near = box.ClosestPoint(new Vector3(c.x, .47f, c.z));
                                    deep = Mathf.Max(deep, cc.radius - new Vector2(near.x - c.x, near.z - c.z).magnitude);
                                }
                            }
                            finally { FrontRoomsCasterChair.PlayerOverride = null; }
                            rolled += chair.Travelled;
                            UnityEngine.Object.DestroyImmediate(root);
                            if (deep > .04f || jump > .06f || back > .05f)
                            {
                                bad++;
                                if (bad <= 6) which += " [yaw " + F(yaw) + " slant " + F(slant) + " off " + F(off) + " " + F(pace) + " m/s " + fps + " fps: in " + F(deep) + ", jump " + F(jump) + ", back " + F(back) + "]";
                            }
                            if (deep > worstIn) { worstIn = deep; at = "yaw " + F(yaw) + " slant " + F(slant) + " off " + F(off) + " at " + F(pace) + " m/s, " + fps + " fps"; }
                            worstJump = Mathf.Max(worstJump, jump);
                            worstBack = Mathf.Max(worstBack, back);
                        }
        var detail = cases + " walks: the body at most " + F(worstIn) + " m in the chair (" + at + "), the chair at most " + F(worstJump) + " m further in a frame than it is pushed, the body thrown back at most "
            + F(worstBack) + " m, the chairs rolled " + F(rolled / cases) + " m each; " + bad + " bad" + which;
        return bad == 0 ? detail : "FAIL " + detail;
    }

    // A room door's leaf (its collider: 0.05 x 2.0 x 0.85 m) swings 90 deg in 0.35 s into a chair left in its way, at 60 and at 30
    // frames a second; a chair the dressing stood 3 cm into a tall panel stays where it is.
    static string K7Leaf()
    {
        var lines = new List<string>();
        var ok = true;
        foreach (var fps in new[] { 60, 30 })
        foreach (var at in new[] { new Vector3(.45f, 0f, .42f), new Vector3(.75f, 0f, .30f) })
        {
            var root = ChairRoom("K7 room");
            var hinge = new GameObject("hinge").transform;
            hinge.SetParent(root.transform, false);
            var leafGo = new GameObject("Door leaf");
            leafGo.transform.SetParent(hinge, false);
            var leaf = leafGo.AddComponent<BoxCollider>();
            leaf.size = new Vector3(.85f, 2.0f, .05f);
            leafGo.transform.localPosition = new Vector3(.425f, 1.0f, 0f);
            var chair = NewChair(root, at, 200f);
            // the player opens it: near enough to keep the chair awake, out of its way
            var pgo = new GameObject("player");
            pgo.transform.SetParent(root.transform, false);
            var cc = pgo.AddComponent<CharacterController>();
            cc.radius = .30f; cc.height = 1.75f; cc.center = new Vector3(0f, .875f, 0f);
            pgo.transform.position = new Vector3(.4f, 0f, -.8f);
            FrontRoomsCasterChair.PlayerOverride = cc;
            Physics.SyncTransforms();
            var deepest = 0f;
            float off;
            var dt = 1f / fps;
            try
            {
                for (var i = 0; i < 5; i++) chair.Step(dt);
                var n = Mathf.RoundToInt(.35f * fps);
                for (var i = 1; i <= n + fps; i++)
                {
                    hinge.localRotation = Quaternion.Euler(0f, -90f * Mathf.Clamp01(i / (float)n), 0f);
                    chair.Step(dt);
                    Physics.SyncTransforms();
                    var b = chair.GetComponent<BoxCollider>();
                    if (Physics.ComputePenetration(b, b.transform.position, b.transform.rotation, leaf, leaf.transform.position, leaf.transform.rotation, out _, out var d)) deepest = Mathf.Max(deepest, d);
                }
                off = (chair.transform.position - at).magnitude;
            }
            finally { FrontRoomsCasterChair.PlayerOverride = null; }
            var line = fps + " fps, the chair at " + F(at.x) + ", " + F(at.z) + ": the leaf at most " + F(deepest) + " m in it after its step, moved " + F(off) + " m (" + chair.LastPush + ")";
            lines.Add(line);
            ok &= deepest <= .012f && off >= .10f;
            UnityEngine.Object.DestroyImmediate(root);
        }
        {
            var root = ChairRoom("K7 stand");
            Box(root, "tall panel", new Vector3(0f, 1f, .33f + .02f - .03f + .025f), new Vector3(2f, 2f, .05f), Quaternion.identity, true);
            var chair = NewChair(root, Vector3.zero, 180f);
            var pgo = new GameObject("player");
            pgo.transform.SetParent(root.transform, false);
            var cc = pgo.AddComponent<CharacterController>();
            cc.radius = .30f; cc.height = 1.75f; cc.center = new Vector3(0f, .875f, 0f);
            pgo.transform.position = new Vector3(0f, 0f, -1.2f);
            FrontRoomsCasterChair.PlayerOverride = cc;
            Physics.SyncTransforms();
            try { for (var i = 0; i < 60; i++) chair.Step(Dt); }
            finally { FrontRoomsCasterChair.PlayerOverride = null; }
            var off = chair.transform.position.magnitude;
            lines.Add("stood 3 cm into a panel by the dressing: moved " + F(off) + " m");
            ok &= off < .002f;
            UnityEngine.Object.DestroyImmediate(root);
        }
        var detail = string.Join(" | ", lines);
        return ok ? detail : "FAIL " + detail;
    }

    static string K6AllocChairs()
    {
        var root = ChairRoom("K6 room");
        var chairs = new List<FrontRoomsCasterChair>();
        for (var i = 0; i < 6; i++) chairs.Add(NewChair(root, new Vector3(-1.5f + i * .7f, 0f, 1.6f), i * 40f));
        var pgo = new GameObject("player");
        pgo.transform.SetParent(root.transform, false);
        var cc = pgo.AddComponent<CharacterController>();
        cc.radius = .30f; cc.height = 1.75f; cc.center = new Vector3(0f, .875f, 0f);
        pgo.transform.position = new Vector3(-1.5f, 0f, 0f);
        FrontRoomsCasterChair.PlayerOverride = cc;
        var rig = NewRig();
        rig.transform.SetPositionAndRotation(new Vector3(1.2f, 0f, 0f), Quaternion.identity);
        Physics.SyncTransforms();
        long bytes;
        try
        {
            for (var i = 0; i < 60; i++) { foreach (var c in chairs) c.Step(Dt); rig.TickAnimation(Dt, FrontRoomsRelayRig.MotionState.Walk, true, 1f); }
            var near = new List<FrontRoomsCasterChair>(8);
            var before = GC.GetAllocatedBytesForCurrentThread();
            for (var i = 0; i < 300; i++)
            {
                WalkBody(cc, Vector3.forward * 1.2f * Dt, Dt);
                rig.transform.position += Vector3.forward * 1.2f * Dt;
                rig.TickAnimation(Dt, FrontRoomsRelayRig.MotionState.Walk, true, 1f);
                for (var k = 0; k < chairs.Count; k++) chairs[k].Step(Dt);
                if (i % 50 == 0) chairs[i / 50].Shove(new Vector3(.8f, 0f, .3f), 40f, FrontRoomsChairPush.Other, chairs[i / 50].transform.position);
                FrontRoomsCasterChair.Near(rig.transform.position, 2f, near);
                Physics.SyncTransforms();
            }
            bytes = GC.GetAllocatedBytesForCurrentThread() - before;
        }
        finally { FrontRoomsCasterChair.PlayerOverride = null; }
        Kill(rig);
        UnityEngine.Object.DestroyImmediate(root);
        var detail = bytes + " bytes over 300 frames (6 chairs, a player pushing, the Relay walking, shoves, Near)";
        return bytes == 0 ? detail : "FAIL " + detail;
    }

    static string G4AllocGuards()
    {
        var rig = NewRig();
        var cam = new GameObject("viewer").transform;
        FrontRoomsRelayBody.ViewerOverride = cam;
        var root = new GameObject("G4 parts");
        Box(root, "leaf", new Vector3(.40f, .985f, .55f), new Vector3(.044f, 1.95f, .80f), Quaternion.identity, true);
        Box(root, "panel", new Vector3(0f, .76f, 1.2f), new Vector3(3f, 1.52f, .05f), Quaternion.identity, true);
        Physics.SyncTransforms();
        FrontRoomsRelayBody.PhysicsInEditMode = true;
        long bytes;
        try
        {
            for (var i = 0; i < 120; i++) { cam.position = new Vector3(0f, 1.62f, .6f); rig.TickAnimation(Dt, FrontRoomsRelayRig.MotionState.IdleListen, false, 1f); }
            var before = GC.GetAllocatedBytesForCurrentThread();
            for (var i = 0; i < 600; i++)
            {
                var phase = (i / 100) % 3;
                cam.position = phase == 0 ? new Vector3(0f, 1.62f, .45f) : phase == 1 ? new Vector3(.3f, .9f, 1.0f) : new Vector3(0f, 1.65f, .05f);
                rig.CeilingHeight = (i / 150) % 2 == 0 ? 2.9f : 2.4f;
                rig.PullOut = phase == 1 ? (i % 100) / 100f : -1f;
                rig.PullLow = (i / 300) % 2 == 0;
                rig.PullTarget = new Vector3(0f, .5f, 1.0f);
                var s = phase == 0 ? FrontRoomsRelayRig.MotionState.Run : phase == 1 ? FrontRoomsRelayRig.MotionState.IdleListen : FrontRoomsRelayRig.MotionState.Walk;
                rig.TickAnimation(Dt, s, phase == 2, 1f);
            }
            bytes = GC.GetAllocatedBytesForCurrentThread() - before;
        }
        finally { FrontRoomsRelayBody.PhysicsInEditMode = false; }
        FrontRoomsRelayBody.ViewerOverride = null;
        UnityEngine.Object.DestroyImmediate(cam.gameObject);
        UnityEngine.Object.DestroyImmediate(root);
        Kill(rig);
        var detail = bytes + " bytes over 600 ticks (a near camera, a pull-out, a leaf and a panel, physics on)";
        return bytes == 0 ? detail : "FAIL " + detail;
    }

    // ------------------------------------------------------------------ L
    /// <summary>A hostile script: every state, rapid toggles, door blows, latched Search snaps.</summary>
    static FrontRoomsRelayRig.MotionState ScriptState(float t, out bool blow, out bool finalBlow)
    {
        blow = false; finalBlow = false;
        var A = FrontRoomsRelayRig.MotionState.IdleListen;
        if (t < 4f) return A;
        if (t < 8f) return FrontRoomsRelayRig.MotionState.Search;
        if (t < 12f) return FrontRoomsRelayRig.MotionState.Walk;
        if (t < 16f) return FrontRoomsRelayRig.MotionState.Run;
        if (t < 22f)
        {
            var k = Mathf.FloorToInt((t - 16f) / .9f);
            var phase = (t - 16f) - k * .9f;
            blow = phase < Dt * .99f;
            finalBlow = blow && k == 5;
            return FrontRoomsRelayRig.MotionState.BreakDoor;
        }
        if (t < 30f)
        {
            // rapid toggles: a state change every 0.15 s
            var k = Mathf.FloorToInt((t - 22f) / .15f);
            switch (k % 5) { case 0: return FrontRoomsRelayRig.MotionState.Run; case 1: return A; case 2: return FrontRoomsRelayRig.MotionState.Search; case 3: return FrontRoomsRelayRig.MotionState.Walk; default: return FrontRoomsRelayRig.MotionState.Stagger; }
        }
        if (t < 36f) return (Mathf.FloorToInt((t - 30f) / .4f) % 2) == 0 ? FrontRoomsRelayRig.MotionState.Run : A;
        if (t < 42f) return FrontRoomsRelayRig.MotionState.Stagger;
        if (t < 50f) return (Mathf.FloorToInt((t - 42f) / 1.1f) % 2) == 0 ? FrontRoomsRelayRig.MotionState.Search : FrontRoomsRelayRig.MotionState.Run;
        return FrontRoomsRelayRig.MotionState.Walk;
    }

    /// <summary>Drives a rig with the script; returns the lens and light series.</summary>
    static void Drive(FrontRoomsRelayRig rig, float seconds, List<float> lens, List<float> light, StringBuilder csv, string tag)
    {
        var body = BodyOf(rig);
        var n = Mathf.RoundToInt(seconds / Dt);
        for (var i = 0; i < n; i++)
        {
            var t = i * Dt;
            var s = ScriptState(t, out var blow, out var final);
            if (blow) rig.DoorBlow(final ? 5 : 0, 6);
            rig.SetListenTarget(new Vector3(Mathf.Sin(t * .7f) * 6f, 1.6f, 5f));
            rig.TickAnimation(Dt, s, s == FrontRoomsRelayRig.MotionState.Walk || s == FrontRoomsRelayRig.MotionState.Run, 1f);
            var li = body.LensLight != null && body.LensLight.enabled ? body.LensLight.intensity : 0f;
            lens.Add(body.LensLevel);
            light.Add(li);
            csv?.Append(tag).Append(',').Append(F(t)).Append(',').Append(s).Append(',').Append(body.LensLevel.ToString("0.0000", IC)).Append(',').Append(body.Lens.Envelope.ToString("0.0000", IC)).Append(',').Append(li.ToString("0.0000", IC)).Append('\n');
        }
    }

    /// <summary>Independent transition count: monotonic swings of >= threshold from the last turning point.</summary>
    static List<int> Transitions(List<float> y, float threshold, out List<float> durations)
    {
        var stamps = new List<int>();
        durations = new List<float>();
        var ext = y.Count > 0 ? y[0] : 0f;
        var extIndex = 0;
        var dir = 0;
        var counted = false;
        for (var i = 1; i < y.Count; i++)
        {
            var d = y[i] - y[i - 1];
            if (Mathf.Abs(d) < 1e-6f) continue;
            var nd = d > 0 ? 1 : -1;
            if (dir != 0 && nd != dir)
            {
                if (counted) durations.Add((i - 1 - extIndex) * Dt);
                ext = y[i - 1]; extIndex = i - 1; counted = false;
            }
            if (dir == 0) { ext = y[i - 1]; extIndex = i - 1; }
            dir = nd;
            if (!counted && Mathf.Abs(y[i] - ext) >= threshold) { counted = true; stamps.Add(i); }
        }
        if (counted) durations.Add((y.Count - 1 - extIndex) * Dt);
        return stamps;
    }

    static int MaxPerWindow(List<int> stamps)
    {
        var best = 0;
        var w = Mathf.RoundToInt(1f / Dt);
        for (var i = 0; i < stamps.Count; i++)
        {
            var c = 0;
            for (var j = i; j < stamps.Count && stamps[j] - stamps[i] < w; j++) c++;
            best = Mathf.Max(best, c);
        }
        return best;
    }

    static string L1Photosafe(bool reduced)
    {
        SetReduced(reduced);
        var rig = NewRig();
        var lens = new List<float>(); var light = new List<float>();
        var csv = new StringBuilder();
        var cam = new GameObject("viewer").transform;
        cam.position = new Vector3(0f, 1.62f, 6f);
        FrontRoomsRelayBody.ViewerOverride = cam;
        Drive(rig, 60f, lens, light, csv, reduced ? "reduced" : "normal");
        FrontRoomsRelayBody.ViewerOverride = null;
        UnityEngine.Object.DestroyImmediate(cam.gameObject);
        Kill(rig);
        SetReduced(false);
        var path = Path.Combine(outDir, "lens_series.csv");
        if (!reduced) File.WriteAllText(path, "mode,t,state,lens,envelope,light\n" + csv);
        else File.AppendAllText(path, csv.ToString());
        var tl = Transitions(lens, .1f, out var durL);
        var maxLight = light.Max();
        var lightNorm = light.Select(x => maxLight > 0f ? x / FrontRoomsRelayLens.FullLightIntensity : 0f).ToList();
        var tli = Transitions(lightNorm, .1f, out var durLi);
        var wl = MaxPerWindow(tl);
        var wli = MaxPerWindow(tli);
        var detail = "lens: " + tl.Count + " transitions in 60 s, max " + wl + " per 1 s window; light: " + tli.Count + ", max " + wli + " per window";
        if (reduced)
        {
            var shortest = durL.Count > 0 ? durL.Min() : 99f;
            var shortestLi = durLi.Count > 0 ? durLi.Min() : 99f;
            detail += "; shortest swing lens " + F(shortest) + " s, light " + F(shortestLi) + " s";
            return wl <= 3 && wli <= 3 && shortest >= .5f - Dt * 1.5f && shortestLi >= .5f - Dt * 1.5f ? detail : "FAIL " + detail;
        }
        return wl <= 3 && wli <= 3 ? detail : "FAIL " + detail;
    }

    static string L3NoRadar()
    {
        var series = new List<List<float>>();
        var lights = new List<List<float>>();
        foreach (var d in new[] { 2f, 30f })
        {
            var rig = NewRig();
            var cam = new GameObject("viewer").transform;
            cam.position = new Vector3(0f, 1.62f, d);
            cam.rotation = Quaternion.LookRotation(-Vector3.forward);
            FrontRoomsRelayBody.ViewerOverride = cam;
            var lens = new List<float>(); var light = new List<float>();
            Drive(rig, 40f, lens, light, null, null);
            series.Add(lens); lights.Add(light);
            FrontRoomsRelayBody.ViewerOverride = null;
            UnityEngine.Object.DestroyImmediate(cam.gameObject);
            Kill(rig);
        }
        var maxDiff = 0f; var maxDiffLight = 0f;
        for (var i = 0; i < series[0].Count; i++)
        {
            maxDiff = Mathf.Max(maxDiff, Mathf.Abs(series[0][i] - series[1][i]));
            maxDiffLight = Mathf.Max(maxDiffLight, Mathf.Abs(lights[0][i] - lights[1][i]));
        }
        var detail = series[0].Count + " frames: max |lens(2 m) - lens(30 m)| " + maxDiff.ToString("0.000000", IC) + ", light " + maxDiffLight.ToString("0.000000", IC);
        return maxDiff == 0f && maxDiffLight == 0f ? detail : "FAIL " + detail;
    }

    static string L4Levels()
    {
        var rig = NewRig();
        var body = BodyOf(rig);
        var lines = new List<string>();
        var fails = new List<string>();
        void Check(FrontRoomsRelayRig.MotionState s, float want, bool lightOn)
        {
            for (var i = 0; i < 240; i++) rig.TickAnimation(Dt, s, false, 1f);
            var on = body.LensLight != null && body.LensLight.enabled;
            lines.Add(s + " " + F(body.LensLevel) + " light " + on + (on ? " " + F(body.LensLight.intensity) + " r " + F(body.LensLight.range) : ""));
            if (Mathf.Abs(body.LensLevel - want) > .005f || on != lightOn) fails.Add(s.ToString());
        }
        Check(FrontRoomsRelayRig.MotionState.IdleListen, FrontRoomsRelayLens.StandbyLevel, false);
        Check(FrontRoomsRelayRig.MotionState.Search, FrontRoomsRelayLens.StandbyLevel, false);
        Check(FrontRoomsRelayRig.MotionState.Walk, FrontRoomsRelayLens.WalkLevel, true);
        Check(FrontRoomsRelayRig.MotionState.Run, FrontRoomsRelayLens.FullLevel, true);
        Check(FrontRoomsRelayRig.MotionState.IdleListen, FrontRoomsRelayLens.StandbyLevel, false);
        Kill(rig);
        return (fails.Count == 0 ? "" : "FAIL " + string.Join(",", fails) + " | ") + string.Join(" | ", lines);
    }

    // A97 item 7 (structures_assets/lamp_territory/shed_look/design.md 6): the lens alone, InShed on and off.
    static string L5Shed()
    {
        var lines = new List<string>();
        var fails = new List<string>();
        foreach (var reduced in new[] { false, true })
        foreach (var s in new[] { FrontRoomsRelayRig.MotionState.IdleListen, FrontRoomsRelayRig.MotionState.Search })
        {
            var lens = new FrontRoomsRelayLens();
            lens.Reset();
            for (var i = 0; i < 120; i++) lens.Tick(Dt, s, reduced);
            var start = lens.Level;
            lens.InShed = true;
            float up = -1f, max = 0f;
            for (var i = 0; i < 180; i++)
            {
                lens.Tick(Dt, s, reduced);
                max = Mathf.Max(max, lens.Level);
                if (up < 0f && lens.Level >= FrontRoomsRelayLens.ShedStandbyLevel - .002f) up = (i + 1) * Dt;
            }
            var held = lens.Level;
            lens.InShed = false;
            float down = -1f;
            for (var i = 0; i < 180; i++)
            {
                lens.Tick(Dt, s, reduced);
                if (down < 0f && lens.Level <= FrontRoomsRelayLens.StandbyLevel + .002f) down = (i + 1) * Dt;
            }
            var tag = s + (reduced ? " RF" : "");
            lines.Add(tag + ": " + F(start) + " -> " + F(held) + " in " + F(up) + " s, back in " + F(down) + " s, max " + F(max) + ", transitions " + lens.TransitionsInWindow);
            if (Mathf.Abs(start - FrontRoomsRelayLens.StandbyLevel) > .002f || Mathf.Abs(held - FrontRoomsRelayLens.ShedStandbyLevel) > .002f || max > FrontRoomsRelayLens.ShedStandbyLevel + 1e-4f)
                fails.Add(tag + " levels");
            if (!reduced && (up < .75f || up > .87f || down < .95f || down > 1.07f)) fails.Add(tag + " timing");
            if (reduced && (up < .75f || up > 2.0f || down < .95f || down > 2.2f)) fails.Add(tag + " RF timing");
        }
        // Walk keeps 0.25 in a shed
        var walk = new FrontRoomsRelayLens();
        walk.Reset();
        walk.InShed = true;
        for (var i = 0; i < 240; i++) walk.Tick(Dt, FrontRoomsRelayRig.MotionState.Walk, false);
        lines.Add("Walk in a shed " + F(walk.Level));
        if (Mathf.Abs(walk.Level - FrontRoomsRelayLens.WalkLevel) > .005f) fails.Add("Walk");
        return (fails.Count == 0 ? "" : "FAIL " + string.Join(",", fails) + " | ") + string.Join(" | ", lines);
    }

    // ------------------------------------------------------------------ E
    static string E1Brush()
    {
        var lines = new List<string>();
        var fails = new List<string>();
        foreach (var c in new[] { new[] { 2.9f, 1f }, new[] { 2.4f, 1f }, new[] { 5.4f, 1f }, new[] { 2.9f, 0f } })
        {
            var rig = NewRig();
            var times = new List<float>();
            var t = 0f;
            var pressedAtEvent = true;
            rig.CeilingBrush += p => { times.Add(t); if (!rig.PressesCeiling) pressedAtEvent = false; };
            Settle(rig, c[0], 0f, FrontRoomsRelayRig.MotionState.Walk, 1.5f);
            var moving = c[1] > 0f;
            for (var i = 0; i < 6 * 60; i++)
            {
                t += Dt;
                if (moving) rig.transform.position += rig.transform.forward * 2.6f * Dt;
                rig.TickAnimation(Dt, FrontRoomsRelayRig.MotionState.Walk, moving, 1f);
            }
            var minGap = 99f;
            for (var i = 1; i < times.Count; i++) minGap = Mathf.Min(minGap, times[i] - times[i - 1]);
            var rate = times.Count / 6f;
            lines.Add("h " + F(c[0]) + (moving ? " walking" : " standing") + ": " + times.Count + " events (" + F(rate) + "/s), min gap " + (times.Count > 1 ? F(minGap) : "-"));
            if (c[0] > 4f || !moving) { if (times.Count > 0) fails.Add("events with h " + c[0] + " moving " + moving); }
            else
            {
                if (times.Count == 0) fails.Add("no events at h " + c[0]);
                if (rate > 2.05f || (times.Count > 1 && minGap < .5f - 1e-3f)) fails.Add("rate/gap at h " + c[0]);
                if (!pressedAtEvent) fails.Add("event while not pressed");
            }
            Kill(rig);
        }
        return (fails.Count == 0 ? "" : "FAIL " + string.Join("; ", fails) + " | ") + string.Join(" | ", lines);
    }

    static string E2Squeeze()
    {
        var rig = NewRig();
        var levels = new List<float>();
        rig.Squeeze += (p, s) => levels.Add(s);
        Settle(rig, 2.9f, 0f, FrontRoomsRelayRig.MotionState.Walk, 1f);
        for (var i = 0; i <= 120; i++)
        {
            var d = i <= 60 ? i / 60f : (120 - i) / 60f;
            rig.DoorSqueeze = d;
            rig.transform.position += rig.transform.forward * 1.2f * Dt;
            rig.TickAnimation(Dt, FrontRoomsRelayRig.MotionState.Walk, true, 1f);
        }
        Kill(rig);
        var ok = levels.Count >= 3 && levels.Count <= 5;
        for (var i = 1; i < levels.Count; i++) if (levels[i] < levels[i - 1] + .3f - 1e-3f) ok = false;
        var detail = levels.Count + " events at DoorSqueeze " + string.Join(", ", levels.Select(F)) + " (in edit mode without colliders: the fallback rule)";
        return ok ? detail : "FAIL " + detail;
    }

    static string E3Step()
    {
        var rig = NewRig();
        var body = BodyOf(rig);
        var feet = new List<int>();
        var far = 0f;
        Transform footL = null, footR = null;
        foreach (var t in rig.GetComponentsInChildren<Transform>(true)) { if (t.name == "toe_L") footL = t; if (t.name == "toe_R") footR = t; }
        rig.Step += (f, p) =>
        {
            feet.Add(f);
            var toe = f == 0 ? footL : footR;
            if (toe != null) far = Mathf.Max(far, Vector3.Distance(Flat(toe.position), Flat(p)));
        };
        Settle(rig, 2.9f, 0f, FrontRoomsRelayRig.MotionState.Walk, 1f);
        const float v = 2.6f, seconds = 6f;
        for (var i = 0; i < seconds * 60; i++)
        {
            rig.transform.position += rig.transform.forward * v * Dt;
            rig.TickAnimation(Dt, FrontRoomsRelayRig.MotionState.Walk, true, 1f);
        }
        Kill(rig);
        var alternating = true;
        for (var i = 1; i < feet.Count; i++) if (feet[i] == feet[i - 1]) alternating = false;
        var cadence = feet.Count / seconds;
        var want = v / 1.14f;
        var detail = feet.Count + " steps in " + seconds + " s (" + F(cadence) + "/s, want ~" + F(want) + "), alternating " + alternating + ", max distance event -> toe " + F(far) + " m";
        return alternating && Mathf.Abs(cadence - want) / want < .25f && far < .35f ? detail : "FAIL " + detail;
    }

    static Vector3 Flat(Vector3 v) { v.y = 0f; return v; }

#if FRONTROOMS_RELAY_V2
    // ------------------------------------------------------------------ H, S: Relay v2's picture
    const FrontRoomsRelayRig.MotionState WalkS = FrontRoomsRelayRig.MotionState.Walk, RunS = FrontRoomsRelayRig.MotionState.Run, ListenS = FrontRoomsRelayRig.MotionState.IdleListen;

    /// <summary>The hunter's LookPoint for a yaw off the rig: 6 m out at eye height.</summary>
    static Vector3 Look(FrontRoomsRelayRig rig, float yaw) => rig.transform.position + Vector3.up * 1.6f + Quaternion.AngleAxis(yaw, Vector3.up) * rig.transform.forward * 6f;

    static float Sign3(Vector3 from, Vector3 to) => Vector3.SignedAngle(Flat(from), Flat(to), Vector3.up);

    static Vector3 ModelLens(FrontRoomsRelayRig rig, FrontRoomsRelayBody body) => rig.transform.InverseTransformPoint(body.LensWorld);

    /// <summary>The lens' pitch off level, up positive.</summary>
    static float LensPitch(FrontRoomsRelayBody body) { var d = body.LensDirWorld; return Mathf.Atan2(d.y, Flat(d).magnitude) * Mathf.Rad2Deg; }

    static string H1WalkHead()
    {
        var rig = NewRig(); var body = BodyOf(rig);
        var control = NewRig("Control"); var bodyC = BodyOf(control);
        Settle(rig, 2.9f, 0f, WalkS, .5f); Settle(control, 2.9f, 0f, WalkS, .5f);
        var heading = rig.transform.forward;
        var maxLag = 0f; var maxLens = 0f; var maxBelow = 0f;
        for (var i = 0; i < 5 * 60; i++)
        {
            var yaw = FrontRoomsMapHunter.WalkSweepDegrees * Mathf.Sin(i * Dt * 2f * Mathf.PI / 3.2f);
            rig.transform.position += heading * 2.6f * Dt;
            control.transform.position += heading * 2.6f * Dt;
            rig.SetListenTarget(Look(rig, yaw));
            control.SetListenTarget(Look(control, 0f));
            rig.TickAnimation(Dt, WalkS, true, 1f);
            control.TickAnimation(Dt, WalkS, true, 1f);
            if (i < 60) continue;
            maxLag = Mathf.Max(maxLag, Mathf.Abs(body.HeadYaw - yaw));
            maxLens = Mathf.Max(maxLens, Mathf.Abs(Sign3(rig.transform.forward, body.LensDirWorld) - yaw));
            foreach (var b in new[] { "pelvis", "chest", "shrug", "hand_L", "hand_R", "foot_L", "foot_R", "neck_02" })
                maxBelow = Mathf.Max(maxBelow, (body.BoneModel(b) - bodyC.BoneModel(b)).magnitude);
        }
        Kill(rig); Kill(control);
        var detail = "the map's sweep at 2.6 m/s: head lag max " + F(maxLag) + " deg, lens off the look max " + F(maxLens) + " deg (the chest's gait twist is in that), neck_02 and everything below moved " + F(maxBelow) + " m against a control";
        return maxLag <= 12f && maxLens <= 16f && maxBelow <= .002f ? detail : "FAIL " + detail;
    }

    static string H2Limit()
    {
        var rig = NewRig(); var body = BodyOf(rig);
        Settle(rig, 2.9f, 0f, WalkS, .5f);
        var heading = rig.transform.forward;
        var maxYaw = 0f; var maxLens = 0f; var maxStep = 0f; var last = body.HeadYaw;
        for (var i = 0; i < 8 * 60; i++)
        {
            rig.transform.position += heading * 2.6f * Dt;
            rig.SetListenTarget(Look(rig, i * Dt * 120f));
            rig.TickAnimation(Dt, WalkS, true, 1f);
            maxYaw = Mathf.Max(maxYaw, Mathf.Abs(body.HeadYaw));
            maxLens = Mathf.Max(maxLens, Mathf.Abs(Sign3(heading, body.LensDirWorld)));
            maxStep = Mathf.Max(maxStep, Mathf.Abs(body.HeadYaw - last));
            last = body.HeadYaw;
        }
        Kill(rig);
        var limit = FrontRoomsRelayBody.HeadLimitDegrees;
        var detail = "target right round twice: head max " + F(maxYaw) + " deg (limit " + F(limit) + ", map " + F(FrontRoomsMapHunter.HeadLimitDegrees) + "), lens max " + F(maxLens) + " deg, largest frame step " + F(maxStep) + " deg (top speed " + F(FrontRoomsRelayBody.HeadTopSpeed * Dt) + ")";
        return Mathf.Approximately(limit, FrontRoomsMapHunter.HeadLimitDegrees) && maxYaw <= limit + 1e-3f && maxLens <= limit + 4f && maxStep <= FrontRoomsRelayBody.HeadTopSpeed * Dt + .02f ? detail : "FAIL " + detail;
    }

    static string H3NoPop()
    {
        var rig = NewRig(); var body = BodyOf(rig);
        var cam = new GameObject("viewer").transform;
        FrontRoomsRelayBody.ViewerOverride = cam;
        Settle(rig, 2.9f, 0f, WalkS, .5f);
        // the game's order, the head continuous (LookYaw moves at 180 deg/s at most); seconds, state, hold, walking
        var steps = new[]
        {
            new object[] { 2.1f, WalkS, FrontRoomsRelayRig.HoldKind.None },
            new object[] { .7f, ListenS, FrontRoomsRelayRig.HoldKind.LockOn },
            new object[] { 1.8f, RunS, FrontRoomsRelayRig.HoldKind.None },
            new object[] { 1.7f, WalkS, FrontRoomsRelayRig.HoldKind.None },
            new object[] { .9f, ListenS, FrontRoomsRelayRig.HoldKind.Almost },
            new object[] { .4f, ListenS, FrontRoomsRelayRig.HoldKind.LockOn },
            new object[] { .35f, ListenS, FrontRoomsRelayRig.HoldKind.None },
            new object[] { 1.3f, WalkS, FrontRoomsRelayRig.HoldKind.None },
            new object[] { 1.7f, ListenS, FrontRoomsRelayRig.HoldKind.LockOn },
            new object[] { 1.2f, RunS, FrontRoomsRelayRig.HoldKind.None },
            new object[] { .6f, FrontRoomsRelayRig.MotionState.Stagger, FrontRoomsRelayRig.HoldKind.None },
            new object[] { 1.2f, WalkS, FrontRoomsRelayRig.HoldKind.None },
        };
        var look = 0f; var t = 0f;
        var lastYaw = body.HeadYaw; var lastLens = ModelLens(rig, body);
        var maxYaw = 0f; var maxLens = 0f; var lensAt = ""; var changes = 0;
        for (var k = 0; k < steps.Length; k++)
        {
            var seconds = (float)steps[k][0];
            var s = (FrontRoomsRelayRig.MotionState)steps[k][1];
            var hold = (FrontRoomsRelayRig.HoldKind)steps[k][2];
            changes++;
            var frames = Mathf.RoundToInt(seconds / Dt);
            for (var i = 0; i < frames; i++)
            {
                t += Dt;
                var moving = s == WalkS || s == RunS;
                if (moving) rig.transform.position += rig.transform.forward * (s == RunS ? 4.2f : 2.6f) * Dt;
                cam.position = rig.transform.position + rig.transform.forward * 8f + Vector3.up * 1.62f + rig.transform.right * 3f;
                var goal = s == WalkS ? 40f * Mathf.Sin(t * 2f * Mathf.PI / 3.2f) : hold != FrontRoomsRelayRig.HoldKind.None ? 25f : 0f;
                look = Mathf.MoveTowards(look, goal, 180f * Dt);
                rig.SetListenTarget(Look(rig, look));
                rig.HoldOverride = hold;
                rig.TickAnimation(Dt, s, moving, 1f);
                var plainListen = s == ListenS && hold == FrontRoomsRelayRig.HoldKind.None;   // the latched snaps are the design there
                var stagger = s == FrontRoomsRelayRig.MotionState.Stagger;
                var lens = ModelLens(rig, body);
                if (!plainListen && !stagger)
                {
                    maxYaw = Mathf.Max(maxYaw, Mathf.Abs(body.HeadYaw - lastYaw));
                    var d = (lens - lastLens).magnitude;
                    if (d > maxLens) { maxLens = d; lensAt = s + "/" + hold + " frame " + i; }
                }
                lastYaw = body.HeadYaw; lastLens = lens;
            }
        }
        rig.HoldOverride = null;
        FrontRoomsRelayBody.ViewerOverride = null;
        UnityEngine.Object.DestroyImmediate(cam.gameObject);
        Kill(rig);
        var detail = changes + " states in a row: largest head step " + F(maxYaw) + " deg per frame, largest lens step " + F(maxLens) + " m per frame (" + lensAt + ")";
        return maxYaw <= FrontRoomsRelayBody.HeadTopSpeed * Dt + .02f && maxLens <= .06f ? detail : "FAIL " + detail;
    }

    static string H4Door()
    {
        var rig = NewRig(); var body = BodyOf(rig);
        Settle(rig, 2.9f, 0f, WalkS, 1f);
        // a real doorway, 3.2 m ahead: in the game the rig's header probe starts the door weight up to 1.6 m out, the map's DoorSqueeze only from 0.6 m
        var wall = DoorWall(rig.transform.position + rig.transform.forward * 3.2f, rig.transform.rotation);
        FrontRoomsRelayBody.PhysicsInEditMode = true;
        const float v = 2.6f;
        var s = -3.2f; var inDoor = 0f;
        var before = 0f; var keysAt = 0f; var lensOff = 0f;
        while (s < 1.2f)
        {
            s += v * Dt;
            rig.transform.position += rig.transform.forward * v * Dt;
            rig.DoorSqueeze = Mathf.Clamp01(1f - Mathf.Abs(s) / .6f);
            rig.SetListenTarget(Look(rig, 40f));
            rig.TickAnimation(Dt, WalkS, true, 1f);
            if (keysAt == 0f && body.DoorWeight > 0f) keysAt = s;
            // the std hood leads the axis by about 0.8 m: from there it is in the doorway
            if (s >= -.85f && s <= .3f)
            {
                inDoor = Mathf.Max(inDoor, Mathf.Abs(body.HeadYaw));
                lensOff = Mathf.Max(lensOff, Mathf.Abs(Vector3.Dot(body.LensWorld - rig.transform.position, rig.transform.right)));
            }
            if (s < -1.7f + v * Dt * 2f || body.DoorWeight <= 0f) before = Mathf.Max(before, Mathf.Abs(body.HeadYaw));
        }
        FrontRoomsRelayBody.PhysicsInEditMode = false;
        UnityEngine.Object.DestroyImmediate(wall);
        Kill(rig);
        var detail = "a 40 deg look through a door (probe on, wall): door weight up at " + F(keysAt) + " m, head up to " + F(before) + " deg before the keys, at most " + F(inDoor) + " deg and " + F(lensOff) + " m off the axis with the hood in the doorway";
        return keysAt < -1f && inDoor <= 8f && before >= 20f ? detail : "FAIL " + detail;
    }

    /// <summary>A wall across the way at <paramref name="at"/>, 0.16 m thick, with a door 1 m wide and 2.2 m high on its centre: the map's header, for the rig's probe.</summary>
    static GameObject DoorWall(Vector3 at, Quaternion facing)
    {
        var wall = new GameObject("H4 wall");
        wall.transform.SetPositionAndRotation(at, facing);
        var left = wall.AddComponent<BoxCollider>(); left.center = new Vector3(-3f, 1.1f, 0f); left.size = new Vector3(5f, 2.2f, .16f);
        var right = wall.AddComponent<BoxCollider>(); right.center = new Vector3(3f, 1.1f, 0f); right.size = new Vector3(5f, 2.2f, .16f);
        var header = wall.AddComponent<BoxCollider>(); header.center = new Vector3(0f, 3.6f, 0f); header.size = new Vector3(11f, 2.8f, .16f);
        Physics.SyncTransforms();
        return wall;
    }

    static string S1SquareUp()
    {
        var lines = new List<string>();
        var fails = new List<string>();
        var ceiling = 2.9f;
        // what plain Listen looks like, for the difference
        var plain = NewRig();
        Settle(plain, ceiling, 0f, ListenS, 2f);
        var listenHand = BodyOf(plain).BoneModel("hand_R").y;
        var listenPitch = LensPitch(BodyOf(plain));
        Kill(plain);
        foreach (var holdSeconds in new[] { .35f, .7f, 1.7f })
        {
            var rig = NewRig(); var body = BodyOf(rig);
            var cam = new GameObject("viewer").transform;
            FrontRoomsRelayBody.ViewerOverride = cam;
            rig.transform.SetPositionAndRotation(Vector3.zero, Quaternion.identity);
            Settle(rig, ceiling, 0f, WalkS, .5f);
            for (var i = 0; i < 60; i++) { rig.transform.position += Vector3.forward * 2.6f * Dt; rig.SetListenTarget(Look(rig, 0f)); rig.TickAnimation(Dt, WalkS, true, 1f); }
            var walkPitch = LensPitch(body);
            // the player is 5 m off, 60 deg to the right of the heading: the game turns the transform to Heading at 360 deg/s, the head on LookPoint
            var player = rig.transform.position + Quaternion.AngleAxis(60f, Vector3.up) * Vector3.forward * 5f;
            cam.position = player + Vector3.up * 1.62f;
            var reached = -1f; var pitch03 = 0f;
            var frames = Mathf.RoundToInt(holdSeconds / Dt);
            for (var i = 0; i < frames; i++)
            {
                var to = Quaternion.LookRotation(Flat(player - rig.transform.position));
                rig.transform.rotation = Quaternion.RotateTowards(rig.transform.rotation, to, 360f * Dt);
                rig.SetListenTarget(rig.transform.position + Vector3.up * 1.6f + Flat(player - rig.transform.position).normalized * 6f);
                rig.HoldOverride = FrontRoomsRelayRig.HoldKind.LockOn;
                rig.TickAnimation(Dt, ListenS, false, 1f);
                if (reached < 0f && body.SquareWeight >= .999f) reached = (i + 1) * Dt;
                if (i * Dt <= .3f) pitch03 = LensPitch(body);
            }
            var pitch = LensPitch(body);
            var off = Mathf.Abs(Sign3(body.LensDirWorld, player - body.LensWorld));
            var hand = body.BoneModel("hand_R").y;
            var lineFails = new List<string>();
            if (reached < 0f && holdSeconds >= .2f + Dt || reached > .2f + 2f * Dt) lineFails.Add("weight 1 at " + F(reached));
            if (pitch - walkPitch < 12f) lineFails.Add("lift " + F(pitch - walkPitch));
            if (holdSeconds >= .7f && hand > 1.75f) lineFails.Add("hand " + F(hand));
            if (holdSeconds >= .7f && body.ListenWeight > 0f) lineFails.Add("listen " + F(body.ListenWeight));
            if (holdSeconds >= .7f && off > 6f) lineFails.Add("aim off " + F(off));
            if (holdSeconds >= 1.7f && pitch - pitch03 < 2f) lineFails.Add("beat " + F(pitch - pitch03));
            if (body.CatchWeight > 0f) lineFails.Add("catch weight in a 5 m hold");
            lines.Add("hold " + F(holdSeconds) + ": weight 1 at " + F(reached) + " s, lens pitch " + F(walkPitch) + " (walk) -> " + F(pitch) + ", aim off the player " + F(off) + " deg, hand_R " + F(hand) + " m (plain Listen " + F(listenHand) + ", pitch " + F(listenPitch) + ")");
            if (lineFails.Count > 0) fails.Add("hold " + F(holdSeconds) + " " + string.Join(", ", lineFails));
            rig.HoldOverride = null;
            FrontRoomsRelayBody.ViewerOverride = null;
            UnityEngine.Object.DestroyImmediate(cam.gameObject);
            Kill(rig);
        }
        return (fails.Count == 0 ? "" : "FAIL " + string.Join("; ", fails) + " | ") + string.Join(" | ", lines);
    }

    static void SettleHold(FrontRoomsRelayRig rig, float h, float face, float seconds)
    {
        FaceField.SetValue(rig, face);
        rig.CeilingHeight = h;
        rig.DoorSqueeze = 0f;
        rig.HoldOverride = FrontRoomsRelayRig.HoldKind.LockOn;
        var n = Mathf.RoundToInt(seconds / Dt);
        for (var i = 0; i < n; i++) { rig.SetListenTarget(Look(rig, 0f)); rig.TickAnimation(Dt, ListenS, false, 1f); }
    }

    static string S2Envelope()
    {
        var lines = new List<string>();
        var fails = new List<string>();
        foreach (var c in new[] { new[] { 2.4f, 0f }, new[] { 2.4f, 1f }, new[] { 2.9f, 0f }, new[] { 2.9f, 1f }, new[] { 5.4f, 0f } })
        {
            var rig = NewRig(); var body = BodyOf(rig);
            Settle(rig, c[0], c[1], WalkS, 3f);
            SettleHold(rig, c[0], c[1], 1.7f);
            var top = BakeTop(body, out _, Vector3.zero);
            var pinned = c[0] < 4f;
            if (pinned && top > c[0] + .005f) fails.Add("h " + F(c[0]) + " face " + F(c[1]) + " top " + F(top));
            if (!pinned && top > 3.45f) fails.Add("tall top " + F(top));
            lines.Add("h " + F(c[0]) + " face " + F(c[1]) + ": top " + F(top) + ", pin " + F(body.PinOffset) + ", lens " + F(body.LensWorld.y) + " m, pitch " + F(LensPitch(body)));
            rig.HoldOverride = null;
            Kill(rig);
        }
        // a touch lock-on: the camera inside the catch's reach, in the hold
        foreach (var dist in new[] { .7f, 1.3f })
        {
            var rig = NewRig(); var body = BodyOf(rig);
            var cam = new GameObject("viewer").transform;
            FrontRoomsRelayBody.ViewerOverride = cam;
            rig.transform.SetPositionAndRotation(Vector3.zero, Quaternion.identity);
            cam.position = new Vector3(0f, 1.62f, dist);
            cam.rotation = Quaternion.LookRotation(-Vector3.forward);
            Settle(rig, 2.9f, 0f, WalkS, 1f);
            SettleHold(rig, 2.9f, 0f, 1.7f);
            BakeTop(body, out var minDist, cam.position);
            var lensDist = Vector3.Distance(body.LensWorld, cam.position);
            if (lensDist < .29f || minDist < .145f) fails.Add("hold at " + F(dist) + ": lens " + F(lensDist) + " vertex " + F(minDist));
            lines.Add("hold at " + F(dist) + " m: lens " + F(lensDist) + ", nearest vertex " + F(minDist) + ", pull " + F(body.Clearance));
            rig.HoldOverride = null;
            FrontRoomsRelayBody.ViewerOverride = null;
            UnityEngine.Object.DestroyImmediate(cam.gameObject);
            Kill(rig);
        }
        return (fails.Count == 0 ? "" : "FAIL " + string.Join("; ", fails) + " | ") + string.Join(" | ", lines);
    }

    static string S3Freeze()
    {
        var fails = new List<string>();
        var maxDrift = 0f; var maxJump = 0f; var bestStride = 0f;
        // several stop phases
        for (var run = 0; run < 5; run++)
        {
            var rig = NewRig(); var body = BodyOf(rig);
            Settle(rig, 2.9f, 0f, WalkS, .5f);
            var frames = 70 + run * 7;
            for (var i = 0; i < frames; i++) { rig.transform.position += rig.transform.forward * 2.6f * Dt; rig.SetListenTarget(Look(rig, 0f)); rig.TickAnimation(Dt, WalkS, true, 1f); }
            var lastL = rig.transform.TransformPoint(body.BoneModel("foot_L"));
            var lastR = rig.transform.TransformPoint(body.BoneModel("foot_R"));
            Vector3 atL = lastL, atR = lastR;
            for (var i = 0; i < 102; i++)
            {
                rig.HoldOverride = FrontRoomsRelayRig.HoldKind.LockOn;
                rig.SetListenTarget(Look(rig, 0f));
                rig.TickAnimation(Dt, ListenS, false, 1f);
                var l = rig.transform.TransformPoint(body.BoneModel("foot_L"));
                var r = rig.transform.TransformPoint(body.BoneModel("foot_R"));
                maxJump = Mathf.Max(maxJump, Mathf.Max((l - lastL).magnitude, (r - lastR).magnitude));
                if (i == 15) { atL = l; atR = r; }
                if (i > 15) maxDrift = Mathf.Max(maxDrift, Mathf.Max((l - atL).magnitude, (r - atR).magnitude));
                lastL = l; lastR = r;
            }
            bestStride = Mathf.Max(bestStride, Mathf.Abs(lastL.z - lastR.z));
            rig.HoldOverride = null;
            Kill(rig);
        }
        // a turn over planted feet, the game's 360 deg/s
        var turner = NewRig(); var turnerBody = BodyOf(turner);
        Settle(turner, 2.9f, 0f, WalkS, .5f);
        for (var i = 0; i < 80; i++) { turner.transform.position += turner.transform.forward * 2.6f * Dt; turner.SetListenTarget(Look(turner, 0f)); turner.TickAnimation(Dt, WalkS, true, 1f); }
        var target = turner.transform.rotation * Quaternion.Euler(0f, 150f, 0f);
        var worstReach = 0f;
        for (var i = 0; i < 102; i++)
        {
            turner.transform.rotation = Quaternion.RotateTowards(turner.transform.rotation, target, 360f * Dt);
            turner.HoldOverride = FrontRoomsRelayRig.HoldKind.LockOn;
            turner.SetListenTarget(Look(turner, 0f));
            turner.TickAnimation(Dt, ListenS, false, 1f);
            worstReach = Mathf.Max(worstReach, Flat(turnerBody.BoneModel("foot_L")).magnitude);
            worstReach = Mathf.Max(worstReach, Flat(turnerBody.BoneModel("foot_R")).magnitude);
        }
        var steps = turnerBody.PlantSteps;
        turner.HoldOverride = null;
        Kill(turner);
        if (maxDrift > .02f) fails.Add("drift " + F(maxDrift));
        if (maxJump > .09f) fails.Add("jump " + F(maxJump));
        if (steps < 2) fails.Add("steps " + steps);
        if (worstReach > 1.1f) fails.Add("reach " + F(worstReach));
        var detail = "5 stop phases: foot drift after 0.25 s max " + F(maxDrift) + " m, largest foot step in a frame " + F(maxJump) + " m, widest stride held " + F(bestStride) + " m; a 150 deg turn over planted feet: " + steps + " steps, foot at most " + F(worstReach) + " m off the axis";
        return fails.Count == 0 ? detail : "FAIL " + string.Join("; ", fails) + " | " + detail;
    }

    static string S4Almost()
    {
        var fails = new List<string>();
        var rig = NewRig(); var body = BodyOf(rig);
        Settle(rig, 2.9f, 0f, WalkS, .5f);
        for (var i = 0; i < 60; i++) { rig.transform.position += rig.transform.forward * 2.6f * Dt; rig.SetListenTarget(Look(rig, 0f)); rig.TickAnimation(Dt, WalkS, true, 1f); }
        var walkPitch = LensPitch(body);
        var maxListen = 0f;
        for (var i = 0; i < 60; i++)
        {
            rig.HoldOverride = FrontRoomsRelayRig.HoldKind.Almost;
            rig.SetListenTarget(Look(rig, 37.5f));
            rig.TickAnimation(Dt, ListenS, false, 1f);
            maxListen = Mathf.Max(maxListen, body.ListenWeight);
        }
        var yaw = body.HeadYaw; var weight = body.SquareWeight; var pitch = LensPitch(body);
        if (maxListen > 0f) fails.Add("the glove rose: listen " + F(maxListen));
        if (!Mathf.Approximately(weight, FrontRoomsRelayBody.AlmostShare)) fails.Add("weight " + F(weight));
        if (Mathf.Abs(yaw - 37.5f) > 1f) fails.Add("yaw " + F(yaw) + " (a 15 deg latch would stand at 30 or 45)");
        var line = "from a walk: weight " + F(weight) + ", listen " + F(maxListen) + ", head " + F(yaw) + " deg on a 37.5 deg look, lens pitch " + F(walkPitch) + " -> " + F(pitch);
        rig.HoldOverride = null;
        Kill(rig);
        // from Listen the glove stays up
        var rig2 = NewRig(); var body2 = BodyOf(rig2);
        Settle(rig2, 2.9f, 0f, ListenS, 1f);
        var minListen = 1f;
        for (var i = 0; i < 60; i++)
        {
            rig2.HoldOverride = FrontRoomsRelayRig.HoldKind.Almost;
            rig2.SetListenTarget(Look(rig2, 20f));
            rig2.TickAnimation(Dt, ListenS, false, 1f);
            minListen = Mathf.Min(minListen, body2.ListenWeight);
        }
        rig2.HoldOverride = null;
        Kill(rig2);
        if (minListen < 1f) fails.Add("the glove fell: listen " + F(minListen));
        line += "; from Listen the glove stays, listen " + F(minListen);
        return fails.Count == 0 ? line : "FAIL " + string.Join("; ", fails) + " | " + line;
    }

    static void LensScript(float camDistance, bool holds, List<float> lens, List<float> light)
    {
        var rig = NewRig(); var body = BodyOf(rig);
        var cam = new GameObject("viewer").transform;
        cam.position = new Vector3(0f, 1.62f, camDistance);
        cam.rotation = Quaternion.LookRotation(-Vector3.forward);
        FrontRoomsRelayBody.ViewerOverride = cam;
        for (var i = 0; i < 16 * 60; i++)
        {
            var t = i * Dt;
            var cycle = t % 5.3f;
            var s = cycle < 2f ? WalkS : cycle < 3.7f ? ListenS : cycle < 4.7f ? RunS : ListenS;
            var hold = !holds || s != ListenS ? FrontRoomsRelayRig.HoldKind.None : cycle < 3.7f ? FrontRoomsRelayRig.HoldKind.LockOn : FrontRoomsRelayRig.HoldKind.Almost;
            rig.HoldOverride = hold;
            rig.SetListenTarget(Look(rig, 20f * Mathf.Sin(t)));
            rig.TickAnimation(Dt, s, s == WalkS || s == RunS, 1f);
            lens.Add(body.LensLevel);
            light.Add(body.LensLight != null && body.LensLight.enabled ? body.LensLight.intensity : 0f);
        }
        rig.HoldOverride = null;
        FrontRoomsRelayBody.ViewerOverride = null;
        UnityEngine.Object.DestroyImmediate(cam.gameObject);
        Kill(rig);
    }

    static string S5Lens()
    {
        var near = new List<float>(); var nearLight = new List<float>();
        var far = new List<float>(); var farLight = new List<float>();
        var none = new List<float>(); var noneLight = new List<float>();
        LensScript(2f, true, near, nearLight);
        LensScript(30f, true, far, farLight);
        LensScript(30f, false, none, noneLight);
        var diffRadar = 0f; var diffHold = 0f;
        for (var i = 0; i < near.Count; i++)
        {
            diffRadar = Mathf.Max(diffRadar, Mathf.Max(Mathf.Abs(near[i] - far[i]), Mathf.Abs(nearLight[i] - farLight[i])));
            diffHold = Mathf.Max(diffHold, Mathf.Max(Mathf.Abs(far[i] - none[i]), Mathf.Abs(farLight[i] - noneLight[i])));
        }
        var perWindow = MaxPerWindow(Transitions(near, .1f, out _));
        // the end of a 1.7 s hold in a steady standby
        var rig = NewRig(); var body = BodyOf(rig);
        for (var i = 0; i < 120; i++) rig.TickAnimation(Dt, WalkS, false, 1f);
        rig.HoldOverride = FrontRoomsRelayRig.HoldKind.LockOn;
        for (var i = 0; i < 102; i++) { rig.SetListenTarget(Look(rig, 0f)); rig.TickAnimation(Dt, ListenS, false, 1f); }
        var level = body.LensLevel;
        rig.HoldOverride = null;
        Kill(rig);
        var detail = near.Count + " frames: max |2 m - 30 m| " + diffRadar.ToString("0.000000", IC) + ", max |holds - no holds| " + diffHold.ToString("0.000000", IC) + ", " + perWindow + " transitions at most per 1 s; a 1.7 s hold ends at " + F(level);
        return diffRadar == 0f && diffHold == 0f && perWindow <= 3 && Mathf.Abs(level - FrontRoomsRelayLens.StandbyLevel) < .005f ? detail : "FAIL " + detail;
    }

    static string S6Reveal()
    {
        float Turned(FrontRoomsRelayRig.HoldKind hold, FrontRoomsRelayRig.MotionState s, out float pull)
        {
            var rig = NewRig(); var body = BodyOf(rig);
            var cam = new GameObject("viewer").transform;
            FrontRoomsRelayBody.ViewerOverride = cam;
            rig.transform.SetPositionAndRotation(Vector3.zero, Quaternion.identity);
            cam.position = new Vector3(100f, 1.62f, 0f);
            Settle(rig, 2.9f, 0f, s, .6f);
            rig.HoldOverride = hold;
            for (var i = 0; i < 60; i++) { rig.SetListenTarget(Look(rig, 0f)); rig.TickAnimation(Dt, s, false, 1f); }
            var before = body.LensDirWorld;
            // a viewer 1.0 m from the hood, to its left: behind a lite, or simply unnoticed
            cam.position = body.LensWorld + Vector3.left * 1f;
            for (var i = 0; i < 30; i++) { rig.SetListenTarget(Look(rig, 0f)); rig.TickAnimation(Dt, s, false, 1f); }
            var angle = Vector3.Angle(before, body.LensDirWorld);
            pull = body.CatchWeight;
            rig.HoldOverride = null;
            FrontRoomsRelayBody.ViewerOverride = null;
            UnityEngine.Object.DestroyImmediate(cam.gameObject);
            Kill(rig);
            return angle;
        }
        var plain = Turned(FrontRoomsRelayRig.HoldKind.None, ListenS, out var plainW);
        var held = Turned(FrontRoomsRelayRig.HoldKind.LockOn, ListenS, out var heldW);
        var detail = "viewer 1 m to the side: plain Listen turns the lens " + F(plain) + " deg (catch weight " + F(plainW) + ", the clearance stays), the lock-on's hold " + F(held) + " deg (weight " + F(heldW) + ")";
        return plain <= 16f && held >= 18f && plainW > .5f ? detail : "FAIL " + detail;
    }

    static string G3Alloc()
    {
        var rig = NewRig();
        var cam = new GameObject("viewer").transform;
        cam.position = new Vector3(0f, 1.62f, 4f);
        FrontRoomsRelayBody.ViewerOverride = cam;
        for (var i = 0; i < 120; i++) { rig.transform.position += rig.transform.forward * 2.6f * Dt; rig.TickAnimation(Dt, WalkS, true, 1f); }
        var before = GC.GetAllocatedBytesForCurrentThread();
        for (var i = 0; i < 600; i++)
        {
            var phase = (i / 60) % 4;
            var s = phase == 0 ? WalkS : phase == 1 ? ListenS : phase == 2 ? ListenS : RunS;
            rig.HoldOverride = phase == 1 ? FrontRoomsRelayRig.HoldKind.LockOn : phase == 2 ? FrontRoomsRelayRig.HoldKind.Almost : FrontRoomsRelayRig.HoldKind.None;
            rig.SetListenTarget(new Vector3(Mathf.Sin(i * .1f) * 6f, 1.6f, 6f));
            if (phase == 0 || phase == 3) rig.transform.position += rig.transform.forward * 2.6f * Dt;
            rig.TickAnimation(Dt, s, phase == 0 || phase == 3, 1f);
        }
        var bytes = GC.GetAllocatedBytesForCurrentThread() - before;
        rig.HoldOverride = null;
        FrontRoomsRelayBody.ViewerOverride = null;
        UnityEngine.Object.DestroyImmediate(cam.gameObject);
        Kill(rig);
        var detail = bytes + " bytes over 600 ticks (walk head, hold, almost, run)";
        return bytes == 0 ? detail : "FAIL " + detail;
    }
#else
    static string V0Off()
    {
        var t = typeof(FrontRoomsRelayRig);
        var leaked = t.GetNestedType("HoldKind") != null || t.GetProperty("HoldNow") != null || typeof(FrontRoomsRelayBody).GetProperty("SquareWeight") != null;
        return leaked ? "FAIL the hold API compiled with the define off" : "no HoldKind, no HoldNow, no SquareWeight: main's text (unifdef -U proves it in the package)";
    }
#endif

    // ------------------------------------------------------------------ G
    static string G1Alloc()
    {
        var rig = NewRig();
        var cam = new GameObject("viewer").transform;
        cam.position = new Vector3(0f, 1.62f, 4f);
        FrontRoomsRelayBody.ViewerOverride = cam;
        for (var i = 0; i < 120; i++) { rig.transform.position += rig.transform.forward * 2.6f * Dt; rig.TickAnimation(Dt, FrontRoomsRelayRig.MotionState.Walk, true, 1f); }
        var before = GC.GetAllocatedBytesForCurrentThread();
        for (var i = 0; i < 600; i++)
        {
            var s = (i / 90) % 4 == 0 ? FrontRoomsRelayRig.MotionState.Walk : (i / 90) % 4 == 1 ? FrontRoomsRelayRig.MotionState.Run : (i / 90) % 4 == 2 ? FrontRoomsRelayRig.MotionState.Search : FrontRoomsRelayRig.MotionState.IdleListen;
            rig.CeilingHeight = (i / 150) % 2 == 0 ? 2.9f : 2.4f;
            rig.DoorSqueeze = Mathf.Clamp01(1f - Mathf.Abs((i % 200) - 100) / 40f);
            rig.transform.position += rig.transform.forward * 2.6f * Dt;
            rig.TickAnimation(Dt, s, true, 1f);
        }
        var bytes = GC.GetAllocatedBytesForCurrentThread() - before;
        FrontRoomsRelayBody.ViewerOverride = null;
        UnityEngine.Object.DestroyImmediate(cam.gameObject);
        Kill(rig);
        var detail = bytes + " bytes over 600 ticks (state, ceiling and door changes)";
        return bytes == 0 ? detail : "FAIL " + detail;
    }

    static string G2Cost()
    {
        var rig = NewRig();
        var body = BodyOf(rig);
        var cam = new GameObject("viewer").transform;
        cam.position = new Vector3(0f, 1.62f, 4f);
        FrontRoomsRelayBody.ViewerOverride = cam;
        double sum = 0, worst = 0;
        var n = 0;
        var sw = new System.Diagnostics.Stopwatch();
        double rigSum = 0;
        for (var i = 0; i < 900; i++)
        {
            rig.transform.position += rig.transform.forward * 2.6f * Dt;
            sw.Restart();
            rig.TickAnimation(Dt, (i / 120) % 2 == 0 ? FrontRoomsRelayRig.MotionState.Walk : FrontRoomsRelayRig.MotionState.Run, true, 1f);
            sw.Stop();
            if (i < 120) continue;
            sum += body.LastTickMs; worst = Math.Max(worst, body.LastTickMs); n++;
            rigSum += sw.Elapsed.TotalMilliseconds;
        }
        FrontRoomsRelayBody.ViewerOverride = null;
        UnityEngine.Object.DestroyImmediate(cam.gameObject);
        Kill(rig);
        var mean = sum / n;
        return "body tick mean " + mean.ToString("0.000", IC) + " ms, worst " + worst.ToString("0.000", IC) + " ms, whole TickAnimation mean " + (rigSum / n).ToString("0.000", IC)
               + " ms over " + n + " ticks (edit mode, wall time; budget 0.25 ms; the report marks it UNDER LOAD at load > 32)";
    }
}
