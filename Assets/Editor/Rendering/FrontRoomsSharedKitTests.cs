using System.Collections.Generic;
using System.IO;
using System.Linq;
using FrontRooms.Map;
using UnityEditor;
using UnityEngine;
using UnityEngine.Rendering;

/// <summary>
/// Checks on the kit models shared with the Unreal build (their sidecars and slots: FrontRoomsKitImporter; their further forms:
/// FrontRoomsKitLibrary.FormAt), edit mode:
/// - every slot of every kit model wears a project material, a worn slot the plain finish; no shared model keeps a UV set but the first;
/// - a further form has its model's bounds, colliders, anchors, levels and switch heights, and is no kit of its own (AllNames);
/// - the form follows from the place in the map: the numbers the Unreal game logged, the same wherever the map lies, all forms met alike;
/// - Spawn: only a caller that furnishes gets a form; the name and the colliders stay the model's;
/// - the phone tier's models (Assets/PhoneKits) have the levels, the size, the colliders and the anchors of the models they stand in for, and wear
///   no print sheet whose layout has changed; with a phone build target, the kits really draw them;
/// - the bumper rail ends in its caps, whichever way its tiles are counted.
/// Headless: -executeMethod FrontRoomsSharedKitTests.RunBatch -quit (throws on FAIL).
/// </summary>
public static class FrontRoomsSharedKitTests
{
    static int passed, failed;

    static void Check(bool ok, string what)
    {
        if (ok) passed++; else failed++;
        if (ok) Debug.Log("[SharedKit] ok   " + what);
        else Debug.LogError("[SharedKit] FAIL " + what);
    }

    [MenuItem("FrontRooms/Rendering/Test shared kit models")]
    static void Menu() => Execute(false);

    public static void RunBatch() => Execute(true);

    static long Triangles(Mesh mesh)
    {
        long n = 0;
        for (var s = 0; s < mesh.subMeshCount; s++) n += (long)mesh.GetIndexCount(s) / 3;
        return n;
    }

    static void Execute(bool throwOnFail)
    {
        passed = failed = 0;
        FrontRoomsKitLibrary.ClearCache();
        var names = FrontRoomsKitLibrary.AllNames();
        var models = Resources.LoadAll<GameObject>(FrontRoomsKitLibrary.ModelFolder.TrimEnd('/'));
        Check(names.Count > 0 && !names.Any(FrontRoomsKitLibrary.IsForm), names.Count + " kits, no further form among them");
        Slots(models);
        var forms = models.Where(m => FrontRoomsKitLibrary.IsForm(m.name)).Select(m => m.name).OrderBy(n => n, System.StringComparer.Ordinal).ToList();
        foreach (var form in forms) Form(form);
        Places(forms);
        Phones(models);
        Rail();
        FrontRoomsKitLibrary.ClearCache();
        Debug.Log("[SharedKit] " + passed + " passed, " + failed + " failed");
        if (throwOnFail && failed > 0) throw new System.Exception("shared kit models: " + failed + " failed");
    }

    static void Slots(GameObject[] models)
    {
        int slots = 0, worn = 0, shared = 0;
        List<string> bad = new List<string>(), sets = new List<string>();
        foreach (var model in models)
        {
            var info = FrontRoomsKitLibrary.GetInfo(model.name);
            if (info?.slots != null) worn += info.slots.Count(s => FrontRoomsKitLibrary.PlainSlot(s) != s);
            if (info != null && info.Shared) shared++;
            foreach (var r in model.GetComponentsInChildren<MeshRenderer>(true))
            {
                foreach (var m in r.sharedMaterials)
                {
                    slots++;
                    // A slot whose material the code finds at run time (the wall plates' plastics) comes in with the model's own stand-in.
                    if (m == null || FrontRoomsKitLibrary.PlainSlot(m.name) != m.name) bad.Add(model.name + " " + (m != null ? m.name : "nothing"));
                }
                var mesh = r.GetComponent<MeshFilter>().sharedMesh;
                if (info != null && info.Shared && mesh != null && (mesh.HasVertexAttribute(VertexAttribute.TexCoord1) || mesh.HasVertexAttribute(VertexAttribute.TexCoord2))) sets.Add(mesh.name);
            }
        }
        Check(bad.Count == 0, slots + " material slots, " + worn + " worn ones in the sidecars: each wears a material" + (bad.Count > 0 ? "; not " + string.Join(", ", bad.Distinct().Take(12)) : ""));
        Check(shared > 0 && sets.Count == 0, shared + " shared models: no mesh keeps a UV set but the first" + (sets.Count > 0 ? "; " + string.Join(", ", sets.Take(12)) : ""));
    }

