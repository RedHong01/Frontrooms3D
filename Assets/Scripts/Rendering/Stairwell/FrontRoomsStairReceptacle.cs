using System.Collections.Generic;
using UnityEngine;
using UnityEngine.Rendering;

/// <summary>
/// The stairwell's receptacle (A75; the tutorial line's PH9, "the stairwell is a safe place to charge"; research/player_phone/
/// 20_design.md D11 item 2; the level line's ask of 2026-12-03 21:51): one receptacle inside each stairwell, in the stair's own-lights finish,
/// a phone dock of FrontRoomsPhoneDocks while it docks (game visual line, 2026-12-04; W/structures_assets/kits/player_phone/
/// research/stair_receptacle/plan.md sections 3-4).
///
/// Where: the walkable shell (FrontRoomsStairShell.ReceptacleAt) on its far landing's +x wall, box centre 0.46 m over the landing
/// at z 1.35: north of the standpipe and its hose station, under the exit landing, off the walk from flight 2's foot to the far
/// door, where each floor begins. C22's vestibule (FrontRoomsStairwellDresser) on its bare east wall, centred, 0.46 m up. 0.46 m
/// (18 in, CentreHeight) is the newer fit-outs' height (research/outlets/10_spec.md sec. 2.5): work added to a block stair later.
///
/// What: Kit_OutletHandyBox, the galvanized surface box with its raised duplex cover, fed by 1/2 in EMT strapped up the block to
/// the structure over it (the exit landing's pan in the shell, the slab in the vestibule), as the shaft's twin-heads are fed:
/// 1 m Kit_ConduitEMT tiles from the box's conduit_base anchor, the last one scaled in Y, a Kit_ConduitStrap at 0.25 m and then
/// every 1.5 m, none in the last 0.15 m (the wall-fixture renderer's own rule and constants, FrontRoomsWallFixtureRenderer
/// StrapFirst / StrapPitch / StrapTopClear). It docks as a handy box (Kind.Handy: its dock point HandyProud out of the wall, as a
/// planner handy box's). Without the box kit: Kit_OutletDuplex_Steel flush on the wall with its Kit_OutletScrew, Kind.Plate, no
/// conduit (the renderer's own HandyBox -> DuplexSteel fallback); without both conduit kits, no run (no placeholder, as the renderer).
///
/// Finish: the zinc (the slot Prop_Aluminium: box, tiles, straps) is the stair's own galvanized conduit, Stair_Emt (the twin-head
/// feeds'); the device is the renderer's device material (Prop_NylonIvory once P-4b adds it, else Prop_PlasticPutty: keep in step
/// with FrontRoomsWallFixtureRenderer.DeviceMaterial); then every slot takes its own-lights twin (FrontRoomsStairShell.OwnLightsTwin,
/// Resources/Surfaces/(name)_StairInside). Only the stair's own spots (all under 6 m) light it, never the map's 10-12 m lamps that
/// reach through the stair's walls: it never dims with W1, the warn burst or the start lamps, only with the stair's own level.
/// Every renderer casts shadows (the box stands 52 mm proud under the stair's soft spots; the reduced tier's spots cast none).
///
/// When it docks: the vestibule's at once (it never moves; its dress root goes inactive while the vestibule is hidden, and
/// FrontRoomsPhoneDocks.Find skips an inactive origin). The shell's from the shell's Rebased on (the change: the shell is the
/// floor's start shell from then and never moves again); a dock made before it would be left 3.50 m below by the move (neither
/// the core's DockPoint nor the docked set follows PlayerRebased), so the exit shell's receptacle docks nothing until then. It
/// unregisters when it goes (OnDestroy: the stairwell's root takes it with it). A set docked here: FrontRoomsPhoneCharger asks
/// TryFace (the kit's own face_top in this pose) and OwnsFace (the set takes the stair's finish too).
///
/// Clone harness only, the plan sheet's look columns (section 5): LookForTools, read by Build. Left at Look.HandyBox (S-A, the REC,
/// the default) nothing changes. Look.FlushSteel (S-B: Kit_OutletDuplex_Steel and its screw, flush on the wall, the game's
/// stainless plate finish) or Look.FlushIvory (S-C: Kit_OutletDuplex and its screw, flush, the floors' ivory thermoset finish):
/// set it in play mode before a stair is built (the shell is built when its floor's EXIT is planned, the vestibule dressed when
/// its EXIT door is built), and put it back after. With a stair standing: destroy its receptacle's GameObject, let a frame pass
/// (OnDestroy unregisters it), then call Build again with the same arguments (the shell's: FrontRoomsStairShell.ReceptacleAt,
/// ReceptacleRotation, PanUnderside, under the shell's root; the vestibule's: (FrontRoomsStairShell.InnerX, CentreHeight, 0)
/// facing -x, FrontRoomsStairwell.CeilingHeight, under its dress root), dock true to dock it at once. S-B and S-C dock as
/// Kind.Plate with no conduit; their plate finishes have no twin asset, so OwnLightsTwin stands in a runtime copy and logs
/// "[StairShell] no Surfaces/..." once for each (expected for those columns only: a pick of either adds those twins).
///
/// Nothing here senses or varies with the Relay (rule 11), lights anything or makes a sound; the same on every platform.
/// </summary>
[DisallowMultipleComponent]
public sealed class FrontRoomsStairReceptacle : MonoBehaviour
{
    public const string BoxKit = "Kit_OutletHandyBox", FlushKit = "Kit_OutletDuplex_Steel", IvoryKit = "Kit_OutletDuplex";
    public const string TileKit = FrontRoomsWallFixtureRenderer.ConduitKitName, StrapKit = FrontRoomsWallFixtureRenderer.StrapKitName;
    public const string RootName = "stair receptacle (A75)";
    /// <summary>The box centre over its landing: 18 in (10_spec.md sec. 2.5, the 0.46 m fit-out height).</summary>
    public const float CentreHeight = .46f;
    /// <summary>A dock point or a face within this of a receptacle's own is that receptacle's (as FrontRoomsPhoneCharger's planner match).</summary>
    public const float MatchMetres = .01f;
    /// <summary>The flush looks' screw slot angle (degrees from horizontal): fixed, and off both axes.</summary>
    const float ScrewRoll = 23f;

