using UnityEngine;
using UnityEngine.Rendering;

/// <summary>
/// A97 item 7, one shed unit as built (游戏视觉; structures_assets/lamp_territory/shed_look/design.md 2): the Run! T-A twin-head
/// cabinet (Kit_EmergencyTwinHead and its yokes and sealed-beam lamps, the kit's own LOD groups, as FrontRoomsRunRig.BuildUnits
/// builds them; the feed EMT to the ceiling on the desktop) and, for a second unreached part, the T-B remote plate
/// (FrontRoomsLampKit.BuildHousing RemotePlate, the cabinet's frame and mounts, no pilot). Nothing is lit here: the look
/// (FrontRoomsShedLook) owns the lights, the analytic heads and the beam cones, and gives this unit its level and pilot.
/// - Lenses: the Run! layout's headLensEmission (1, .84, .64) x 8 at the level (a per-material block only while lit; on a
///   handheld whose FrontRooms/Surface decodes user values, FrontRoomsUserValue's shared lens material and a lens value: the
///   renderer stays in the SRP batcher).
/// - The pilot: a crisp red AC ON dot, never a light: a shared material from Run_NeonPilot with its emission at (1.0, 0.075, 0.035)
///   linear (under the bloom threshold) while the mains are on, the authored Run_NeonPilot (its oxblood base, no glow) while the
///   heads run; swapped as preallocated material arrays.
/// The handheld tier keeps the kit's LOD groups (the Run! rig's handheld tier does the same): combining the yoke and the lamp into
/// one mesh per pitch step needs the kit's FBX meshes readable, which they are not (isReadable 0, 3D建模's import setting).
/// No collider, no shadow; no allocation after it is made.
/// Smooth step (12-11, after capture run 4: a unit's Instantiate cost up to 2.7 ms in front of the player): a unit is made once
/// (MakePooled: the cabinet, its feed on the desktop, its two heads; MakePlate: a remote plate and its two heads), parked
/// inactive by the look, and given a plan when it is needed (Configure: parents, the cabinet's pose, the feed's length, each
/// head's aim, dark with the pilot on, as Build left a new one); Release parks it again (its lens blocks cleared). Build, a unit
/// made and configured at once, is the fresh unit a reused one must equal (FrontRoomsShedLookTests S9). The roots keep a fixed
/// name ("shed unit", "shed remote plate"): a name with the circuit's key would be a string a build.
/// Settle step (12-11, after capture run 5: a chunk the map drops took its units with it, 71 in the run, and the pool grew back by
/// Instantiate): each part has a holder of its own above its root, made with it and never a chunk's child. Configure puts the
/// holder where the chunk root it is given stands (the root's parent, the map's root; the root's local position, rotation and
/// scale), so the part's every transform is worked out through the same values as when it was that root's own child: it stands
/// where it stood, bit for bit, and moves with the map's root as the chunk roots do (they never move on their own after their
/// build). Release parks the holder with the part on it. A chunk's drop no longer destroys the unit: the look sees the chunk root
/// gone from the map's table (CabinetChunk, PlateChunk and their chunks) and parks it.
/// </summary>
public sealed class FrontRoomsShedUnit
{
    public const string CabinetKit = "Kit_EmergencyTwinHead", YokeKit = "Kit_EmergencyTwinHead_Yoke", LampKit = "Kit_EmergencyTwinHead_Lamp", FeedKit = "Kit_ConduitEMT";
    public const string LensSlot = "Run_SealedBeamLens", PilotSlot = "Run_NeonPilot";
    public const string UnitName = "shed unit", PlateName = "shed remote plate", HolderName = "shed unit holder";
    /// <summary>The lens at full (gamma, as a block's SetColor takes it): the Run! layout's headLensEmission.</summary>
    public static readonly Color HeadLensEmission = new Color(1f, .84f, .64f) * 8f;
    /// <summary>The pilot's emission while the mains are on, linear (as the GPU takes it: SetVector).</summary>
    public static readonly Vector4 PilotOnLinear = new Vector4(1f, .075f, .035f, 1f);
    /// <summary>The feed EMT's offset off the knockout (18 mm off the wall: FrontRoomsRunRig.BuildUnits' tile).</summary>
    public const float FeedBack = .0115f, FeedMin = .02f;

