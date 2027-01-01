using System;
using System.Collections.Generic;
using UnityEngine;

/// <summary>
/// Loads the Blender-built prop kit (Tools/Blender/frontrooms_kit) from
/// Resources/Props/Models: one FBX per asset plus a JSON sidecar with its
/// bounds, support surfaces, anchors and collider boxes, all in Unity space.
/// The asset's front faces +Z and it stands on y = 0.
/// Submesh materials are named after kit slots ("Prop_WoodCherry"); the
/// importer remaps them to Resources/Surfaces/&lt;slot&gt;.mat, and Spawn
/// repeats that remap at runtime as a safety net.
/// A model may lie here in several forms, Kit_X beside Kit_X__B, Kit_X__C: see FormAt.
/// </summary>
public static class FrontRoomsKitLibrary
{
    public const string ModelFolder = "Props/Models/";

    [Serializable]
    public class Support { public string name; public float[] centre; public float[] size; }

    [Serializable]
    public class BoxDef { public float[] centre; public float[] size; }

    [Serializable]
    public class Anchor { public string name; public float[] pos; }

    /// <summary>How the furniture pile may use an asset (kitlib Kit.pile()).</summary>
    [Serializable]
    public class PileDef
    {
        public string cls;          // Seat Table Case Soft Tall Screen Crate Small
        public int mass;            // 0 light .. 3 heavy
        public string[] states;     // Upright Back Front Side Inverted EdgeLean
        public float tolerance;     // max own-volume fraction inside other pieces
        public string palette;      // domestic70s office90s storage hotel
        public bool topper;
    }

    [Serializable]
    public class Info
    {
        public PileDef pile;
        public string name;
        public float[] boundsMin;
        public float[] boundsMax;
        public Support[] supports;
        public BoxDef[] colliders;
        public Anchor[] anchors;
        public string[] tags;
        public string[] slots;
        public int triangles;
        public int trianglesLod1;
        public string frontAxis;          // "+Z": the asset's front faces local +Z
        public float[] footprintCentre;   // physical footprint (colliders), Unity x/z
        public float[] footprintSize;
        public string placement;          // Floor | Wall | DeskTop | Ceiling
        public float service;             // clear depth needed in front (wall units)
        public float minCeiling;          // ceiling height the piece needs
        public float[] lodDistances;      // authored switch distances; 0 means never cull
        public float[] phoneLodDistances; // the phone tier's, where the model goes to phones but changes sooner there
        public string source;             // where the model comes from, if not from Tools/Blender
        /// <summary>A model of the Unreal build (branch unreal-mapping, Tools/UnrealMigration).</summary>
        public bool Shared => source != null && source.Contains("unreal-mapping");
        /// <summary>Door vision (research/door_vision/30_design.md 1.5): a DA leaf's vision lite, the visible glass (z0, z1, y0, y1) in the door root; null = no lite.</summary>
        public float[] liteRect;
        public bool HasLite => liteRect != null && liteRect.Length >= 4 && liteRect[1] > liteRect[0];
        public Vector4 LiteRect => HasLite ? new Vector4(liteRect[0], liteRect[1], liteRect[2], liteRect[3]) : Vector4.zero;
        /// <summary>EXAMINE (research/inspect/10_design.md §3.8): the close-up block; an empty kind = not inspectable.</summary>
        public InspectDef inspect;

        public Vector3 Min => V(boundsMin);
        public Vector3 Max => V(boundsMax);
        public Vector3 Size => Max - Min;
        /// <summary>The physical footprint (collider union; cables and overhangs excluded) as an x/z rect.</summary>
        public Rect Footprint => footprintSize != null && footprintSize.Length >= 2 && footprintCentre != null && footprintCentre.Length >= 2
            ? new Rect(footprintCentre[0] - footprintSize[0] * .5f, footprintCentre[1] - footprintSize[1] * .5f, footprintSize[0], footprintSize[1])
            : Rect.MinMaxRect(Min.x, Min.z, Max.x, Max.z);

        /// <summary>Footprint half extents about the origin (x, z).</summary>
        public Vector2 HalfFootprint
        {
            get
            {
                var f = Footprint;
                return new Vector2(Mathf.Max(-f.xMin, f.xMax), Mathf.Max(-f.yMin, f.yMax));
            }
        }