    /// <summary>The plan sheet's look columns (clone harness only; the header): S-A the REC, S-B, S-C.</summary>
    public enum Look { HandyBox, FlushSteel, FlushIvory }

    /// <summary>Clone harness only (the sheet's S-B / S-C columns): the look Build makes. Look.HandyBox (S-A, the default) is this
    /// file's receptacle and changes nothing; another is set in play mode before a stair is built (the header).</summary>
    public static Look LookForTools = Look.HandyBox;

    /// <summary>The outlet kit's instance: its origin on the wall face at the box (plate) centre, +Z out of the wall. Null when
    /// no outlet kit could be spawned (then it never docks).</summary>
    public Transform Origin { get; private set; }
    /// <summary>Handy (the box), Plate (a flush plate: the box kit's fallback, or S-B / S-C).</summary>
    public FrontRoomsPhoneDocks.Kind Kind { get; private set; }
    /// <summary>Registered with FrontRoomsPhoneDocks now.</summary>
    public bool Docking { get; private set; }
    /// <summary>The look built (LookForTools when Build ran).</summary>
    public Look BuiltLook { get; private set; }
    /// <summary>The outlet kit spawned (BoxKit; FlushKit or IvoryKit).</summary>
    public string Kit { get; private set; }
    /// <summary>The kit's face_top anchor (kit space): the receptacle the transformer's blades go into.</summary>
    public Vector3 FaceTop { get; private set; }
    /// <summary>The run: tiles and straps spawned, its length from conduit_base (0 without a run) and its top (parent-local y, as
    /// given to Build).</summary>
    public int Tiles { get; private set; }
    public int Straps { get; private set; }
    public float RunLength { get; private set; }
    public float RunTop { get; private set; }