    static void Form(string form)
    {
        var name = form.Substring(0, form.Length - 3);
        var of = FrontRoomsKitLibrary.Model(name);
        Check(of != null, form + ": lies beside its model");
        if (of == null) return;
        FrontRoomsKitLibrary.Info a = FrontRoomsKitLibrary.GetInfo(name), b = FrontRoomsKitLibrary.GetInfo(form);
        string Shape(FrontRoomsKitLibrary.Info i) => JsonUtility.ToJson(new FrontRoomsKitLibrary.Info
            { boundsMin = i.boundsMin, boundsMax = i.boundsMax, colliders = i.colliders, anchors = i.anchors, supports = i.supports, placement = i.placement, footprintCentre = i.footprintCentre, footprintSize = i.footprintSize, lodDistances = i.lodDistances });
        Check(b != null && Shape(a) == Shape(b), form + ": bounds, colliders, anchors and distances are the model's");
        LODGroup ga = of.GetComponent<LODGroup>(), gb = FrontRoomsKitLibrary.Model(form).GetComponent<LODGroup>();
        var same = ga == null == (gb == null);
        if (same && ga != null)
        {
            LOD[] la = ga.GetLODs(), lb = gb.GetLODs();
            same = la.Length == lb.Length;
            // The heights are set for the group's size, which a form may miss by a few millimetres: compare the distances.
            for (var i = 0; same && i < la.Length; i++) same = Mathf.Abs(ga.size * lb[i].screenRelativeTransitionHeight - gb.size * la[i].screenRelativeTransitionHeight) <= .002f * ga.size;
        }
        Check(same, form + ": the same levels at the same distances");
    }

    static void Places(List<string> forms)
    {
        // Places and forms from a log of the Unreal game (FrontRooms.Props.List), there x, y, z in centimetres.
        foreach (var (model, count, x, y, z, want) in new[]
        {
            ("Kit_RecordsCarton", 4, -4168.1f, 17537.3f, 133.4f, 0), ("Kit_RecordsCarton", 4, -4168.1f, 17581.3f, 133.4f, 1), ("Kit_RecordsCarton", 4, 5970f, 27031.9f, 167f, 2),
            ("Kit_RecordsCarton", 4, 8968.2f, 21102.1f, 133.4f, 3), ("Kit_RecordsCarton", 4, 331.9f, 17950.3f, 133.4f, 3),
            ("Kit_RecordsCarton_Stack3", 3, -2013.8f, 24032.1f, 0f, 1), ("Kit_RecordsCarton_Stack5", 3, 8593.6f, 20732.1f, 0f, 2),
        })
        {
            var got = FrontRoomsKitLibrary.FormIndex(FrontRoomsKitLibrary.FormSeed(model), count, new Vector3(y * .01f, z * .01f, x * .01f));
            Check(got == want, model + " at " + x + ", " + y + ", " + z + ": form " + got + ", the Unreal game's " + want);
        }
        if (forms.Count == 0) return;
        var root = new GameObject("SHARED KIT TEST") { hideFlags = HideFlags.DontSave };
        try
        {
            var map = new GameObject("map") { hideFlags = HideFlags.DontSave }.transform;
            map.SetParent(root.transform, false);
            map.gameObject.AddComponent<FrontRoomsMapWorld>();
            var chunk = new GameObject("chunk").transform;
            chunk.SetParent(map, false);
            chunk.localPosition = new Vector3(48f, 0f, -24f);
            var pod = new GameObject("pod").transform;
            pod.SetParent(chunk, false);
            pod.localPosition = new Vector3(3f, 0f, 2f);
            pod.localRotation = Quaternion.Euler(0f, 90f, 0f);
            foreach (var model in forms.Select(f => f.Substring(0, f.Length - 3)).Distinct())
            {
                var count = 1 + forms.Count(f => f.StartsWith(model + "__", System.StringComparison.Ordinal));
                var met = new Dictionary<string, int>();
                var moved = 0;
                for (var i = 0; i < 1600; i++)
                {
                    var at = new Vector3(.9f * (i % 40), 0f, 1.3f * (i / 40));
                    map.localPosition = Vector3.zero;
                    var here = FrontRoomsKitLibrary.FormAt(model, pod, at);
                    map.localPosition = new Vector3(-192f, 3.3f, 57f);
                    if (FrontRoomsKitLibrary.FormAt(model, pod, at) != here) moved++;
                    met.TryGetValue(here, out var n);
                    met[here] = n + 1;
                }
                var even = 1600f / count;
                Check(moved == 0, model + ": the same forms wherever the map lies");
                Check(met.Count == count && met.Values.All(n => n > even * .75f && n < even * 1.25f), model + ": " + string.Join(", ", met.OrderBy(m => m.Key).Select(m => m.Key + " " + m.Value)) + " of 1600 places");
                // Spawn: by name exactly the model, by place its form under the model's name.
                var spot = Vector3.zero;
                while (FrontRoomsKitLibrary.FormAt(model, pod, spot) == model) spot.x += .1f;
                GameObject plain = FrontRoomsKitLibrary.Spawn(model, pod, spot, 0f), other = FrontRoomsKitLibrary.Spawn(model, pod, spot, 0f, anyForm: true);
                Mesh First(GameObject go) => go.GetComponentInChildren<MeshFilter>(true).sharedMesh;
                Check(First(plain) == First(FrontRoomsKitLibrary.Model(model)) && First(other) == First(FrontRoomsKitLibrary.Model(FrontRoomsKitLibrary.FormAt(model, pod, spot))), model + ": Spawn gives the model, or the place's form where it is asked to");
                Check(other.name == model && other.GetComponents<BoxCollider>().Length == plain.GetComponents<BoxCollider>().Length, model + ": a form goes by the model's name, with its colliders");
                Object.DestroyImmediate(plain);
                Object.DestroyImmediate(other);
            }
        }
        finally
        {
            Object.DestroyImmediate(root);
        }
    }

