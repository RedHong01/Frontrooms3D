using System.IO;
using UnityEditor;
using UnityEngine;
using UnityEngine.Rendering;

/// <summary>
/// Import settings for the Blender prop kit (Assets/Resources/Props/Models):
/// metres at unit scale, imported normals with MikkTSpace tangents, no
/// cameras/lights/animation, and each kit slot ("Prop_WoodCherry") remapped
/// to the project material Resources/Surfaces/&lt;slot&gt;.mat when it exists.
/// The slot list comes from the asset's JSON sidecar.
/// A language's copy of a kit model (Assets/Resources/WorldText/&lt;code&gt;/Props/Models/, world text: the EXIT sign's legend
/// is geometry, research/exit_sign/80_world_text_options.md) is imported exactly as a kit, from its own sidecar.
/// Models shared with the Unreal build (branch unreal-mapping, Tools/UnrealMigration) come in as they are: their worn slots take the plain
/// finish (FrontRoomsKitLibrary.PlainSlot), and every UV set but the first, which only that build's wear shader reads, is dropped. The phone tier
/// keeps the model that stood there before (Assets/PhoneKits, see PhoneModel).
/// </summary>
sealed class FrontRoomsKitImporter : AssetPostprocessor
{
    // The sidecar's final distance is the cull threshold. Bump the importer
    // version so existing kit FBX assets are re-imported with this mapping.
    // 3: LOD cross-fade on every kit LODGroup (FrontRoomsLodFade, tech_art row 7).
    // 4: the models shared with the Unreal build (worn slots, UV sets, the phone tier's models).
    public override uint GetVersion() => 4;

    const string Folder = "Assets/Resources/Props/Models/";
    const string CreatureFolder = "Assets/Resources/Creatures/";
    const string WorldTextFolder = "Assets/Resources/WorldText/";
    const string WorldTextModels = "/Props/Models/";
    /// <summary>The former models of the phone tier, each with the sidecar it had. In no Resources folder: only a phone build draws them in.</summary>
    const string PhoneFolder = "Assets/PhoneKits/";
    /// <summary>A finish of the phone folder's own, for a former model whose print sheet has another layout now: Prop_CopierPanel_Former.</summary>
    const string FormerMark = "_Former";

    /// <summary>A kit model, a phone's one, or a language's copy of one (WorldText/&lt;code&gt;/Props/Models/).</summary>
    static bool IsKit(string path) => path.StartsWith(Folder) || path.StartsWith(PhoneFolder) || (path.StartsWith(WorldTextFolder) && path.IndexOf(WorldTextModels, WorldTextFolder.Length, System.StringComparison.Ordinal) > 0);
    const string SurfaceFolder = "Assets/Resources/Surfaces/";