        /// <summary>Physical depth (z) of the footprint.</summary>
        public float Depth => Footprint.height;
        public float Height => Max.y;

        public bool TryAnchor(string anchorName, out Vector3 position)
        {
            if (anchors != null)
                foreach (var a in anchors)
                    if (a != null && a.name == anchorName) { position = V(a.pos); return true; }
            position = Vector3.zero;
            return false;
        }

        public bool TrySupport(string supportName, out Vector3 centre, out Vector2 size)
        {
            if (supports != null)
                foreach (var s in supports)
                    if (s != null && (supportName == null || s.name == supportName)) { centre = V(s.centre); size = new Vector2(s.size[0], s.size[1]); return true; }
            centre = Vector3.zero;
            size = Vector2.zero;
            return false;
        }

        public bool HasTag(string tag) => tags != null && Array.IndexOf(tags, tag) >= 0;
        public bool IsPilePiece => pile != null && !string.IsNullOrEmpty(pile.cls);
    }

    static readonly Dictionary<string, GameObject> Models = new Dictionary<string, GameObject>();
    static readonly Dictionary<string, Info> Infos = new Dictionary<string, Info>();
    static readonly Dictionary<string, Material[]> MaterialSets = new Dictionary<string, Material[]>();
    static readonly HashSet<string> Missing = new HashSet<string>();

    static Vector3 V(float[] a) => a == null || a.Length < 3 ? Vector3.zero : new Vector3(a[0], a[1], a[2]);

    public static bool Has(string assetName) => Model(assetName) != null;

    /// <summary>
    /// Has, and with <paramref name="quiet"/> without the missing-model warning: for a kit that code asks for before it is in the
    /// build (the door-face key fobs, 2026-12-09: FrontRoomsInteractableKit.TagKitFor), so that code adds no console line until
    /// the kit lands. The answer is cached as Has's is (ClearCache, which the editor calls on a kit reimport, forgets it).
    /// </summary>
    public static bool Has(string assetName, bool quiet)
    {
        if (!quiet) return Has(assetName);
        if (string.IsNullOrEmpty(assetName)) return false;
        if (Models.TryGetValue(assetName, out var model)) return model != null;
        model = Resources.Load<GameObject>(ModelFolder + assetName);
        Models[assetName] = model;
        return model != null;
    }

    static List<string> allNames;

    /// <summary>
    /// Forget every cached model, sidecar, name list and material. The editor calls
    /// this when a kit FBX/JSON or a surface material is re-imported, so palettes,
    /// footprints and Validate see the new export without a script reload.
    /// </summary>
    public static void ClearCache()
    {
        Models.Clear();
        Infos.Clear();
        MaterialSets.Clear();
        PreparedKits.Clear();
        Missing.Clear();
        ProjectMaterials.Clear();
        Forms.Clear();
        allNames = null;
    }

    /// <summary>
    /// Load what the first Spawn of each kit would otherwise load mid-game:
    /// every model and sidecar, the project slot materials each model's
    /// renderers are remapped to (Resources/Surfaces, with their textures),
    /// and the per-kit shadow and collider set-up. Changes nothing that gets
    /// built. Call once while nothing is on screen (e.g. from the map's Prewarm).
    /// </summary>
    public static void Prewarm()
    {
        foreach (var name in AllNames())
        {
            Warm(name);
            var set = FormsOf(name);
            for (var i = 1; set != null && i < set.names.Count; i++) Warm(set.names[i]);
        }
    }

    static void Warm(string name)
    {
        GetInfo(name);
        var model = Model(name);
        if (model != null) Prepare(name, model);
    }

    /// <summary>Every kit asset name in Resources/Props/Models, sorted (stable for seeding). A model's further forms are not in it.</summary>
    public static IReadOnlyList<string> AllNames()
    {
        if (allNames != null) return allNames;
        allNames = new List<string>();
        Forms.Clear();
        foreach (var model in Resources.LoadAll<GameObject>(ModelFolder.TrimEnd('/')))
            if (model != null && !model.name.StartsWith("Kit_AxisProbe") && !IsSyncCopy(model.name) && !allNames.Contains(model.name))
            {
                if (IsForm(model.name)) AddForm(model.name);
                else allNames.Add(model.name);
            }
        allNames.Sort(StringComparer.Ordinal);
        foreach (var set in Forms.Values) set.names.Sort(StringComparer.Ordinal);
        return allNames;
    }