    static void Phones(GameObject[] models)
    {
        const string folder = "Assets/PhoneKits";
        // Print sheets that were laid out anew: a former model reads the former one (<slot>_Former in the folder).
        var relaid = new HashSet<string> { "Prop_CopierPanel" };
        var files = Directory.Exists(folder) ? Directory.GetFiles(folder, "*.fbx") : new string[0];
        long phone = 0, desktop = 0;
        var bad = new List<string>();
        var formers = new HashSet<string>();
        foreach (var file in files)
        {
            var name = Path.GetFileNameWithoutExtension(file);
            formers.Add(name);
            GameObject former = AssetDatabase.LoadAssetAtPath<GameObject>(folder + "/" + name + ".fbx"), model = FrontRoomsKitLibrary.Model(name);
            var sidecar = Path.ChangeExtension(file, ".json");
            if (former == null || model == null || !File.Exists(sidecar)) { bad.Add(name + " (no pair)"); continue; }
            var then = JsonUtility.FromJson<FrontRoomsKitLibrary.Info>(File.ReadAllText(sidecar));
            var now = FrontRoomsKitLibrary.GetInfo(name);
            string Shape(FrontRoomsKitLibrary.Info i) => JsonUtility.ToJson(new FrontRoomsKitLibrary.Info
                { boundsMin = i.boundsMin, boundsMax = i.boundsMax, colliders = i.colliders, anchors = i.anchors, supports = i.supports, placement = i.placement, footprintCentre = i.footprintCentre, footprintSize = i.footprintSize });
            if (Shape(then) != Shape(now)) bad.Add(name + " (sidecar)");
            MeshFilter[] a = former.GetComponentsInChildren<MeshFilter>(true), b = model.GetComponentsInChildren<MeshFilter>(true);
            if (a.Length != b.Length) { bad.Add(name + " (levels)"); continue; }
            foreach (var r in former.GetComponentsInChildren<MeshRenderer>(true))
                foreach (var m in r.sharedMaterials)
                    if (m == null || relaid.Contains(m.name)) { bad.Add(name + " (" + (m != null ? m.name : "no material") + ")"); break; }
            phone += Triangles(a[0].sharedMesh);
            desktop += Triangles(b[0].sharedMesh);
        }
        Check(bad.Count == 0, files.Length + " former models for the phone tier fit the ones they stand in for (nearest levels: " + phone + " triangles, the desktop's " + desktop + ")"
            + (bad.Count > 0 ? "; not " + string.Join(", ", bad.Take(12)) : ""));

        // What an import for this build target made of the kits themselves.
        var target = EditorUserBuildSettings.activeBuildTarget;
        if (target != BuildTarget.iOS && target != BuildTarget.Android && target != BuildTarget.WebGL)
        {
            Debug.Log("[SharedKit] the phone tier's kits draw the former models: not checked on this target (" + target + ")");
            return;
        }
        var wrong = new List<string>();
        var drawn = 0;
        foreach (var model in models)
        {
            var name = FrontRoomsKitLibrary.IsForm(model.name) ? model.name.Substring(0, model.name.Length - 3) : model.name;
            if (!formers.Contains(name)) continue;
            drawn++;
            if (model.GetComponentsInChildren<MeshFilter>(true).Any(f => AssetDatabase.GetAssetPath(f.sharedMesh) != folder + "/" + name + ".fbx")) wrong.Add(model.name);
        }
        Check(drawn >= formers.Count && wrong.Count == 0, drawn + " kits draw the former models on " + target + (wrong.Count > 0 ? "; not " + string.Join(", ", wrong.Take(12)) : ""));
    }

    static void Rail()
    {
        string Row(int n, bool alongOwnX) => string.Join(" ", Enumerable.Range(0, n).Select(k => FrontRoomsRunDress.RailTile(k, n, alongOwnX).Replace("Kit_BumperRail_1200", "r")));
        var plain = FrontRoomsTrofferKit.PhoneTier;      // the phone tier keeps the plain tile
        Check(Row(1, true) == (plain ? "r" : "r_AB") && Row(1, false) == (plain ? "r" : "r_AB"), "bumper rail: one tile has both caps");
        Check(Row(3, true) == (plain ? "r r r" : "r_B r r_A"), "bumper rail: three tiles along their own +x: " + Row(3, true));
        Check(Row(3, false) == (plain ? "r r r" : "r_A r r_B"), "bumper rail: three tiles against it: " + Row(3, false));
    }
}