    void OnPreprocessModel()
    {
        if (!IsKit(assetPath) && !assetPath.StartsWith(CreatureFolder)) return;
        var importer = (ModelImporter)assetImporter;
        importer.globalScale = 1f;
        importer.useFileScale = true;
        importer.importCameras = false;
        importer.importLights = false;
        importer.importVisibility = false;
        importer.importBlendShapes = false;
        importer.animationType = ModelImporterAnimationType.None;
        importer.importAnimation = false;
        importer.importNormals = ModelImporterNormals.Import;
        importer.importTangents = ModelImporterTangents.CalculateMikk;
        importer.meshCompression = ModelImporterMeshCompression.Off;
        // Door break debris (Kit_DoorLeafBreak_*_Deb<k>, production P1): readable, because the break merges the settled
        // pieces into one floor mesh per door at run time (research/door_break/50_rethink.md 3.9). BS7: the station kits with
        // a dated paper cell (FrontRoomsStationPaper.DatedKits: the DAR and sign-out clipboards, the register) are readable
        // too, because the live date's patch is laid through their UVs at run time. The Run! T2 re-stack's pieces
        // (Kit_RunRestack_*, 71_run_room.md s.5.3) are readable because the receding end merges them, once a session, into the
        // one skinned body that flies them (FrontRoomsRunRestack). The phone in hand (FrontRoomsPhoneBody.ModelName and
        // its alternates) is readable because its interim shell narrows the handset's side bands at run time when the
        // screen is too narrow for the whole body (PHONE_SCREEN_SPEC 10, FrontRoomsPhoneBody.SqueezeShell); a new
        // ModelName reimports through its own meta. The desk phones (Kit_DeskPhone, Kit_DeskPhone_Corded) are readable because a
        // ringing phone's handset is split out of the kit mesh at run time to rattle in its cradle (FrontRoomsDeskPhoneRing, 2026-12-17).
        // Every other kit stays GPU-only.
        var stem = Path.GetFileNameWithoutExtension(assetPath);
        importer.isReadable = (stem.StartsWith("Kit_DoorLeafBreak_", System.StringComparison.Ordinal) && stem.Contains("_Deb"))
            || FrontRoomsStationPaper.IsDatedKit(stem)
            || stem.StartsWith(FrontRoomsRunRestack.KitPrefix, System.StringComparison.Ordinal)
            || stem.StartsWith(FrontRoomsPhoneBody.ModelName, System.StringComparison.Ordinal)
            || stem.StartsWith(FrontRoomsDeskPhoneRing.KitPrefix, System.StringComparison.Ordinal);
        importer.materialImportMode = ModelImporterMaterialImportMode.ImportViaMaterialDescription;

        var sidecar = Path.ChangeExtension(assetPath, ".json");
        if (!File.Exists(sidecar)) return;
        var info = JsonUtility.FromJson<FrontRoomsKitLibrary.Info>(File.ReadAllText(sidecar));
        if (info?.slots == null) return;
        foreach (var slot in info.slots)
        {
            var material = assetPath.StartsWith(PhoneFolder) ? AssetDatabase.LoadAssetAtPath<Material>(PhoneFolder + slot + FormerMark + ".mat") : null;
            if (material == null) material = AssetDatabase.LoadAssetAtPath<Material>(SurfaceFolder + slot + ".mat");
            if (material == null) material = AssetDatabase.LoadAssetAtPath<Material>(SurfaceFolder + FrontRoomsKitLibrary.PlainSlot(slot) + ".mat");
            var id = new AssetImporter.SourceAssetIdentifier(typeof(Material), slot);
            if (material != null) importer.AddRemap(id, material);
            else importer.RemoveRemap(id);
        }
    }

    /// <summary>
    /// Kit FBX files with _LOD0/_LOD1 children get a LODGroup from Unity;
    /// set the switch heights from the research spec: LOD1 below 10 % of the
    /// screen, culled below 2 % (large pieces) or 3 % (desk props).
    /// </summary>
    /// <summary>A re-exported kit model or sidecar (or a surface material) invalidates
    /// FrontRoomsKitLibrary's caches in the editor.</summary>
    static void OnPostprocessAllAssets(string[] imported, string[] deleted, string[] moved, string[] movedFrom)
    {
        foreach (var list in new[] { imported, deleted, moved, movedFrom })
            foreach (var path in list)
                if (IsKit(path) || path.StartsWith("Assets/Resources/Surfaces/"))
                {
                    FrontRoomsKitLibrary.ClearCache();
                    return;
                }
    }

    /// <summary>
    /// The models shared with the Unreal build carry a second and a third UV set, which tell its wear shader where the edges are. Nothing here
    /// reads them (FrontRooms/Surface would take the second for a wall's), and they are a quarter of a vertex: dropped.
    /// </summary>
    static void DropWearSets(GameObject root)
    {
        foreach (var filter in root.GetComponentsInChildren<MeshFilter>(true))
        {
            var mesh = filter.sharedMesh;
            if (mesh == null) continue;
            if (mesh.HasVertexAttribute(VertexAttribute.TexCoord2)) mesh.uv3 = null;
            if (mesh.HasVertexAttribute(VertexAttribute.TexCoord1)) mesh.uv2 = null;
        }
    }

    /// <summary>Handhelds, and WebGL with them (FrontRoomsTrofferKit.PhoneTier).</summary>
    static bool IsPhoneTier(BuildTarget target) => target == BuildTarget.iOS || target == BuildTarget.Android || target == BuildTarget.WebGL;