    /// <summary>"Kit_CRTMonitor 2": a file-sync conflict copy (the project sits on an
    /// iCloud Desktop), never a kit. Keeps it out of piles and seeded orders.</summary>
    static bool IsSyncCopy(string name)
    {
        var i = name.LastIndexOf(' ');
        if (i < 0 || i == name.Length - 1) return false;
        for (var k = i + 1; k < name.Length; k++)
            if (!char.IsDigit(name[k])) return false;
        return true;
    }

    // ------------------------------------------------------------------ forms
    /// <summary>What a further form's name adds to the model's: Kit_X__B.</summary>
    const string FormMark = "__";

    /// <summary>Kit_X__B, Kit_X__C: a further form of Kit_X, never a kit of its own. Keeps it out of piles and seeded orders.</summary>
    public static bool IsForm(string name) => name != null && name.Length > 3 && name.IndexOf(FormMark, name.Length - 3, StringComparison.Ordinal) == name.Length - 3;

    sealed class FormSet
    {
        public readonly List<string> names = new List<string>();   // the model itself first
        public uint seed;
    }

    // Filled by AllNames: whatever lies beside a model counts, there is no list to keep.
    static readonly Dictionary<string, FormSet> Forms = new Dictionary<string, FormSet>();

    static void AddForm(string name)
    {
        var model = name.Substring(0, name.Length - 3);
        if (!Forms.TryGetValue(model, out var set))
        {
            Forms[model] = set = new FormSet { seed = FormSeed(model) };
            set.names.Add(model);
        }
        if (!set.names.Contains(name)) set.names.Add(name);
    }

    /// <summary>A model and its further forms, null for the many that have one form.</summary>
    static FormSet FormsOf(string assetName)
    {
        AllNames();
        return assetName != null && Forms.TryGetValue(assetName, out var set) ? set : null;
    }

    /// <summary>
    /// Things of which one meets many (cabinets, chairs, desks) come in a few forms: the same thing, used in another way, with the model's size,
    /// colliders, anchors and distances. Which form stands somewhere follows from the place alone, so it is the same at every visit, no random
    /// number is drawn and nothing the map or a dresser decides by chance moves. The place is the map's own, wherever the map lies
    /// (FrontRoomsMapWorld.Rebase); outside a map it is the world's.
    /// </summary>
    public static string FormAt(string assetName, Transform parent, Vector3 localPosition)
    {
        var set = FormsOf(assetName);
        if (set == null) return assetName;
        var place = localPosition;
        for (var t = parent; t != null && !t.TryGetComponent<FrontRoomsMapWorld>(out _); t = t.parent)
            place = t.localPosition + t.localRotation * Vector3.Scale(t.localScale, place);
        return set.names[FormIndex(set.seed, set.names.Count, place)];
    }

    /// <summary>
    /// The Unreal build's rule (FrontRoomsPropForms.cpp on the branch unreal-mapping), number for number: with the same forms beside a model, the same
    /// place of the same map shows the same one in both.
    /// </summary>
    public static int FormIndex(uint seed, int forms, Vector3 place)
    {
        // Ten-centimetre cells. Things stand on round numbers, so the cells do not end there. Unreal's x, y, z are Unity's z, x, y.
        var roll = ~seed;
        for (var axis = 2; axis < 5; axis++) roll = Crc(roll, (uint)(int)Math.Floor((double)place[axis % 3] * 10.0 + .37));
        roll = ~roll;
        roll ^= roll >> 16;
        roll *= 0x7feb352du;
        roll ^= roll >> 15;
        return (int)(roll % (uint)forms);
    }

    /// <summary>A model's own number in that rule.</summary>
    public static uint FormSeed(string model)
    {
        var crc = ~0u;
        foreach (var c in model) crc = Crc(crc, c);
        return ~crc;
    }