    static readonly int EmissionColorId = Shader.PropertyToID("_EmissionColor");
    static readonly string[] YokeNames = { "yoke 0", "yoke 1", "yoke 2", "yoke 3" }, LampNames = { "lamp head 0", "lamp head 1", "lamp head 2", "lamp head 3" };
    static Material pilotOnShared;

    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.SubsystemRegistration)]
    static void ResetStatics()
    {
        pilotOnShared = null;
    }

    /// <summary>
    /// One mounted part: the cabinet (its feed on the desktop) or the remote plate, each with two heads; its lens and pilot
    /// renderers and the pilot's two material sets, found once when it is made.
    /// </summary>
    public sealed class Part
    {
        public GameObject root;
        // the part's own holder above its root (settle step): where the chunk root it stands in stands, or parked with the part
        internal Transform holder;
        // the chunk root the holder stands in for and that root's chunk (null and default while parked)
        internal GameObject chunkRoot;
        internal FrontRooms.Map.GridCoord chunk;
        internal GameObject feed;
        internal readonly Transform[] yoke = new Transform[2], lamp = new Transform[2];
        internal Renderer[] lens = new Renderer[0];
        internal int[] lensIndex = new int[0];
        internal Renderer[] pilot = new Renderer[0];
        internal Material[][] pilotOnSets = new Material[0][], pilotOffSets = new Material[0][];
        internal bool plate, phone, userValues;
        /// <summary>The part still stands (a chunk drop destroys it with its walls).</summary>
        public bool Alive => root != null;
    }

    public FrontRoomsShedPlacement.Plan plan;
    readonly Part cab;
    Part plateParts;
    public GameObject Root => cab.root;
    public GameObject PlateRoot => plateParts != null ? plateParts.root : null;
    /// <summary>The remote plate part (null without one).</summary>
    public Part PlatePart => plateParts;
    /// <summary>Each physical head's lens centre and aim (world).</summary>
    public readonly Vector3[] lensPoint = new Vector3[4];
    public readonly Vector3[] lensAim = new Vector3[4];
    /// <summary>The level and pilot shown now (tools).</summary>
    public float Level { get; private set; } = -1f;
    public bool PilotOn { get; private set; }
    public bool Phone { get; private set; }
    public bool UserValues { get; private set; }
    bool pilotKnown, blocksSet;

    FrontRoomsShedUnit(Part cab, bool phone, bool userValues)
    {
        this.cab = cab;
        Phone = phone;
        UserValues = userValues;
    }

    /// <summary>Both roots still stand (only the unit's own Destroy, or the map's, destroys them: a chunk's drop no longer does).</summary>
    public bool Alive => Root != null && (PlateRoot != null || plan == null || !plan.hasPlate);
    /// <summary>The chunk root the cabinet stands in and its chunk (null while parked): the look parks the unit once the map's table
    /// no longer holds that root for that chunk (a drop, a rebuild).</summary>
    public GameObject CabinetChunk => cab.chunkRoot;
    public FrontRooms.Map.GridCoord CabinetChunkCoord => cab.chunk;
    /// <summary>The chunk root the plate stands in and its chunk (null without a plate; the cabinet's when the plate's own chunk was
    /// not built at the unit's build).</summary>
    public GameObject PlateChunk => plateParts != null ? plateParts.chunkRoot : null;
    public FrontRooms.Map.GridCoord PlateChunkCoord => plateParts != null ? plateParts.chunk : default(FrontRooms.Map.GridCoord);

    /// <summary>
    /// Builds the unit of <paramref name="plan"/>: the cabinet under <paramref name="cabinetParent"/>, the plate (when the plan has
    /// one) under <paramref name="plateParent"/>; ceilings (world y) over each for the feed. phone: no feed EMT; userValues: lens
    /// values instead of blocks. Dark, the pilot on. A fresh unit: made and configured at once (the look takes its units from its
    /// pool instead: MakePooled, MakePlate, Configure).
    /// </summary>
    public static FrontRoomsShedUnit Build(FrontRoomsShedPlacement.Plan plan, Transform cabinetParent, Transform plateParent, float cabinetCeilingY, bool phone, bool userValues)
    {
        var u = MakePooled(phone, userValues, cabinetParent);
        var p = plan.hasPlate ? MakePlate(phone, userValues, plateParent != null ? plateParent : cabinetParent) : null;
        u.Configure(plan, cabinetParent, p, plateParent, cabinetCeilingY);
        return u;
    }

    /// <summary>A unit with no plan yet (the look's pool): the cabinet, its feed (desktop) and two heads, on their own holder under
    /// <paramref name="holder"/>, every renderer shadowless, the lenses and pilots found.</summary>
    public static FrontRoomsShedUnit MakePooled(bool phone, bool userValues, Transform holder)
    {
        var lensList = new System.Collections.Generic.List<Renderer>(16);
        var lensIdx = new System.Collections.Generic.List<int>(16);
        var pilotList = new System.Collections.Generic.List<Renderer>(4);
        var part = new Part { phone = phone, userValues = userValues };
        part.holder = new GameObject(HolderName).transform;
        part.holder.SetParent(holder, false);
        part.root = new GameObject(UnitName);
        var rt = part.root.transform;
        rt.SetParent(part.holder, false);
        var cabinet = Kit(CabinetKit, rt, Vector3.zero, Quaternion.identity, "cabinet");
        Collect(cabinet, PilotSlot, pilotList, null);
        if (!phone)
        {
            // the feed EMT from the knockout up to the ceiling (its length set by Configure)
            var f = FrontRoomsShedPlacement.FeedAnchor;
            part.feed = FrontRoomsKitLibrary.Spawn(FeedKit, rt, new Vector3(f.x, f.y, f.z - FeedBack), Quaternion.identity, null, false, "feed EMT", false);
        }
        for (var i = 0; i < 2; i++) Head(part, i, i, rt, i == 0 ? FrontRoomsShedPlacement.MountL : FrontRoomsShedPlacement.MountR, lensList, lensIdx);
        Finish(part, lensList, lensIdx, pilotList);
        return new FrontRoomsShedUnit(part, phone, userValues);
    }

    /// <summary>A remote plate part with no plan yet (the look's pool): the RemotePlate housing (without its kit, a cabinet as the
    /// Run! rig's T-B, its pilot with it) and two heads, on their own holder under <paramref name="holder"/>.</summary>
    public static Part MakePlate(bool phone, bool userValues, Transform holder)
    {
        var lensList = new System.Collections.Generic.List<Renderer>(16);
        var lensIdx = new System.Collections.Generic.List<int>(16);
        var pilotList = new System.Collections.Generic.List<Renderer>(4);
        var part = new Part { plate = true, phone = phone, userValues = userValues };
        part.holder = new GameObject(HolderName).transform;
        part.holder.SetParent(holder, false);
        part.root = new GameObject(PlateName);
        var pt = part.root.transform;
        pt.SetParent(part.holder, false);
        var housing = FrontRoomsLampKit.BuildHousing(FrontRoomsLampKit.Family.RemotePlate, pt, Vector3.zero, Quaternion.identity);
        if (housing != null) housing.name = "remote mount";
        else
        {
            var spare = Kit(CabinetKit, pt, Vector3.zero, Quaternion.identity, "cabinet (no remote plate kit)");
            Collect(spare, PilotSlot, pilotList, null);
        }
        for (var i = 0; i < 2; i++) Head(part, i, i + 2, pt, i == 0 ? FrontRoomsShedPlacement.MountL : FrontRoomsShedPlacement.MountR, lensList, lensIdx);
        Finish(part, lensList, lensIdx, pilotList);
        return part;
    }

    // No shadow from any part (as the Run! rig's units); the lenses and pilots kept; the lenses' shared material on user values.
    static void Finish(Part part, System.Collections.Generic.List<Renderer> lensList, System.Collections.Generic.List<int> lensIdx, System.Collections.Generic.List<Renderer> pilotList)
    {
        var all = new System.Collections.Generic.List<Renderer>(32);
        part.root.GetComponentsInChildren(true, all);
        foreach (var r in all) r.shadowCastingMode = ShadowCastingMode.Off;
        part.lens = lensList.ToArray();
        part.lensIndex = lensIdx.ToArray();
        part.pilot = pilotList.ToArray();
        PrepareLenses(part);
        PreparePilots(part);
    }

    static GameObject Kit(string asset, Transform parent, Vector3 position, Quaternion rotation, string label)
    {
        var go = FrontRoomsKitLibrary.Spawn(asset, parent, position, rotation, null, false, label, false);
        if (go != null) return go;
        go = new GameObject(label + " (missing " + asset + ")");
        go.transform.SetParent(parent, false);
        go.transform.localPosition = position;
        go.transform.localRotation = rotation;
        return go;
    }

    // One head as made: the yoke on its mount, the lamp on the trunnion (both turned by Configure).
    static void Head(Part part, int i, int h, Transform parent, Vector3 mount, System.Collections.Generic.List<Renderer> lensList, System.Collections.Generic.List<int> lensIdx)
    {
        var yoke = Kit(YokeKit, parent, mount, Quaternion.identity, YokeNames[h]);
        var lamp = Kit(LampKit, yoke.transform, new Vector3(0f, FrontRoomsShedPlacement.Trunnion, 0f), Quaternion.identity, LampNames[h]);
        part.yoke[i] = yoke.transform;
        part.lamp[i] = lamp.transform;
        Collect(lamp, LensSlot, lensList, lensIdx);
    }

    // Every renderer of a kit instance holding a material whose name starts with slot (and that material's index).
    static void Collect(GameObject root, string slot, System.Collections.Generic.List<Renderer> into, System.Collections.Generic.List<int> indices)
    {
        foreach (var r in root.GetComponentsInChildren<Renderer>(true))
        {
            var mats = r.sharedMaterials;
            for (var i = 0; i < mats.Length; i++)
            {
                if (mats[i] == null || !mats[i].name.StartsWith(slot, System.StringComparison.Ordinal)) continue;
                into.Add(r);
                if (indices != null) indices.Add(i);
                break;
            }
        }
    }

    /// <summary>
    /// Gives the unit its plan: the cabinet in <paramref name="cabinetParent"/> (a chunk root: the cabinet's holder takes its place,
    /// the cabinet a child of the holder) at the plan's mount, the feed to <paramref name="cabinetCeilingY"/> (desktop), each head
    /// turned to its aim; the plate part (when the plan has one, else null) in <paramref name="plateParent"/> (null: the cabinet's);
    /// dark with the pilot on, as a new unit. Allocates nothing.
    /// </summary>
    public void Configure(FrontRoomsShedPlacement.Plan plan, Transform cabinetParent, Part plate, Transform plateParent, float cabinetCeilingY)
    {
        this.plan = plan;
        var rt = cab.root.transform;
        Stand(cab, cabinetParent, plan.chunk);
        rt.SetPositionAndRotation(plan.unit.root, plan.unit.rotation);
        if (cab.feed != null)
        {
            var feedTop = cabinetCeilingY - (plan.unit.root.y + FrontRoomsShedPlacement.FeedAnchor.y);
            var on = feedTop > FeedMin;
            if (cab.feed.activeSelf != on) cab.feed.SetActive(on);
            if (on)
            {
                var f = FrontRoomsShedPlacement.FeedAnchor;
                var ft = cab.feed.transform;
                ft.localPosition = new Vector3(f.x, f.y, f.z - FeedBack);
                ft.localRotation = Quaternion.identity;
                ft.localScale = new Vector3(1f, feedTop, 1f);
            }
        }
        for (var i = 0; i < 2; i++) Turn(cab, i, i, i == 0 ? FrontRoomsShedPlacement.MountL : FrontRoomsShedPlacement.MountR);
        plateParts = plate;
        if (plate != null)
        {
            var pt = plate.root.transform;
            var own = plateParent != null && !ReferenceEquals(plateParent, cabinetParent);
            Stand(plate, own ? plateParent : cabinetParent, own ? FrontRooms.Map.MapGrid.ChunkOf(plan.plate.cell) : plan.chunk);
            pt.SetPositionAndRotation(plan.plate.root, plan.plate.rotation);
            for (var i = 0; i < 2; i++) Turn(plate, i, i + 2, i == 0 ? FrontRoomsShedPlacement.MountL : FrontRoomsShedPlacement.MountR);
        }
        else
        {
            // no plate: its heads' points as a new unit has them (none)
            lensPoint[2] = lensPoint[3] = lensAim[2] = lensAim[3] = Vector3.zero;
        }
        // dark, the pilot on: as a new unit
        Level = -1f;
        pilotKnown = false;
        PilotOn = false;
        Show(0f, true, null);
    }

    // A part's holder where the chunk root stands: the root's own parent, local position, rotation and scale (the part's transforms
    // are then worked out through exactly the values they were when the root was the part's parent), the part a child of it.
    static void Stand(Part part, Transform chunkRoot, FrontRooms.Map.GridCoord chunk)
    {
        var h = part.holder;
        h.SetParent(chunkRoot.parent, false);
        h.localPosition = chunkRoot.localPosition;
        h.localRotation = chunkRoot.localRotation;
        h.localScale = chunkRoot.localScale;
        part.chunkRoot = chunkRoot.gameObject;
        part.chunk = chunk;
        var rt = part.root.transform;
        if (rt.parent != h) rt.SetParent(h, false);
    }

    // One head turned to its plan's aim: the yoke on its mount turned to the aim's heading, the lamp on the trunnion turned to the
    // aim (Build's order: the yoke's local pose, its heading, then the lamp's).
    void Turn(Part part, int i, int h, Vector3 mount)
    {
        var aim = plan.aim[h];
        if (aim.sqrMagnitude < 1e-6f) aim = part.root.transform.forward;
        var yoke = part.yoke[i];
        yoke.localPosition = mount;
        yoke.localRotation = Quaternion.identity;
        var flat = Vector3.ProjectOnPlane(aim, Vector3.up);
        if (flat.sqrMagnitude > 1e-6f) yoke.rotation = Quaternion.LookRotation(flat.normalized, Vector3.up);
        var lamp = part.lamp[i];
        lamp.localPosition = new Vector3(0f, FrontRoomsShedPlacement.Trunnion, 0f);
        lamp.localRotation = Quaternion.identity;
        lamp.rotation = Quaternion.LookRotation(aim, Vector3.up);
        lensPoint[h] = lamp.TransformPoint(new Vector3(0f, 0f, FrontRoomsShedPlacement.LensAhead));
        lensAim[h] = aim;
    }

    /// <summary>
    /// Parks the unit under <paramref name="holder"/> (the look's pool, inactive): its lens blocks cleared, its plan let go, each
    /// part's holder (the part on it) moved there. Returns its plate part (parked too) for the plate pool, or null. Allocates nothing.
    /// </summary>
    public Part Release(Transform holder)
    {
        if (blocksSet)
        {
            ClearBlocks(cab);
            if (plateParts != null) ClearBlocks(plateParts);
            blocksSet = false;
        }
        Level = -1f;
        pilotKnown = false;
        PilotOn = false;
        plan = null;
        var p = plateParts;
        plateParts = null;
        Park(cab, holder);
        if (p != null) Park(p, holder);
        return p;
    }

    static void Park(Part part, Transform holder)
    {
        part.chunkRoot = null;
        part.chunk = default(FrontRooms.Map.GridCoord);
        if (part.holder != null) part.holder.SetParent(holder, false);
    }

    static void ClearBlocks(Part part)
    {
        for (var i = 0; i < part.lens.Length; i++)
            if (part.lens[i] != null) part.lens[i].SetPropertyBlock(null, part.lensIndex[i]);
    }

    // Handhelds that decode user values: each lens slot takes the shared lens material for the head's drive (one for every unit).
    static void PrepareLenses(Part part)
    {
        if (!part.userValues) return;
        for (var i = 0; i < part.lens.Length; i++)
        {
            var r = part.lens[i];
            if (r == null || !FrontRoomsUserValue.CanWrite(r)) continue;
            var mats = r.sharedMaterials;
            var shared = FrontRoomsUserValue.LensMaterial(mats[part.lensIndex[i]], HeadLensEmission);
            if (!FrontRoomsUserValue.IsLens(shared)) continue;
            mats[part.lensIndex[i]] = shared;
            r.sharedMaterials = mats;
        }
    }

    // The pilot's two material sets per renderer: the shared lit pilot, and the authored one.
    static void PreparePilots(Part part)
    {
        part.pilotOnSets = new Material[part.pilot.Length][];
        part.pilotOffSets = new Material[part.pilot.Length][];
        for (var i = 0; i < part.pilot.Length; i++)
        {
            var off = part.pilot[i].sharedMaterials;
            var on = (Material[])off.Clone();
            for (var k = 0; k < on.Length; k++)
                if (on[k] != null && on[k].name.StartsWith(PilotSlot, System.StringComparison.Ordinal)) on[k] = PilotOnMaterial(on[k]);
            part.pilotOffSets[i] = off;
            part.pilotOnSets[i] = on;
        }
    }

    /// <summary>The shared lit pilot: Run_NeonPilot with _EMISSION and its emission at PilotOnLinear (SetVector: no conversion). Made once.</summary>
    public static Material PilotOnMaterial(Material authored)
    {
        if (pilotOnShared != null) return pilotOnShared;
        pilotOnShared = new Material(authored) { name = "Run_NeonPilot (shed pilot on)", hideFlags = HideFlags.DontSave };
        pilotOnShared.EnableKeyword("_EMISSION");
        pilotOnShared.SetVector(EmissionColorId, PilotOnLinear);
        return pilotOnShared;
    }

    /// <summary>
    /// The heads' level (0..1: the lenses at headLensEmission x level) and the pilot. Writes only what changed. block: the caller's
    /// reusable block (null: one is made, at a build only).
    /// </summary>
    public void Show(float level, bool pilotOn, MaterialPropertyBlock block)
    {
        if (Root == null) return;
        level = Mathf.Clamp01(level);
        if (Mathf.Abs(level - Level) > 1e-4f || (level <= 0f) != (Level <= 0f))
        {
            Level = level;
            block = WriteLenses(cab, level, block);
            if (plateParts != null) WriteLenses(plateParts, level, block);
            // a block while lit (both parts), none once dark (WriteLenses cleared them, reading the flag as it was)
            if (!UserValues) blocksSet = level > .0005f;
        }
        if (!pilotKnown || pilotOn != PilotOn)
        {
            pilotKnown = true;
            PilotOn = pilotOn;
            Pilots(cab, pilotOn);
            if (plateParts != null) Pilots(plateParts, pilotOn);
        }
    }

    static void Pilots(Part part, bool on)
    {
        for (var i = 0; i < part.pilot.Length; i++)
            if (part.pilot[i] != null) part.pilot[i].sharedMaterials = on ? part.pilotOnSets[i] : part.pilotOffSets[i];
    }

    // One part's lenses at the level: its user values, or a block while lit and none (its own material, dark, in the SRP batcher)
    // once dark. Returns the block it used (made here only when the caller gave none: a build).
    MaterialPropertyBlock WriteLenses(Part part, float level, MaterialPropertyBlock block)
    {
        var lit = level > .0005f;
        if (UserValues)
        {
            var value = FrontRoomsUserValue.Lens(lit ? level : 0f, 1f);
            for (var i = 0; i < part.lens.Length; i++)
                if (part.lens[i] != null) FrontRoomsUserValue.Write(part.lens[i], value);
            return block;
        }
        if (lit)
        {
            if (block == null) block = new MaterialPropertyBlock();
            block.Clear();
            block.SetColor(EmissionColorId, HeadLensEmission * level);
            for (var i = 0; i < part.lens.Length; i++)
                if (part.lens[i] != null) part.lens[i].SetPropertyBlock(block, part.lensIndex[i]);
        }
        else if (blocksSet) ClearBlocks(part);
        return block;
    }

    /// <summary>Tools: renderers carrying a lens slot, and the pilot's.</summary>
    public int LensRenderers => cab.lens.Length + (plateParts != null ? plateParts.lens.Length : 0);
    public int PilotRenderers => cab.pilot.Length + (plateParts != null ? plateParts.pilot.Length : 0);

    /// <summary>Every renderer of the unit (tools: an ID pass, a bounds check).</summary>
    public void RenderersForTools(System.Collections.Generic.List<Renderer> into)
    {
        into.Clear();
        var tmp = new System.Collections.Generic.List<Renderer>();
        if (Root != null) { Root.GetComponentsInChildren(true, tmp); into.AddRange(tmp); }
        if (PlateRoot != null) { PlateRoot.GetComponentsInChildren(true, tmp); into.AddRange(tmp); }
    }

    /// <summary>Destroys what stands of the unit (its plate part too, each with its holder): a pool flushed, a tool's own unit.</summary>
    public void Destroy()
    {
        Gone(cab);
        if (plateParts != null) Gone(plateParts);
    }

    /// <summary>Destroys a parked plate part with its holder (a pool flushed).</summary>
    public static void Destroy(Part part)
    {
        if (part == null) return;
        Gone(part);
    }

    static void Gone(Part part)
    {
        if (part.holder != null) Gone(part.holder.gameObject);
        Gone(part.root);
        part.holder = null;
        part.root = null;
        part.chunkRoot = null;
    }

    static void Gone(GameObject go)
    {
        if (go == null) return;
        if (Application.isPlaying) Object.Destroy(go);
        else Object.DestroyImmediate(go);
    }
}