    /// <summary>
    /// The phone tier weighs what it did: where a model of the Unreal build is finer than the one that stood here, the former one lies in
    /// PhoneFolder under the same name, and a build for iOS, Android or WebGL takes its meshes, finishes and distances, for the further forms of
    /// the model too. The finer meshes are then neither shipped nor loaded. Name, nodes, sidecar and GUID are the same on every platform. Without
    /// a former model (or once it is deleted) phones draw what the desktop does.
    /// </summary>
    bool PhoneModel(GameObject root)
    {
        if (!assetPath.StartsWith(Folder)) return false;
        var name = Path.GetFileNameWithoutExtension(assetPath);
        var path = PhoneFolder + (FrontRoomsKitLibrary.IsForm(name) ? name.Substring(0, name.Length - 3) : name) + ".fbx";
        if (!File.Exists(path) || !IsPhoneTier(context.selectedBuildTarget)) return false;
        context.DependsOnArtifact(path);
        var former = AssetDatabase.LoadAssetAtPath<GameObject>(path);
        if (former == null) return false;      // not imported yet: this model is imported again once it is
        var mine = root.GetComponentsInChildren<MeshFilter>(true);
        var its = former.GetComponentsInChildren<MeshFilter>(true);
        if (mine.Length != its.Length)
        {
            Debug.LogError("[FrontRoomsKit] " + path + " has " + its.Length + " levels, " + assetPath + " " + mine.Length + ": phones draw the desktop's model");
            return false;
        }
        for (var i = 0; i < mine.Length; i++)
        {
            var mesh = mine[i].sharedMesh;
            mine[i].sharedMesh = its[i].sharedMesh;
            mine[i].GetComponent<Renderer>().sharedMaterials = its[i].GetComponent<Renderer>().sharedMaterials;
            Object.DestroyImmediate(mesh);
        }
        LODGroup group = root.GetComponent<LODGroup>(), formerGroup = former.GetComponent<LODGroup>();
        if (group == null || formerGroup == null) return true;
        LOD[] lods = group.GetLODs(), levels = formerGroup.GetLODs();
        for (var i = 0; i < lods.Length && i < levels.Length; i++) lods[i].screenRelativeTransitionHeight = levels[i].screenRelativeTransitionHeight;
        group.SetLODs(lods);
        group.size = formerGroup.size;
        group.localReferencePoint = formerGroup.localReferencePoint;
        FrontRoomsLodFade.Apply(group);
        return true;
    }

    void OnPostprocessModel(GameObject root)
    {
        if (!IsKit(assetPath) && !assetPath.StartsWith(CreatureFolder)) return;
        var sidecar = Path.ChangeExtension(assetPath, ".json");
        var authored = File.Exists(sidecar) ? JsonUtility.FromJson<FrontRoomsKitLibrary.Info>(File.ReadAllText(sidecar)) : null;
        if (authored != null && authored.Shared) DropWearSets(root);
        if (PhoneModel(root)) return;
        var group = root.GetComponent<LODGroup>();
        if (group == null) return;
        var lods = group.GetLODs();
        if (lods.Length < 2) return;
        // Where the new distances would weigh on phones, their own lie beside them.
        if (authored?.phoneLodDistances != null && IsPhoneTier(context.selectedBuildTarget)) authored.lodDistances = authored.phoneLodDistances;
        if (authored?.lodDistances != null && authored.lodDistances.Length >= lods.Length)
        {
            // Sidecars use metres at the reference vertical FOV (76 degrees):
            // screenHeight = size / (2 d tan(38 degrees)). Zero means no cull.
            var tanHalfFov = Mathf.Tan(38f * Mathf.Deg2Rad);
            var last = lods.Length - 1;
            for (var i = 0; i <= last; i++)
            {
                // Sidecars list d01, d12, dcull. When the FBX has only LOD0
                // and LOD1, the last imported level still owns dcull.
                var distance = i == last
                    ? authored.lodDistances[authored.lodDistances.Length - 1]
                    : authored.lodDistances[i];
                lods[i].screenRelativeTransitionHeight = distance > 0f
                    ? group.size / (2f * distance * tanHalfFov)
                    : i == last ? 0f : lods[i].screenRelativeTransitionHeight;
            }
            group.SetLODs(lods);
            FrontRoomsLodFade.Apply(group);
            return;
        }
        var size = group.size;
        lods[0].screenRelativeTransitionHeight = .10f;
        lods[1].screenRelativeTransitionHeight = size < .6f ? .03f : .02f;
        group.SetLODs(lods);
        FrontRoomsLodFade.Apply(group);
    }
}