    /// <summary>CRC-32 over the four bytes of a number, the lowest first.</summary>
    static uint Crc(uint crc, uint value)
    {
        for (var i = 0; i < 4; i++, value >>= 8)
        {
            crc ^= value & 0xff;
            for (var bit = 0; bit < 8; bit++) crc = (crc & 1) != 0 ? crc >> 1 ^ 0xedb88320u : crc >> 1;
        }
        return crc;
    }

    public static GameObject Model(string assetName)
    {
        if (string.IsNullOrEmpty(assetName)) return null;
        if (Models.TryGetValue(assetName, out var model)) return model;
        model = Resources.Load<GameObject>(ModelFolder + assetName);
        Models[assetName] = model;
        if (model == null && Missing.Add(assetName))
            Debug.LogWarning("[FrontRoomsKit] Missing model Resources/" + ModelFolder + assetName);
        return model;
    }

    public static Info GetInfo(string assetName)
    {
        if (string.IsNullOrEmpty(assetName)) return null;
        if (Infos.TryGetValue(assetName, out var info)) return info;
        var text = Resources.Load<TextAsset>(ModelFolder + assetName);
        info = text != null ? JsonUtility.FromJson<Info>(text.text) : null;
        if (info == null)
        {
            // No sidecar: derive bounds from the mesh so placement still works.
            var model = Model(assetName);
            var filter = model != null ? model.GetComponentInChildren<MeshFilter>() : null;
            if (filter != null && filter.sharedMesh != null)
            {
                var b = filter.sharedMesh.bounds;
                info = new Info { name = assetName, boundsMin = new[] { b.min.x, b.min.y, b.min.z }, boundsMax = new[] { b.max.x, b.max.y, b.max.z } };
            }
        }
        Infos[assetName] = info;
        return info;
    }

    /// <summary>
    /// Instantiate an asset under <paramref name="parent"/> at a local
    /// position and yaw (degrees, 0 = front faces the parent's +Z).
    /// Scale may be non-uniform (the furniture pile uses it sparingly).
    /// </summary>
    public static GameObject Spawn(string assetName, Transform parent, Vector3 localPosition, float yaw, Vector3? scale = null, bool colliders = true, string label = null, bool inspectable = true, bool anyForm = false)
    {
        return Spawn(assetName, parent, localPosition, Quaternion.Euler(0f, yaw, 0f), scale, colliders, label, inspectable, anyForm);
    }

    /// <param name="inspectable">False keeps the EXAMINE component off (pile pieces: Info.IsPilePiece is per kit, not per instance).</param>
    /// <param name="anyForm">True where a map or a room is furnished: the place picks one of the model's forms (<see cref="FormAt"/>). False, for
    /// everything that means this very model: tools, tests, close-ups and whatever reads or merges its mesh. The name, the sidecar and what Spawn
    /// attaches are the model's own either way.</param>
    public static GameObject Spawn(string assetName, Transform parent, Vector3 localPosition, Quaternion localRotation, Vector3? scale = null, bool colliders = true, string label = null, bool inspectable = true, bool anyForm = false)
    {
        var form = anyForm ? FormAt(assetName, parent, localPosition) : assetName;
        var model = Model(form);
        if (model == null) return null;
        var instance = UnityEngine.Object.Instantiate(model, parent, false);
        instance.name = label ?? assetName;
        var t = instance.transform;
        t.localPosition = localPosition;
        t.localRotation = localRotation;
        // The clone already has the model's scale; write only when it differs (bit for bit).
        var s = scale ?? Vector3.one;
        var current = t.localScale;
        if (current.x != s.x || current.y != s.y || current.z != s.z) t.localScale = s;
        ApplyMaterials(form, model, instance);
        if (colliders) AddColliders(form, model, instance);
        // EXIT signs carry their own lamp driver (research/exit_sign/10_spec.md §8.6), so a
        // map-module or facade spawn gets a working sign with no map edit.
        var info = GetInfo(assetName);
        if (info != null && info.HasTag("exit_sign") && instance.GetComponent<FrontRoomsExitSign>() == null)
            instance.AddComponent<FrontRoomsExitSign>();
        // The reception counter's SECURITY letters follow the language as an EXIT sign's legend does (FrontRoomsSecurityLetters;
        // research/localization/README.md §10.2 row 3): the station module's prop is spawned here (FrontRoomsStationSet ->
        // FrontRoomsMapWorld.PlaceProp), so letters built in any language are born in it. Play Mode only, as EXAMINE below, so
        // editor tools and Level Designer saves never carry the component; WebGL players are English only (95 §6) and never get it.
#if !UNITY_WEBGL || UNITY_EDITOR
        if (Application.isPlaying && assetName == FrontRoomsSecurityLetters.Kit && instance.GetComponent<FrontRoomsSecurityLetters>() == null)
            instance.AddComponent<FrontRoomsSecurityLetters>();
#endif
        // Caster task chairs roll when pushed (Red 12-19 19:38:16: the chairs are not dead; FrontRoomsCasterChair): Play Mode only, as
        // EXAMINE below; never a pile piece (its label carries " / ") and never without colliders (nothing would stop it).
        if (Application.isPlaying && colliders && FrontRoomsCasterChair.IsCasterKit(assetName) && instance.name.IndexOf(" / ", StringComparison.Ordinal) < 0
            && instance.GetComponent<FrontRoomsCasterChair>() == null)
            instance.AddComponent<FrontRoomsCasterChair>();
        // EXAMINE: Play Mode only, so editor tools and Level Designer saves never carry the component.
        if (inspectable && Application.isPlaying) AttachInspect(assetName, instance);
        return instance;
    }