    /// <summary>face_top in the world.</summary>
    public Vector3 Face => Origin != null ? Origin.TransformPoint(FaceTop) : transform.position;

    /// <summary>The dock point in the world: FrontRoomsPhoneDocks.FacePoint of Origin, as Find hands it to the core.</summary>
    public Vector3 DockPoint
    {
        get
        {
            if (Origin == null) return transform.position;
            Vector3 p, n;
            FrontRoomsPhoneDocks.FacePoint(Origin.position, Origin.forward, Kind, out p, out n);
            return p;
        }
    }

    static readonly List<FrontRoomsStairReceptacle> live = new List<FrontRoomsStairReceptacle>();

    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.SubsystemRegistration)]
    static void ResetLive()
    {
        live.Clear();
    }

    /// <summary>Receptacles built and alive (tools).</summary>
    public static int Count
    {
        get { Prune(); return live.Count; }
    }

    /// <summary>Tools: every receptacle built and alive, into <paramref name="into"/> (cleared first).</summary>
    public static void GetAll(List<FrontRoomsStairReceptacle> into)
    {
        if (into == null) return;
        into.Clear();
        Prune();
        into.AddRange(live);
    }

    static void Prune()
    {
        for (var i = live.Count - 1; i >= 0; i--)
            if (live[i] == null) live.RemoveAt(i);
    }

    /// <summary>
    /// Builds the receptacle under <paramref name="parent"/>: its root at <paramref name="localOrigin"/> (on the wall face, at the
    /// box centre) turned by <paramref name="localRotation"/> (+Z out of the wall, yaw only), its EMT up to <paramref name="runTop"/>
    /// (parent-local y; the box only), in the stair's own lights, every renderer casting shadows. <paramref name="dock"/> true
    /// registers it at once (C22's vestibule); false waits for SetDocking (the walkable shell's Rebased).
    /// </summary>
    public static FrontRoomsStairReceptacle Build(Transform parent, Vector3 localOrigin, Quaternion localRotation, float runTop, bool dock)
    {
        var go = new GameObject(RootName);
        if (parent != null) go.transform.SetParent(parent, false);
        go.transform.localPosition = localOrigin;
        go.transform.localRotation = localRotation;
        var r = go.AddComponent<FrontRoomsStairReceptacle>();
        r.Make(localOrigin.y, runTop);
        if (dock) r.SetDocking(true);
        return r;
    }

    /// <summary>FrontRoomsPhoneDocks.Register(Origin, Kind) on, Unregister(Origin) off (both are idempotent).</summary>
    public void SetDocking(bool on)
    {
        Docking = on && Origin != null;
        if (Docking) FrontRoomsPhoneDocks.Register(Origin, Kind);
        else if (Origin != null) FrontRoomsPhoneDocks.Unregister(Origin);
    }

    /// <summary>
    /// The face the blades go into (the kit's own face_top through Origin) and the outlet's pose (Origin's: +Z out of the wall, Y
    /// up), when <paramref name="dockPoint"/> is a docking receptacle's dock point within MatchMetres. False otherwise (then
    /// <paramref name="face"/> is the point itself and <paramref name="rotation"/> identity: the caller keeps its own).
    /// </summary>
    public static bool TryFace(Vector3 dockPoint, out Vector3 face, out Quaternion rotation)
    {
        face = dockPoint;
        rotation = Quaternion.identity;
        var best = MatchMetres * MatchMetres;
        var found = false;
        Prune();
        for (var i = 0; i < live.Count; i++)
        {
            var r = live[i];
            if (!r.Docking || r.Origin == null) continue;
            var d = (r.DockPoint - dockPoint).sqrMagnitude;
            if (d >= best) continue;
            best = d;
            face = r.Face;
            rotation = r.Origin.rotation;
            found = true;
        }
        return found;
    }

    /// <summary>True when <paramref name="face"/> is a built receptacle's face_top within MatchMetres: a set docked there takes the
    /// stair's finish (FrontRoomsPhoneCharger).</summary>
    public static bool OwnsFace(Vector3 face)
    {
        Prune();
        for (var i = 0; i < live.Count; i++)
        {
            var r = live[i];
            if (r.Origin != null && (r.Face - face).sqrMagnitude < MatchMetres * MatchMetres) return true;
        }
        return false;
    }

    // ---------------------------------------------------------------- building

    void Make(float originY, float runTop)
    {
        live.Add(this);
        RunTop = runTop;
        BuiltLook = LookForTools;
        var box = BuiltLook == Look.HandyBox && FrontRoomsKitLibrary.Has(BoxKit);
        Kit = box ? BoxKit : BuiltLook == Look.FlushIvory ? IvoryKit : FlushKit;
        Kind = box ? FrontRoomsPhoneDocks.Kind.Handy : FrontRoomsPhoneDocks.Kind.Plate;
        var outlet = FrontRoomsKitLibrary.Spawn(Kit, transform, Vector3.zero, Quaternion.identity, null, false, Kit + " (stair receptacle)", false);
        if (outlet == null)
        {
            Debug.LogWarning("[StairReceptacle] kit " + Kit + " is missing: this stairwell has no receptacle and no dock");
            return;
        }
        Origin = outlet.transform;
        var info = FrontRoomsKitLibrary.GetInfo(Kit);
        Vector3 anchor;
        FaceTop = info != null && info.TryAnchor("face_top", out anchor) ? anchor : FaceTopOf(Kit);
        if (box) BuildRun(info, originY, runTop);
        else BuildScrew(info);
        Finish();
    }

    // The sidecars' face_top, should a sidecar ever lack it: the box's cover 51.4 mm out, the steel plate's 5.7, the ivory's 6.6.
    static Vector3 FaceTopOf(string kit) =>
        kit == BoxKit ? new Vector3(0f, .01945f, .0514f) : kit == IvoryKit ? new Vector3(0f, .01945f, .0066f) : new Vector3(0f, .01945f, .0057f);

    /// <summary>The EMT run from the box's conduit_base straight up to runTop: R3's rule (FrontRoomsWallFixtureRenderer.ConduitRun and
    /// its tile and strap matrices), as GameObjects of the kits.</summary>
    void BuildRun(FrontRoomsKitLibrary.Info info, float originY, float runTop)
    {
        if (!FrontRoomsKitLibrary.Has(TileKit) || !FrontRoomsKitLibrary.Has(StrapKit)) return;
        Vector3 cb;
        if (info == null || !info.TryAnchor("conduit_base", out cb)) cb = new Vector3(0f, .0926f, 0f);
        var length = runTop - (originY + cb.y);
        if (length < .1f) return;
        // the last tile is scaled to the remainder (0.05-1.05 m)
        var tiles = Mathf.Max(1, Mathf.CeilToInt(length - .05f));
        for (var k = 0; k < tiles; k++)
        {
            Vector3? scale = null;
            if (k == tiles - 1) scale = new Vector3(1f, length - (tiles - 1), 1f);
            if (FrontRoomsKitLibrary.Spawn(TileKit, transform, cb + Vector3.up * k, Quaternion.identity, scale, false, "EMT tile " + (k + 1), false) != null) Tiles++;
        }
        for (var s = FrontRoomsWallFixtureRenderer.StrapFirst; s < length - FrontRoomsWallFixtureRenderer.StrapTopClear; s += FrontRoomsWallFixtureRenderer.StrapPitch)
            if (FrontRoomsKitLibrary.Spawn(StrapKit, transform, cb + Vector3.up * s, Quaternion.identity, null, false, "EMT strap " + (Straps + 1), false) != null) Straps++;
        RunLength = length;
    }

    /// <summary>A flush plate's screw at the kit's screw_0 anchor (R3 draws plate screws as instances of their own, 10_spec.md sec. 1.3).</summary>
    void BuildScrew(FrontRoomsKitLibrary.Info info)
    {
        Vector3 at;
        if (info == null || !info.TryAnchor("screw_0", out at)) return;
        FrontRoomsKitLibrary.Spawn(FrontRoomsWallFixtures.ScrewKit, transform, at, Quaternion.Euler(0f, 0f, ScrewRoll), null, false, "plate screw", false);
    }

    /// <summary>
    /// The stair's finish on every renderer and slot (the slots by name, as R3's SlotMaterial): Prop_Aluminium the zinc (Stair_Emt;
    /// S-B's plate its stainless), Prop_Thermoset* a flush plate's finish (its screw's too), the device R3's; every material then
    /// its own-lights twin; every renderer casting shadows.
    /// </summary>
    void Finish()
    {
        var zinc = FrontRoomsStairKit.Conduit;
        var plate = PlateFinish(BuiltLook);
        var device = Device();
        foreach (var r in GetComponentsInChildren<Renderer>(true))
        {
            var mats = r.sharedMaterials;
            for (var i = 0; i < mats.Length; i++)
            {
                var m = mats[i];
                if (m == null) continue;
                var slot = m.name.Replace(" (Instance)", string.Empty);
                Material want = null;
                if (slot.StartsWith("Prop_Thermoset", System.StringComparison.Ordinal)) want = plate;
                else if (slot == "Prop_NylonIvory" || slot == "Prop_PlasticOrange") want = device;
                else if (slot == "Prop_Aluminium") want = BuiltLook == Look.FlushSteel ? plate : zinc;
                mats[i] = FrontRoomsStairShell.OwnLightsTwin(want != null ? want : m);
            }
            r.sharedMaterials = mats;
            r.shadowCastingMode = ShadowCastingMode.On;
        }
    }

    // A flush plate's finish and its screw's: in the stair the zinc (the box look's fallback plate: Stair_Emt, own lights already);
    // S-B the game's stainless plate (R3's Stainless(): Prop_StainlessBrushed, until P-4b Prop_AluminiumAnodised, else
    // Prop_Aluminium); S-C the floors' ivory thermoset (R3's PlateMaterial(Ivory): Prop_ThermosetIvory, else Prop_PlasticBeige).
    static Material PlateFinish(Look look)
    {
        switch (look)
        {
            case Look.FlushSteel:
                return FrontRoomsSurfaces.TryGet("Prop_StainlessBrushed") ?? FrontRoomsSurfaces.TryGet("Prop_AluminiumAnodised") ?? FrontRoomsSurfaces.TryGet("Prop_Aluminium");
            case Look.FlushIvory:
                return FrontRoomsSurfaces.TryGet("Prop_ThermosetIvory") ?? FrontRoomsSurfaces.TryGet("Prop_PlasticBeige");
            default:
                return FrontRoomsStairKit.Conduit;
        }
    }

    // The device: R3's DeviceMaterial(Finish.Ivory), keep the two in step (Prop_NylonIvory once P-4b adds it, else Prop_PlasticPutty;
    // a new device material then needs its _StairInside twin in tools/make_stair_inside_twins.py).
    static Material Device() => FrontRoomsSurfaces.TryGet("Prop_NylonIvory") ?? FrontRoomsSurfaces.TryGet("Prop_PlasticPutty");

    void OnDestroy()
    {
        // unconditionally: Unregister also drops an entry whose origin is already destroyed (children can go before the root)
        FrontRoomsPhoneDocks.Unregister(Origin);
        Docking = false;
        live.Remove(this);
    }
}