    /// <summary>The kit's EXAMINE block: the sidecar's, else (test bed, DevTargets only) the catalog's fallback. Null when none.</summary>
    public static InspectDef InspectFor(string assetName)
    {
        var info = GetInfo(assetName);
        if (info != null && info.inspect != null && info.inspect.IsSet) return info.inspect;
        return FrontRoomsInspect.DevTargets ? FrontRoomsInspectCatalog.Fallback(assetName) : null;
    }

    static void AttachInspect(string assetName, GameObject instance)
    {
        var def = InspectFor(assetName);
        if (def == null || !def.IsSet || (!def.ship && !FrontRoomsInspect.DevTargets)) return;
        FrontRoomsInspectable.Attach(instance, assetName, def);
    }

    static readonly Dictionary<string, Material> ProjectMaterials = new Dictionary<string, Material>();

    /// <summary>
    /// What Spawn does to every instance of one asset, worked out once from the
    /// model (an instance's renderers are clones of the model's, in the same
    /// order): the material set per renderer (null when the importer already
    /// assigned exactly those materials), whether the shadow settings need
    /// writing, and the collider boxes.
    /// </summary>
    sealed class Prepared
    {
        public int renderers;
        public Material[][] sets;
        public bool[] writeShadows, writeReceive;
        public UnityEngine.Rendering.ShadowCastingMode shadows;
        public Vector3[] boxCentres, boxSizes;
    }

    static readonly Dictionary<string, Prepared> PreparedKits = new Dictionary<string, Prepared>();
    static readonly List<MeshRenderer> RendererScratch = new List<MeshRenderer>();

    static Prepared Prepare(string assetName, GameObject model)
    {
        if (PreparedKits.TryGetValue(assetName, out var prep)) return prep;
        var info = GetInfo(assetName);
        var castShadows = info == null || Mathf.Max(info.Size.x, Mathf.Max(info.Size.y, info.Size.z)) > .3f;
        var shadows = castShadows ? UnityEngine.Rendering.ShadowCastingMode.On : UnityEngine.Rendering.ShadowCastingMode.Off;
        var renderers = model.GetComponentsInChildren<MeshRenderer>(true);
        prep = new Prepared
        {
            renderers = renderers.Length,
            sets = new Material[renderers.Length][],
            writeShadows = new bool[renderers.Length],
            writeReceive = new bool[renderers.Length],
            shadows = shadows,
        };
        for (var r = 0; r < renderers.Length; r++)
        {
            var renderer = renderers[r];
            var set = MaterialSet(assetName, renderer);
            var imported = renderer.sharedMaterials;
            var same = imported.Length == set.Length;
            for (var i = 0; same && i < set.Length; i++) same = ReferenceEquals(imported[i], set[i]);
            prep.sets[r] = same ? null : set;
            prep.writeShadows[r] = renderer.shadowCastingMode != shadows;
            prep.writeReceive[r] = !renderer.receiveShadows;
        }
        if (info?.colliders != null && info.colliders.Length > 0)
        {
            prep.boxCentres = new Vector3[info.colliders.Length];
            prep.boxSizes = new Vector3[info.colliders.Length];
            for (var i = 0; i < info.colliders.Length; i++)
            {
                prep.boxCentres[i] = V(info.colliders[i].centre);
                prep.boxSizes[i] = V(info.colliders[i].size);
            }
        }
        PreparedKits[assetName] = prep;
        return prep;
    }

    static readonly string[] WearMarks = { "_Worn", "_Kick" };

    /// <summary>
    /// The plain finish of a slot. On the models shared with the Unreal build a slot may be called "Prop_PlasticPutty_Worn": that finish on a model
    /// that knows its edges, where the Unreal build draws wear. Here it is the plain finish, until Resources/Surfaces has a material of the whole
    /// name. The importer goes by the same rule.
    /// </summary>
    public static string PlainSlot(string slot)
    {
        foreach (var mark in WearMarks)
            if (slot != null && slot.EndsWith(mark, StringComparison.Ordinal)) return slot.Substring(0, slot.Length - mark.Length);
        return slot;
    }

    /// <summary>The project slot materials for one renderer, cached by asset and renderer name.</summary>
    static Material[] MaterialSet(string assetName, MeshRenderer renderer)
    {
        if (MaterialSets.TryGetValue(assetName + "/" + renderer.name, out var set)) return set;
        var imported = renderer.sharedMaterials;
        set = new Material[imported.Length];
        for (var i = 0; i < imported.Length; i++)
        {
            var slot = imported[i] != null ? imported[i].name.Replace(" (Instance)", string.Empty) : null;
            Material project = null;
            if (slot != null && !ProjectMaterials.TryGetValue(slot, out project))
            {
                project = FrontRoomsSurfaces.TryGet(slot);
                if (project == null) project = FrontRoomsSurfaces.TryGet(PlainSlot(slot));
                ProjectMaterials[slot] = project;
            }
            set[i] = project != null ? project : imported[i];
        }
        MaterialSets[assetName + "/" + renderer.name] = set;
        return set;
    }

    /// <summary>
    /// Remap every renderer (LOD0 and LOD1) to the project slot materials and
    /// keep shadows only on props larger than 0.3 m (LEVEL_MODULE_SPEC §8).
    /// Writes are skipped where the instance already holds the wanted value.
    /// </summary>
    static void ApplyMaterials(string assetName, GameObject model, GameObject instance)
    {
        var prep = Prepare(assetName, model);
        instance.GetComponentsInChildren(true, RendererScratch);
        if (RendererScratch.Count != prep.renderers)
        {
            // Not shaped like its model (never expected): set everything, as before.
            foreach (var renderer in RendererScratch)
            {
                renderer.sharedMaterials = MaterialSet(assetName, renderer);
                renderer.shadowCastingMode = prep.shadows;
                renderer.receiveShadows = true;
            }
            RendererScratch.Clear();
            return;
        }
        for (var r = 0; r < RendererScratch.Count; r++)
        {
            var renderer = RendererScratch[r];
            if (prep.sets[r] != null) renderer.sharedMaterials = prep.sets[r];
            if (prep.writeShadows[r]) renderer.shadowCastingMode = prep.shadows;
            if (prep.writeReceive[r]) renderer.receiveShadows = true;
        }
        RendererScratch.Clear();
    }

    static void AddColliders(string assetName, GameObject model, GameObject instance)
    {
        var prep = Prepare(assetName, model);
        if (prep.boxCentres == null) return;
        for (var i = 0; i < prep.boxCentres.Length; i++)
        {
            var collider = instance.AddComponent<BoxCollider>();
            collider.center = prep.boxCentres[i];
            collider.size = prep.boxSizes[i];
        }
    }
}
