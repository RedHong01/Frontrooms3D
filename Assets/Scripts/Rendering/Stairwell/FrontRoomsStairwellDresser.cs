using System.Collections.Generic;
using FrontRooms.Map;
using Unity.Profiling;
using UnityEngine;
using UnityEngine.Rendering;
using UnityEngine.Rendering.Universal;

/// <summary>
/// Stairwell A, production step 1 (game visual line; Red 2026-10-22 13:00 "look A", 15:5x "the stairwell is a safe
/// zone"): the look-A dressing of C22's one-cell stairwell X (FrontRoomsStairwell, the map line's) and of its EXIT
/// door's stair side (research/stairwell/10_directions.md 1.2-1.4, 2; NOTE_1022_red_safe_zone_READ_FIRST.md).
///
/// Hook (no game or map change): one dresser per map, added at FrontRooms3DGame.MapRunStarted (raised right after
/// map.Begin, which builds nothing, so the subscription stands before the first build); Attach also dresses an EXIT
/// already built (tools call it before Begin). ExitDoorBuilt(door, hinge, leaf, frame) comes on every build of the
/// EXIT edge (first build, RebuildChunk, a chunk streaming back, every floor after NextFloor) and there is no release
/// event, so each build is dressed from scratch on the fresh "Leaf rig" and "EXIT frame N-X" (never door.leaf, the
/// scaled cube); what hangs there goes with the chunk. The stairwell itself outlives its floor (the next floor starts
/// in it) and is dressed once, found by the EXIT's cell; its dress goes with it.
///
/// What it dresses:
/// - the EXIT door: the putty steel leaf and the hollow-metal frame finishes (A13's leaf / lock contrast needs the
///   pale leaf), three hinge knuckles, a 10 in kick plate and the STAIR A letter plate on the push face (maze side; TR16, 12-17
///   P0: at LetterAScale, 12 x 12 in, centred LetterAAlong from the hinge edge, so its A reads at 10 m: about 11 px tall on a
///   1080-line screen, where the 6 in plate's A was about 5 px; the art, the fob's copy and the 1.524 m centre stay),
///   the regular-arm closer solved every frame from the swing and the NO REENTRY / NEAREST REENTRY ON LEVEL {to}
///   plate on the pull face (stair side). The crossbar, the EXIT sign and A13's chain and padlock are not this
///   file's: the map's and FrontRoomsExitChain's (Rendering/Exit). The sign's EmissionGain and no-shadow rule are
///   checked here (a warning if the map ever changes them);
/// - the stairwell: block walls in warm putty over the tan band to 1.1 m with its cut-in line, the painted slab,
///   the grey-enamel landing fill, hollow-metal frames, the stair ID signs (south wall LEVEL token(k), north wall
///   LEVEL token(k + 1)), sign 7 AREA OF RESCUE ASSISTANCE over the south ID sign (lit steady on the emergency
///   circuit: it stays on through the floor change's blackout), the far (north) door's REENTRY ON THIS FLOOR plate
///   and lever (NOT AN EXIT on its corridor face), the sealed south leaf's stair face (knuckles, closer, NO
///   REENTRY), a 4 ft two-lamp wraparound and the twin-head battery unit with its red AC pilot (mains: dark in the
///   blackout), and its own reflection probe;
/// - the stairwell receptacle (A75, the tutorial line's PH9; FrontRoomsStairReceptacle): a galvanized handy box on the bare
///   east wall, centred, 0.46 m up, its EMT strapped up to the slab, in the own-lights finish; a phone dock at once (X never
///   moves), out of FrontRoomsPhoneDocks.Find while the dress root is inactive (X hidden); on every platform and under Today;
/// - the HALVERSON room marker (N9; FrontRoomsRoomMarkers): X's one ceiling unit (STAIR A and LANDING alike: one cell), on the slab
///   north of the wraparound, in the own-lights finish; on every platform and under Today;
/// - light (the safe zone): desktop = two soft-shadowed spots from the wraparound (the map's unshadowed point lamp
///   is switched off); phones and WebGL (the reduced tier) keep the map's lamp, no extra light, 1 px/mm
///   plates and a fixed reflection. Every stair light follows only the stairwell's LampLevel (the C22 blackout at
///   the floor change) and Visible (X's chunk built): never W1's dips, holds or WarnBurst (it is no map fixture, so
///   FrontRoomsWarnLamps never selects it), never CueInk (no print layer on any stair surface). The inside surfaces
///   are Stair_*Inside / planar Stair_* materials with _FR_OWN_LIGHTS, so the map's lamps (unshadowed 10-12 m spots
///   that light through the stair's walls and dip with W1) never reach the inside: this works with URP light layers
///   off (today) and replaces the rendering-layer separation the 10-22 draft planned.
///
/// Stairwell doors (zone doors run, 2026-11-06; research/double_doors/30_build.md Part S; inventory rows D1, D3): unless Today,
/// the three stair doors are hollow-metal kits in the same palette, render-only over the map's boxes as D1.6 does (the boxes keep
/// their objects and colliders; their renderers are forceRenderingOff, because FrontRoomsStairwell.SetVisible re-enables
/// 'enabled'): the EXIT leaf Kit_DoorLeaf_Stair on the leaf rig and its frame Kit_DoorFrame_StairExit (an SDI double-rabbet frame
/// on the map trim's own envelope, no shadow: C23) in the frame dress; the sealed south leaf Kit_DoorLeaf_StairWide and the shell's
/// south doorway frame Kit_DoorFrame_StairSouth; the north door's leaf Kit_DoorLeaf_StairNorth and Kit_DoorFrame_StairNorth (the
/// steel stair-door look owed since 10-22). Every A13 and stair anchor stays where it was (the leaves keep the map's 50 mm), the
/// leaves' stair faces take the own-lights finish (no skin needed), the band stops at the 2 in frame face, the two closers' shoes
/// move onto the new frame face (11.1 mm proud of the stair wall, as F4, not the boxes' 20 mm). Today = true (WebGL players
/// always) is today's dress byte for byte.
///
/// Behind the running title (structures_assets/stair_title/design.md, 2026-12-05): the slot's floor-1 plates are pre-baked from
/// MapPrebuilt in the order a player meets them (FrontRoomsStairSigns.Prebake, a budget a frame), and the EXIT step's dress is the
/// same statements in the same order, cut into pieces (the vestibule's S1-S13, the leaf's L1-L3): each handler makes the groups its
/// once-per-build guards read, then FrontRoomsStairWork runs the pieces, queued while the slot builds behind the title
/// (FrontRoomsStairWork.Deferring), at once and in order everywhere else. The fixed plates (FarDoor, NotAnExit, LetterA) are held
/// for the dresser's life, so a later floor's EXIT never bakes them again.
/// </summary>
[DefaultExecutionOrder(1000)]
public sealed class FrontRoomsStairwellDresser : MonoBehaviour
{
    public const string LeafDressName = "STAIR A dress (EXIT leaf)", FrameDressName = "STAIR A dress (EXIT frame)";
    public const string ShellDressName = "STAIR A dress (stairwell)", SealedLeafDressName = "STAIR A dress (sealed leaf)";
    public const string FarDoorDressName = "STAIR A dress (far door)", SpotNamePrefix = "Stair A wraparound light ";

#if UNITY_WEBGL && !UNITY_EDITOR
    /// <summary>WebGL players keep today's stair doors (rule 5).</summary>
    public static bool Today { get { return true; } set { } }
#else
    /// <summary>True: today's stair doors byte for byte (the map's boxes in the putty finish, the skins, the box frames). Set
    /// before a run starts (a dressed EXIT or stairwell keeps the look it was dressed with), as FrontRoomsDoubleDoorKit.Today.</summary>
    public static bool Today { get; set; }
#endif

    /// <summary>The stair door kits (Tools/Blender/frontrooms_kit/assets/door_leaf_stair*.py, door_frame_stair_*.py).</summary>
    public const string LeafKit = "Kit_DoorLeaf_Stair", LeafKitWide = "Kit_DoorLeaf_StairWide", LeafKitNorth = "Kit_DoorLeaf_StairNorth";
    public const string FrameKit = "Kit_DoorFrame_StairExit", FrameKitSouth = "Kit_DoorFrame_StairSouth", FrameKitNorth = "Kit_DoorFrame_StairNorth";
    /// <summary>The kits' finishes: the leaves' putty and the frames' brown-grey on PaintedMetal maps with today's mean colours
    /// (A13's leaf / lock contrast holds), the leaves with the DoorWear_Stair layer; the Inside ones take the stair's own lights.</summary>
    public const string DoorSteelName = "Stair_DoorSteel", DoorSteelInsideName = "Stair_DoorSteelInside";
    public const string KitLeafName = "stair leaf (kit)", KitFrameName = "stair frame (kit)";
    /// <summary>The closers' shoes on the kits' frame face (7/16 in proud of the stair wall: 0.1811 m from the EXIT's wall line,
    /// 0.0411 from the sealed leaf's hinge plane), with the shoe kit's mount 0.02 behind its origin, as ExitShoeOut / SealedShoeOut.</summary>
    public const float ExitShoeOutKit = .2011f, SealedShoeOutKit = .0611f;
    /// <summary>The kit frames' 2 in face: the band and its cut-in line stop there (TrimFace 0.07 under Today).</summary>
    public const float KitFrameFace = .0508f;
    /// <summary>The vestibule's room marker (N9; FrontRoomsRoomMarkers) on the slab, z from X's centre: its plate 0.54 m clear of the
    /// wraparound (z -0.125..0.125), 0.59 m off the north wall, 1.4 m from the receptacle's EMT up the east wall, 2 m from the twin-head's.</summary>
    public const float VestibuleMarkerZ = .70f;

    /// <summary>The stair door kits are dressed: not Today, and every kit is in the library (else today's dress, whole).</summary>
    public static bool KitsLive => !Today && KitsAvailable;

    public static bool KitsAvailable =>
        FrontRoomsKitLibrary.Has(LeafKit) && FrontRoomsKitLibrary.Has(LeafKitWide) && FrontRoomsKitLibrary.Has(LeafKitNorth)
        && FrontRoomsKitLibrary.Has(FrameKit) && FrontRoomsKitLibrary.Has(FrameKitSouth) && FrontRoomsKitLibrary.Has(FrameKitNorth);

    /// <summary>Desktop spot intensity (each of two) and range (10_directions 2.4, tuned for the one-cell vestibule).</summary>
    public static float SpotIntensity = 2.2f, SpotRange = 4.2f;
    public static readonly Color SpotColour = new Color(1f, .955f, .9f);
    /// <summary>The wraparound lens, lit (linear; x LampLevel).</summary>
    public static readonly Color LensEmission = new Color(1f, .97f, .92f) * 2.4f;
    public static readonly Color PilotEmission = new Color(1f, .08f, .04f) * 1.4f;
    /// <summary>The closer's shoe: its back on the stairwell frame head's face, 0.19 m in from the wall line (the shoe kit's mount is 0.02 behind its origin).</summary>
    public const float ExitShoeOut = .21f, SealedShoeOut = .07f;

    /// <summary>Tools: force the reduced tier (the phone frame) in the editor.</summary>
    public static bool ForceReducedForTools;

    /// <summary>Phones and WebGL: no extra lights, 1 px/mm plates, a fixed reflection.</summary>
    public static bool ReducedTier
    {
        get
        {
#if UNITY_WEBGL && !UNITY_EDITOR
            return true;
#else
            return ForceReducedForTools || FrontRoomsHandheld.Active;
#endif
        }
    }

    // ---------------------------------------------------------------- bootstrap

    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.SubsystemRegistration)]
    static void Boot()
    {
        FrontRooms3DGame.MapRunStarted -= OnMapRunStarted;
        FrontRooms3DGame.MapRunStarted += OnMapRunStarted;
        FrontRooms3DGame.FloorChanged -= OnFloorChanged;
        FrontRooms3DGame.FloorChanged += OnFloorChanged;
        registry.Clear();
    }

    static void OnMapRunStarted(FrontRoomsMapWorld map, FrontRoomsMapHunter relay)
    {
        var d = Attach(map);
        if (d != null) d.SetFloor(1);
    }

    static void OnFloorChanged(FrontRoomsMapWorld map, FrontRoomsMapHunter relay, int floor)
    {
        var d = map != null ? map.GetComponent<FrontRoomsStairwellDresser>() : null;
        if (d != null) d.SetFloor(floor);
    }

    // Title-time loading L1 (tech_art plan 40_title_loading.md section 4): the prebuilt slot's stairwell side is dressed as
    // floor 1's, so the warm pass draws it; the dresser is a component of the slot (OnDestroy cleans the registry and
    // releases its plates when the slot goes). SetFloor is idempotent, so the same map at MapRunStarted bakes nothing twice.
    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.AfterAssembliesLoaded)]
    static void HookPrebuilt()
    {
#if !((UNITY_WEBGL && !UNITY_EDITOR) || FRONTROOMS_WEBGL_PREVIEW)
        FrontRooms3DGame.MapPrebuilt -= OnMapPrebuilt;
        FrontRooms3DGame.MapPrebuilt += OnMapPrebuilt;
#endif
    }

    static void OnMapPrebuilt(FrontRoomsMapWorld slot)
    {
        var d = Attach(slot);
        if (d != null) d.SetFloor(1);
    }

    /// <summary>The map's dresser (added on first call). Tools call it before Begin; the game through MapRunStarted.</summary>
    public static FrontRoomsStairwellDresser Attach(FrontRoomsMapWorld map)
    {
        if (map == null) return null;
        var d = map.GetComponent<FrontRoomsStairwellDresser>();
        if (d == null) d = map.gameObject.AddComponent<FrontRoomsStairwellDresser>();
        d.Bind(map);
        return d;
    }

    static readonly List<FrontRoomsStairwellDresser> registry = new List<FrontRoomsStairwellDresser>();

    /// <summary>The level of the stairwell light in this cell (0..1), or -1 when no dressed stairwell stands there (for EXAMINE's CellLightAt).</summary>
    public static float StairwellLampAt(FrontRoomsMapWorld map, GridCoord cell)
    {
        foreach (var d in registry)
        {
            if (d == null || d.map != map) continue;
            foreach (var s in d.shells)
                if (s.sw != null && s.sw.Cell == cell) return s.sw.Visible ? s.sw.LampLevel : 0f;
        }
        return -1f;
    }

    // ---------------------------------------------------------------- state

    FrontRoomsMapWorld map;
    int floor = 1;
    /// <summary>The stair the current floor's EXIT leads down: k = floor - 1 (LEVEL token(k) to token(k + 1)).</summary>
    public int StairK => Mathf.Max(0, floor - 1);
    public int Floor => floor;

    sealed class Closer
    {
        public Transform kitRoot, arm, fore, shoe;
        public Vector3 spindle;
        public Quaternion lastRot;
        public Vector3 lastPos;
        public bool solved;
    }

    sealed class ExitDress
    {
        public FrontRoomsMapWorld.Door door;
        public Transform leaf, frame, leafDress, frameDress;
        public Closer closer;
        public int k;
    }

    sealed class ShellDress
    {
        public FrontRoomsStairwell sw;
        public GameObject root, sealedLeaf;
        public Light mapLamp;
        public readonly List<Light> spots = new List<Light>();
        // Every LOD's renderer of the wraparound lens and the AC pilot, with the slot (Run! B production kits: hand-built
        // LOD0/1/2, so the C22 blackout and LampLevel reach the LOD on screen, not only the last renderer found).
        public readonly List<Renderer> lenses = new List<Renderer>(), pilots = new List<Renderer>();
        public readonly List<int> lensSlots = new List<int>(), pilotSlots = new List<int>();
        public ReflectionProbe probe;
        public bool probeRendered;
        public float lastLevel = -1f;
        public int k;
        public Closer closer;
        public Transform housing, lensGo;
        // its pieces have all run (Tick leaves it alone until then)
        public bool ready;
    }

    ExitDress exit;
    readonly List<ShellDress> shells = new List<ShellDress>();
    // The floor's per-stair plates (ExitDoor, IdSign, IdSignFar for heldK) and the fixed ones (k-independent, held for the dresser's life).
    readonly List<FrontRoomsStairSigns.PlateSet> held = new List<FrontRoomsStairSigns.PlateSet>();
    readonly List<FrontRoomsStairSigns.PlateSet> heldFixed = new List<FrontRoomsStairSigns.PlateSet>();
    int heldK = -1;
    MaterialPropertyBlock block;

    public int ExitBuildsDressed { get; private set; }
    public int ShellsDressed { get; private set; }
    public FrontRoomsMapWorld Map => map;

    void Bind(FrontRoomsMapWorld m)
    {
        if (map == m) return;
        Unbind();
        map = m;
        map.ExitDoorBuilt += OnExitDoorBuilt;
        if (!registry.Contains(this)) registry.Add(this);
        CatchUp();
    }

    void Unbind()
    {
        if (map != null) map.ExitDoorBuilt -= OnExitDoorBuilt;
        map = null;
    }

    void OnDestroy()
    {
        Unbind();
        registry.Remove(this);
        foreach (var p in held) FrontRoomsStairSigns.Release(p);
        held.Clear();
        foreach (var p in heldFixed) FrontRoomsStairSigns.Release(p);
        heldFixed.Clear();
    }

    /// <summary>
    /// The run's floor (1 = LEVEL 0). This floor's per-stair plates (the ID signs and the EXIT door's NO REENTRY) are
    /// pre-baked over the following frames (FrontRoomsStairSigns.Prebake, FrontRoomsStairWork's budget), off the floor change's
    /// frame; a dressing that needs one sooner finishes it then (Acquire). The fixed plates are pre-baked once and held. Behind the
    /// title all six go in the order a player meets them: LetterA (the EXIT's maze face), ExitDoor, IdSign, IdSignFar, FarDoor,
    /// NotAnExit.
    /// </summary>
    public void SetFloor(int f)
    {
        // Idempotent (title-time loading: the same map can be told floor 1 at MapPrebuilt and again at MapRunStarted): the
        // floor's plates already held stay. A fresh dresser (nothing held) always pre-bakes.
        var target = Mathf.Max(1, f);
        if (target == floor && heldK == Mathf.Max(0, target - 1) && held.Count > 0) return;
        floor = target;
        heldK = StairK;
        foreach (var p in held) FrontRoomsStairSigns.Release(p);
        held.Clear();
        var fixedNeeded = heldFixed.Count == 0;
        if (fixedNeeded && FrontRoomsStairWork.Deferring) Hold(heldFixed, FrontRoomsStairSigns.Plate.LetterA, 0);
        Hold(held, FrontRoomsStairSigns.Plate.ExitDoor, heldK);
        Hold(held, FrontRoomsStairSigns.Plate.IdSign, heldK);
        Hold(held, FrontRoomsStairSigns.Plate.IdSignFar, heldK);
        if (!fixedNeeded) return;
        if (heldFixed.Count == 0) Hold(heldFixed, FrontRoomsStairSigns.Plate.LetterA, 0);
        Hold(heldFixed, FrontRoomsStairSigns.Plate.FarDoor, 0);
        Hold(heldFixed, FrontRoomsStairSigns.Plate.NotAnExit, 0);
    }

    static void Hold(List<FrontRoomsStairSigns.PlateSet> into, FrontRoomsStairSigns.Plate p, int k)
    {
        var set = FrontRoomsStairSigns.Prebake(p, k);
        if (set != null) into.Add(set);
    }

    /// <summary>Tools: the floor and its plates at once (the harness drives NextFloor itself).</summary>
    public void SetFloorForTools(int f)
    {
        SetFloor(f);
        foreach (var p in held) FrontRoomsStairSigns.Finish(p);
        foreach (var p in heldFixed) FrontRoomsStairSigns.Finish(p);
    }

    void CatchUp()
    {
        if (map == null) return;
        var door = map.ExitDoor;
        if (door == null || door.hinge == null) return;
        var leaf = door.hinge.Find(FrontRoomsMapWorld.ExitLeafRigName);
        var frame = door.hinge.parent != null ? door.hinge.parent.Find("EXIT frame " + door.a + "-" + door.b) : null;
        if (leaf != null && frame != null) OnExitDoorBuilt(door, door.hinge, leaf, frame);
    }

    // ---------------------------------------------------------------- the EXIT door

    void OnExitDoorBuilt(FrontRoomsMapWorld.Door door, Transform hinge, Transform leaf, Transform frame)
    {
        if (door == null || hinge == null || leaf == null || frame == null) return;
        if (block == null) block = new MaterialPropertyBlock();
        // The stairwell first (it outlives the build); then the build itself, once.
        DressShellFor(map.ExitCell);
        if (leaf.Find(LeafDressName) != null) return;
        var b = new LeafBuild(this) { e = new ExitDress { door = door, leaf = leaf, frame = frame, k = StairK } };

        // The push face: the side the map hung the crossbar on (the EXIT swings +1: +X, N's side), as A13 reads it.
        var bar = leaf.Find(FrontRoomsMapWorld.ExitCrossbarName);
        b.push = bar != null ? (bar.localPosition.x >= 0f ? 1f : -1f) : (door.swing >= 0f ? 1f : -1f);
        b.kits = KitsLive;

        // The build's two groups now: the guard above reads the leaf's, and A13's frame group follows this one under the frame, as
        // before. Everything else hangs on them in pieces L1-L3 (FrontRoomsStairWork: queued behind the title, at once elsewhere).
        // On the leaf rig (swings, jolts and rattles with the leaf).
        var ld = NewChild(leaf, LeafDressName);
        b.owner = ld.gameObject.AddComponent<FrontRoomsStairDressOwner>();
        b.e.leafDress = ld;
        // On the frame, in the door's shut frame (frame space: hinge.localPosition, door.closed).
        var fd = NewChild(frame, FrameDressName);
        fd.localPosition = hinge.localPosition;
        fd.localRotation = door.closed;
        b.e.frameDress = fd;
        FrontRoomsStairWork.Run(b);
    }

    // The EXIT build's pieces: the old handler's statements in their order, cut where nothing later in a piece depends on a frame
    // boundary (each piece reads only the build's own objects, which nothing else moves while the slot builds).
    sealed class LeafBuild : FrontRoomsStairWork.Steps
    {
        static readonly ProfilerMarker[] Markers =
        {
            new ProfilerMarker("FrontRooms.StairDress.L1"), new ProfilerMarker("FrontRooms.StairDress.L2"), new ProfilerMarker("FrontRooms.StairDress.L3"),
        };

        readonly FrontRoomsStairwellDresser d;
        public ExitDress e;
        public float push;
        public bool kits;
        public FrontRoomsStairDressOwner owner;

        public LeafBuild(FrontRoomsStairwellDresser d) : base(Markers) => this.d = d;

        protected override int Count => 3;
        protected override bool Alive => d != null && d.map != null && e.leaf != null && e.frame != null && e.leafDress != null && e.frameDress != null && owner != null;
        protected override void Run(int piece) => d.LeafPiece(this, piece);
    }

    void LeafPiece(LeafBuild b, int piece)
    {
        var e = b.e;
        var door = e.door;
        var leaf = e.leaf;
        var frame = e.frame;
        var ld = e.leafDress;
        var fd = e.frameDress;
        var push = b.push;
        var kits = b.kits;
        var face = ModuleUnits.DoorLeafThickness * .5f;
        switch (piece)
        {
            case 0:
            {
                // L1. Finishes: the map's cube leaf and its EXIT frame take the steel finishes (their renderers' material only).
                var leafRenderer = door.leaf != null ? door.leaf.GetComponent<Renderer>() : null;
                if (leafRenderer != null) leafRenderer.sharedMaterial = FrontRoomsStairKit.Leaf;
                // Stairwell doors: the kits draw the leaf and the frame; the map's cube and trim stay (collider, A13's and this dress's
                // parents) but are not drawn.
                if (kits && leafRenderer != null) leafRenderer.forceRenderingOff = true;
                foreach (var r in frame.GetComponentsInChildren<Renderer>(true))
                {
                    if (r.transform != frame) continue;   // only the map's own frame mesh, never A13's or this dress's children
                    r.sharedMaterial = FrontRoomsStairKit.Frame;
                    // C23: the EXIT frame casts no shadow (the map's rule; kept if a rebuild ever forgets it).
                    r.shadowCastingMode = ShadowCastingMode.Off;
                    if (kits) r.forceRenderingOff = true;
                }
                var sign = map.ExitSign;
                if (sign != null)
                {
                    if (Mathf.Abs(sign.EmissionGain - FrontRoomsMapWorld.ExitSignEmissionGain) > 1e-4f)
                        Debug.LogWarning("[StairwellA] EXIT sign EmissionGain " + sign.EmissionGain + " (expected " + FrontRoomsMapWorld.ExitSignEmissionGain + ")");
                    foreach (var r in sign.GetComponentsInChildren<Renderer>(true)) r.shadowCastingMode = ShadowCastingMode.Off;
                }
                Knuckles(ld, -push);
                // Stairwell doors: the hollow-metal leaf (its stair face already in the own-lights finish, its F13 cut-out made).
                if (kits) KitUnder(ld, LeafKit, push, KitLeafName, true);
                break;
            }
            case 1:
            {
                // L2. The pull face's skin (the safe zone): the map's cube leaf takes every light, so its stair face would dip with
                // W1 through the walls; a 0.8 mm skin in the stair's own-lights finish covers that face only.
                var cube = door.leaf != null ? door.leaf.transform : null;
                var lited = ExitLiteHole(leaf, cube, out var liteRect, out var liteHole);
                if (!kits) Skin(ld, leaf, cube, -push, FrontRoomsStairKit.LeafInside, lited ? liteRect : (Vector4?)null);
                // Door vision set A (Red 2026-10-30): the rated 4 x 25 in wired slot; the stairwell's steady light shows through it.
                if (lited)
                {
                    var kit = kits
                        ? HangExitLite(ld, cube, push, liteHole, FrontRoomsStairKit.Get(DoorSteelName), FrontRoomsStairKit.Get(DoorSteelInsideName), false)
                        : HangExitLite(ld, cube, push, liteHole, FrontRoomsStairKit.Leaf, FrontRoomsStairKit.LeafInside);
                    if (kit != null) FrontRoomsDoorLite.AttachMap(kit, door, leaf, liteRect, map);
                }
                // Push face (the maze side): the kick plate and the STAIR A letter plate (SPEC #6).
                Part(ld, "kick plate", FrontRoomsStairKit.KickPlate(.93f), FrontRoomsStairKit.Kick,
                    new Vector3(push * face, .012f, .5f), Quaternion.Euler(0f, 90f * push, 0f), ShadowCastingMode.Off);
                var letterA = Plate(ld, b.owner, FrontRoomsStairSigns.Plate.LetterA, e.k, new Vector3(push * (face + PlateOut), 1.524f, LetterAAlong), new Vector3(push, 0f, 0f));
                if (letterA != null) letterA.transform.localScale = new Vector3(LetterAScale, LetterAScale, 1f);
                // Pull face (the stair side): NO REENTRY / NEAREST REENTRY ON LEVEL {to} (SPEC #3).
                Plate(ld, b.owner, FrontRoomsStairSigns.Plate.ExitDoor, e.k, new Vector3(-push * (face + PlateOut), 1.524f, .5f), new Vector3(-push, 0f, 0f));
                break;
            }
            default:
            {
                // L3. Stairwell doors: the hollow-metal frame on the trim's envelope; no shadow (C23, as the trim).
                if (kits) KitUnder(fd, FrameKit, push, KitFrameName, false);
                // The closer: a regular arm on the stair side, its shoe on the stairwell frame head's face.
                e.closer = BuildCloser(ld, fd, kits ? ExitShoeOutKit : ExitShoeOut, push);

                exit = e;
                ExitBuildsDressed++;
                SolveCloser(e.closer, true);
                break;
            }
        }
    }

    static Transform NewChild(Transform parent, string name)
    {
        var t = new GameObject(name).transform;
        t.SetParent(parent, false);
        return t;
    }

    static MeshRenderer Part(Transform parent, string name, Mesh mesh, Material material, Vector3 position, Quaternion rotation, ShadowCastingMode shadows)
    {
        var go = new GameObject(name);
        go.transform.SetParent(parent, false);
        go.transform.localPosition = position;
        go.transform.localRotation = rotation;
        go.AddComponent<MeshFilter>().sharedMesh = mesh;
        var r = go.AddComponent<MeshRenderer>();
        r.sharedMaterial = material;
        r.shadowCastingMode = shadows;
        r.lightProbeUsage = LightProbeUsage.Off;
        return r;
    }

    /// <summary>A plate on a face: its back on the surface at <paramref name="at"/>, its face along <paramref name="normal"/>.</summary>
    MeshRenderer Plate(Transform parent, FrontRoomsStairDressOwner owner, FrontRoomsStairSigns.Plate kind, int k, Vector3 at, Vector3 normal)
    {
        var set = FrontRoomsStairSigns.Acquire(kind, k);
        if (set == null) return null;
        owner.plates.Add(set);
        return Part(parent, "plate " + kind + (set.text != null ? " (" + set.text + ")" : ""), FrontRoomsStairKit.PlateSlab(set.size), set.material,
            at, Quaternion.LookRotation(-normal, Vector3.up), ShadowCastingMode.Off);
    }

    /// <summary>Plates on a skinned face stand this far off the leaf (the skin is SkinOut off it).</summary>
    const float PlateOut = .001f, SkinOut = .0008f;

    /// <summary>TR16 (12-17 P0): the push face's STAIR A plate at this scale of its 6 in art (12 x 12 in), its centre this far
    /// along the leaf from the hinge edge: its latch-side edge about 75 mm short of the lite's frame (z 0.66).</summary>
    public const float LetterAScale = 2f, LetterAAlong = .43f;

    /// <summary>The C22 door's lite (door vision set A, F13): a rated 4 x 25 in wired kit (Tools interact_door_lite_exit.py).</summary>
    public const string ExitLiteKit = "Kit_DoorLite_Exit";
    /// <summary>The kit is authored on a 44 mm leaf; the map's cube leaf is 50 mm (ModuleUnits.DoorLeafThickness).</summary>
    const float ExitLiteScaleX = .025f / .022f;

    /// <summary>
    /// The lite's rect (z0, z1, y0, y1, visible glass) in the leaf's frame and its hole (the glass blank) in the cube's unit
    /// space; false with no kit, no cube, or on WebGL (FrontRoomsDoubleDoorKit.Lites: the WebGL track keeps its doors).
    /// </summary>
    static bool ExitLiteHole(Transform leafFrame, Transform cube, out Vector4 rect, out Vector4 hole)
    {
        rect = hole = default;
        if (cube == null || !ExitLiteRect(out rect)) return false;
        var c = leafFrame.InverseTransformPoint(cube.position);
        var s = cube.localScale;
        const float pocket = FrontRoomsDoubleDoorKit.LitePocket;
        hole = new Vector4((rect.x - pocket - c.z) / s.z, (rect.y + pocket - c.z) / s.z, (rect.z - pocket - c.y) / s.y, (rect.w + pocket - c.y) / s.y);
        return true;
    }

    /// <summary>
    /// Whether the EXIT carries its lite (door vision set A, F13), and its rect (z0, z1, y0, y1, visible glass) in the leaf's frame:
    /// lites on (not WebGL, FrontRoomsDoubleDoorKit.Lites) and the lite kit in the library.
    /// </summary>
    internal static bool ExitLiteRect(out Vector4 rect)
    {
        rect = default;
        if (!FrontRoomsDoubleDoorKit.Lites || !FrontRoomsKitLibrary.Has(ExitLiteKit)) return false;
        var info = FrontRoomsKitLibrary.GetInfo(ExitLiteKit);
        if (info == null || !info.HasLite) return false;
        rect = info.LiteRect;
        return true;
    }

    /// <summary>
    /// The walkable stair's static EXIT leaf (FrontRoomsStairShell, 80_stairwell 6.15 fix 3): where the map's EXIT carries its lite, the
    /// same rated wired lite in the leaf kit's own cut-out, dead (DARK for good: nothing is seen through it before or after the change), as
    /// the sealed leaf below takes it; both of its faces in <paramref name="inside"/>. Null where the EXIT has no lite (the caller closes
    /// the cut-out) or the kit is missing.
    /// </summary>
    internal static GameObject HangDeadExitLite(Transform dress, Transform root, Material inside)
    {
        if (!ExitLiteRect(out var rect)) return null;
        var kit = HangExitLite(dress, null, 1f, default, inside, inside, false);
        if (kit != null) FrontRoomsDoorLite.AttachDead(kit, root, rect);
        return kit;
    }

    /// <summary>
    /// Hangs the lite kit under a leaf's dressing (its screws on the stair side, face S) and swaps the cube's mesh for the holed
    /// leaf (render-only: the collider is the door's own, so the Relay's sight still stops at the leaf). A stair door kit carries its own
    /// cut-out: no cube is needed then (<paramref name="holeTheCube"/> false).
    /// </summary>
    static GameObject HangExitLite(Transform dress, Transform cube, float push, Vector4 hole, Material pushFace, Material stairFace, bool holeTheCube = true)
    {
        var filter = cube != null ? cube.GetComponent<MeshFilter>() : null;
        if (cube != null ? filter == null : holeTheCube) return null;
        var kit = FrontRoomsKitLibrary.Spawn(ExitLiteKit, dress, Vector3.zero, Quaternion.identity, new Vector3(-push * ExitLiteScaleX, 1f, 1f), false, "EXIT lite", false);
        if (kit == null) return null;
        // the stair door kits carry their own cut-out (the cube is not drawn then)
        if (holeTheCube) filter.sharedMesh = FrontRoomsDoorLite.HoledUnitLeaf(hole);
        foreach (var r in kit.GetComponentsInChildren<MeshRenderer>(true))
        {
            var mats = r.sharedMaterials;
            for (var i = 0; i < mats.Length; i++)
            {
                if (mats[i] == null) continue;
                if (mats[i].name == "Door_Enamel") mats[i] = stairFace;
                else if (mats[i].name == "Painted_Metal") mats[i] = pushFace;
            }
            r.sharedMaterials = mats;
        }
        return kit;
    }

    /// <summary>
    /// A skin over one face of a cube leaf (side +1: the leaf's +X face, -1: its -X face), parented to the leaf's rig so
    /// it swings and jolts with it: a quad SkinOut off the face, the leaf's size, in <paramref name="material"/>;
    /// <paramref name="liteRect"/>: open over the lite's glass blank.
    /// </summary>
    static void Skin(Transform parent, Transform rig, Transform cube, float side, Material material, Vector4? liteRect = null)
    {
        if (parent == null || rig == null || cube == null) return;
        var size = cube.localScale;
        var centre = rig.InverseTransformPoint(cube.position);
        var x = side * (size.x * .5f + SkinOut);
        var mesh = FrontRoomsStairKit.SkinQuad(size.z, size.y, side);
        if (liteRect.HasValue)
        {
            var q = liteRect.Value;
            const float pocket = FrontRoomsDoubleDoorKit.LitePocket;
            mesh = FrontRoomsStairKit.SkinQuadHoled(size.z, size.y, side, new Vector4(q.x - pocket - centre.z, q.y + pocket - centre.z, q.z - pocket - centre.y, q.w + pocket - centre.y));
        }
        var r = Part(parent, "stair face skin", mesh, material, new Vector3(centre.x + x, centre.y, centre.z), Quaternion.identity, ShadowCastingMode.Off);
        r.receiveShadows = true;
    }

    /// <summary>
    /// Stairwell doors: a stair door kit under its own root, mirrored as the closer kits are (the kits' +X is the pull face,
    /// the map hinges' +X the push face, so scale (-push, 1, 1)); render-only, no colliders, no EXAMINE. Shadows off for the
    /// EXIT frame (C23). Null when the kit is missing.
    /// </summary>
    static GameObject KitUnder(Transform parent, string kit, float push, string label, bool shadows)
    {
        var root = NewChild(parent, label + " root");
        root.localScale = new Vector3(-push, 1f, 1f);
        var go = FrontRoomsKitLibrary.Spawn(kit, root, Vector3.zero, Quaternion.identity, null, false, label, false);
        if (go != null && !shadows)
            foreach (var r in go.GetComponentsInChildren<Renderer>(true)) r.shadowCastingMode = ShadowCastingMode.Off;
        return go;
    }

    /// <summary>A shell doorway's kit (its frame): under the stair dress at the doorway hinge's shut pose (its door space).</summary>
    static GameObject KitAtHinge(Transform dressRoot, Transform stairwell, Transform hinge, Quaternion shut, string kit, string label)
    {
        if (hinge == null) return null;
        var at = NewChild(dressRoot, label + " (door space)");
        at.localPosition = dressRoot.InverseTransformPoint(stairwell.TransformPoint(hinge.localPosition));
        at.localRotation = Quaternion.Inverse(dressRoot.localRotation) * shut;
        return KitUnder(at, kit, 1f, label, true);
    }

    // Three 4 1/2 in ball-bearing butt hinges on the hinge edge, knuckles on the pull side (the leaf swings into X).
    static void Knuckles(Transform leafDress, float pullSign)
    {
        foreach (var y in new[] { .29f, 1.07f, 1.86f })
            Part(leafDress, "hinge knuckle", FrontRoomsStairKit.Knuckle, FrontRoomsStairKit.HingeSteel,
                new Vector3(pullSign * (ModuleUnits.DoorLeafThickness * .5f + .008f), y, -.002f), Quaternion.identity, ShadowCastingMode.On);
    }

    // ---------------------------------------------------------------- the closer (regular arm, stair side)

    /// <summary>
    /// Kit_DoorCloser_* on the pull face. The kits are authored in a door root with +X on the pull side; the leaf's
    /// and the frame's +X here is the push face (push = +1), so the kits hang under roots mirrored in X (scale
    /// -push, 1, 1). Body at the leaf's closer mount (the map leaf's face is 0.025), shoe shoeOut in front of the
    /// wall's centre line.
    /// </summary>
    static Closer BuildCloser(Transform leafSide, Transform frameSide, float shoeOut, float push)
    {
        if (!FrontRoomsKitLibrary.Has("Kit_DoorCloser_Body")) return null;
        var c = new Closer();
        var kitLeaf = NewChild(leafSide, "closer (kit root, pull side)");
        kitLeaf.localScale = new Vector3(-push, 1f, 1f);
        var kitFrame = NewChild(frameSide, "closer shoe (kit root, pull side)");
        kitFrame.localScale = new Vector3(-push, 1f, 1f);
        var face = ModuleUnits.DoorLeafThickness * .5f;
        var rs = Quaternion.Euler(0f, 90f, 0f);
        var mount = new Vector3(face, 2.027f, .545f);
        Spawn("Kit_DoorCloser_Body", kitLeaf, mount, rs);
        c.spindle = mount + rs * new Vector3(.025f, .0405f, .04f);
        c.shoe = Spawn("Kit_DoorCloser_Shoe", kitFrame, new Vector3(shoeOut, 2.13f, .10f), rs);
        c.arm = Spawn("Kit_DoorCloser_Arm", kitLeaf, c.spindle, Quaternion.identity);
        c.fore = Spawn("Kit_DoorCloser_Forearm", kitLeaf, c.spindle, Quaternion.identity);
        c.kitRoot = kitLeaf;
        return c;
    }

    /// <summary>A kit sidecar's anchor, or <paramref name="fallback"/> (the Run! B production value) without one.</summary>
    static Vector3 KitAnchor(FrontRoomsKitLibrary.Info info, string anchor, Vector3 fallback) =>
        info != null && info.TryAnchor(anchor, out var p) ? p : fallback;

    static Transform Spawn(string kit, Transform parent, Vector3 position, Quaternion rotation)
    {
        var go = FrontRoomsKitLibrary.Spawn(kit, parent, position, rotation, null, false, kit, false);
        return go != null ? go.transform : null;
    }

    /// <summary>The arm's elbow from the spindle (on the leaf) and the shoe (fixed): circle (spindle, 0.24) and circle
    /// (shoe, 0.26), the root farther from the leaf (kit +X); solved again whenever the leaf moved.</summary>
    static void SolveCloser(Closer c, bool force)
    {
        if (c == null || c.kitRoot == null || c.shoe == null || c.arm == null || c.fore == null) return;
        var rot = c.kitRoot.rotation;
        var pos = c.kitRoot.position;
        if (!force && c.solved && rot == c.lastRot && pos == c.lastPos) return;
        c.lastRot = rot;
        c.lastPos = pos;
        c.solved = true;
        const float a = .24f, b = .26f;
        var shoe = c.kitRoot.InverseTransformPoint(c.shoe.position);
        var p0 = new Vector2(c.spindle.x, c.spindle.z);
        var p1 = new Vector2(shoe.x, shoe.z);
        var dist = Mathf.Max(1e-4f, Vector2.Distance(p0, p1));
        var along = (a * a - b * b + dist * dist) / (2f * dist);
        var h = Mathf.Sqrt(Mathf.Max(0f, a * a - along * along));
        var dir = (p1 - p0) / dist;
        var mid = p0 + dir * Mathf.Min(along, a);
        var perp = new Vector2(-dir.y, dir.x);
        var e1 = mid + perp * h;
        var e2 = mid - perp * h;
        var e = e1.x >= e2.x ? e1 : e2;
        c.arm.localPosition = c.spindle;
        c.arm.localRotation = Quaternion.Euler(0f, Yaw(p0, e), 0f);
        c.fore.localPosition = new Vector3(e.x, c.spindle.y, e.y);
        c.fore.localRotation = Quaternion.Euler(0f, Yaw(e, p1), 0f);
    }

    static float Yaw(Vector2 from, Vector2 to) => Mathf.Atan2(-(to.y - from.y), to.x - from.x) * Mathf.Rad2Deg;

    // ---------------------------------------------------------------- the stairwell

    void DressShellFor(GridCoord cell)
    {
        foreach (var s in shells) if (s.sw != null && s.sw.Cell == cell && s.sw.Map == map) return;
        foreach (var sw in FindObjectsByType<FrontRoomsStairwell>(FindObjectsInactive.Exclude))
            if (sw != null && sw.Map == map && sw.Cell == cell && sw.transform.Find(ShellDressName) == null)
            {
                DressShell(sw, StairK);
                return;
            }
    }

    /// <summary>Tools: dress a stairwell for stair k at once (the harness builds its own).</summary>
    public void DressShellForTools(FrontRoomsStairwell sw, int k)
    {
        if (sw != null && sw.transform.Find(ShellDressName) == null) DressShell(sw, k);
    }

    void DressShell(FrontRoomsStairwell sw, int k)
    {
        if (block == null) block = new MaterialPropertyBlock();
        var t = sw.transform;
        var b = new ShellBuild(this) { sw = sw, t = t, k = k, kits = KitsLive, s = new ShellDress { sw = sw, k = k } };
        // The dress root and its owner now, and the dress listed (not ready: Tick leaves it alone, and DressShellFor's cell guard
        // holds); everything else in pieces S1-S13 (FrontRoomsStairWork: queued behind the title, at once elsewhere). The root is the
        // stairwell's last child either way (S1's loop below reads the shell's own boxes by name only).
        var root = NewChild(t, ShellDressName);
        b.owner = root.gameObject.AddComponent<FrontRoomsStairDressOwner>();
        b.root = root;
        b.s.root = root.gameObject;
        shells.Add(b.s);
        FrontRoomsStairWork.Run(b);
    }

    // The vestibule's pieces: the old DressShell's statements in their order, a block a piece.
    sealed class ShellBuild : FrontRoomsStairWork.Steps
    {
        static readonly ProfilerMarker[] Markers =
        {
            new ProfilerMarker("FrontRooms.StairDress.S1"), new ProfilerMarker("FrontRooms.StairDress.S2"), new ProfilerMarker("FrontRooms.StairDress.S3"),
            new ProfilerMarker("FrontRooms.StairDress.S4"), new ProfilerMarker("FrontRooms.StairDress.S5"), new ProfilerMarker("FrontRooms.StairDress.S6"),
            new ProfilerMarker("FrontRooms.StairDress.S7"), new ProfilerMarker("FrontRooms.StairDress.S8"), new ProfilerMarker("FrontRooms.StairDress.S9"),
            new ProfilerMarker("FrontRooms.StairDress.S10"), new ProfilerMarker("FrontRooms.StairDress.S11"), new ProfilerMarker("FrontRooms.StairDress.S12"),
            new ProfilerMarker("FrontRooms.StairDress.S13"),
        };

        readonly FrontRoomsStairwellDresser d;
        public ShellDress s;
        public FrontRoomsStairwell sw;
        public Transform t, root, north, nd, south, sd;
        public FrontRoomsStairDressOwner owner;
        public bool kits;
        public int k;

        public ShellBuild(FrontRoomsStairwellDresser d) : base(Markers) => this.d = d;

        protected override int Count => 13;
        protected override bool Alive => d != null && sw != null && root != null && owner != null;
        protected override void Run(int piece) => d.ShellPiece(this, piece);
    }

    void ShellPiece(ShellBuild b, int piece)
    {
        var s = b.s;
        var sw = b.sw;
        var t = b.t;
        var root = b.root;
        var owner = b.owner;
        var kits = b.kits;
        var k = b.k;
        const float half = ModuleUnits.Cell * .5f;
        var inner = half - FrontRoomsStairwell.Inset - FrontRoomsStairwell.ShellThickness;
        var ceiling = FrontRoomsStairwell.CeilingHeight;
        const float idX = .88f, idY = 1.524f;
        switch (piece)
        {
            case 0:
            {
                // S1. The shell's own boxes take look A (named as FrontRoomsStairwell.Build and Doorway make them). The north end
                // wall (JoinNextFloor) is the map's paper on the next floor's corridor and is left as it is.
                foreach (Transform c in t)
                {
                    var r = c.GetComponent<Renderer>();
                    var n = c.name;
                    if (r != null)
                    {
                        if (n.StartsWith("Wall ")) r.sharedMaterial = FrontRoomsStairKit.Block;
                        else if (n == "Floor") r.sharedMaterial = FrontRoomsStairKit.Fill;
                        else if (n == "Ceiling") r.sharedMaterial = FrontRoomsStairKit.Slab;
                        else if (n.StartsWith("Frame "))
                        {
                            r.sharedMaterial = FrontRoomsStairKit.FrameInside;
                            // Stairwell doors: the doorway frame kits fill the same 70 mm holes; the boxes are not drawn
                            if (kits) r.forceRenderingOff = true;
                        }
                    }
                    if (n == "Lamp housing") s.housing = c;
                    if (n == "Lamp lens") s.lensGo = c;
                }
                // The south leaf (static, shown from the seal on) is seen only from inside; the north leaf is the next floor's
                // start door and is seen from its corridor too, so it takes every light.
                SetLeaf(t, "Door hinge stairwell south", FrontRoomsStairKit.LeafInside, kits);
                SetLeaf(t, "Door hinge stairwell north", FrontRoomsStairKit.Leaf, kits);
                s.mapLamp = sw.Lamp;
                break;
            }
            case 1:
            {
                // S2. The band to 1.1 m and its cut-in line, painted over the block (overlays 1.5 / 2 mm off the inner faces).
                // (stairwell doors: the band runs on to the kits' 2 in frame face, over the block infill)
                var frameFace = kits ? KitFrameFace : ModuleUnits.TrimFace;
                var southGap = FrontRoomsStairwell.SouthOpeningWidth * .5f + frameFace;
                var northGap = FrontRoomsStairwell.NorthOpeningWidth * .5f + frameFace;
                var band = new FrontRoomsStairKit.MB();
                var cut = new FrontRoomsStairKit.MB();
                BandWall(band, cut, new Vector3(-inner, 0f, 0f), Vector3.right, Vector3.forward, -inner, inner, 0f);
                BandWall(band, cut, new Vector3(inner, 0f, 0f), Vector3.left, Vector3.back, -inner, inner, 0f);
                BandWall(band, cut, new Vector3(0f, 0f, -inner), Vector3.forward, Vector3.left, -inner, inner, southGap);
                BandWall(band, cut, new Vector3(0f, 0f, inner), Vector3.back, Vector3.right, -inner, inner, northGap);
                var bandMesh = band.ToMesh("Stair A / band " + sw.Cell);
                var cutMesh = cut.ToMesh("Stair A / cut-in " + sw.Cell);
                owner.meshes.Add(bandMesh);
                owner.meshes.Add(cutMesh);
                Part(root, "block band (tan semi-gloss)", bandMesh, FrontRoomsStairKit.Band, Vector3.zero, Quaternion.identity, ShadowCastingMode.Off);
                Part(root, "band cut-in line", cutMesh, FrontRoomsStairKit.CutInLine, Vector3.zero, Quaternion.identity, ShadowCastingMode.Off);
                break;
            }
            case 2:
            {
                // S3. The stair ID signs, latch side (east) of each door, centre 5 ft (UBC 1991 3306(p); SPEC #2).
                Plate(root, owner, FrontRoomsStairSigns.Plate.IdSign, k, new Vector3(idX, idY, -inner), Vector3.forward);
                Plate(root, owner, FrontRoomsStairSigns.Plate.IdSignFar, k, new Vector3(idX, idY, inner), Vector3.back);
                // Sign 7 (SPEC v1.3): centred over the south ID sign, a 2 in gap, box bottom 1.753 m; lit steady.
                var idTop = idY + FrontRoomsStairSigns.SizeOf(FrontRoomsStairSigns.Plate.IdSign).y * .5f;
                var rescue = NewChild(root, "sign 7 AREA OF RESCUE ASSISTANCE");
                rescue.localPosition = new Vector3(idX, idTop + .0508f + FrontRoomsStairKit.RescueBox.y * .5f, -inner);
                rescue.localRotation = Quaternion.LookRotation(Vector3.forward, Vector3.up);
                Part(rescue, "box (white enamel steel)", FrontRoomsStairKit.RescueBoxMesh, FrontRoomsStairKit.SignBox, Vector3.zero, Quaternion.identity, ShadowCastingMode.On);
                Part(rescue, "face (lit, emergency circuit)", FrontRoomsStairKit.RescueFaceMesh, FrontRoomsStairKit.RescueFaceMaterial, Vector3.zero, Quaternion.identity, ShadowCastingMode.Off);
                break;
            }
            case 3:
            {
                // S4. The far (north) door: its hinge's +X is X's side. REENTRY ON THIS FLOOR and a lever on it; NOT AN EXIT outside.
                var north = b.north = t.Find("Door hinge stairwell north");
                if (north == null) break;
                b.nd = NewChild(north, FarDoorDressName);
                // its stair face in the own-lights finish (the corridor face keeps the leaf's: it is seen from the next floor)
                var northLeaf = north.Find("Door leaf");
                if (kits)
                {
                    // Stairwell doors: the steel stair door (its stair face in the own-lights finish, the latch at the lever),
                    // its butts on the corridor side (it is pushed open out of the stair) and the doorway's frame
                    KitUnder(b.nd, LeafKitNorth, 1f, KitLeafName, true);
                    Knuckles(b.nd, -1f);
                    KitAtHinge(root, t, north, Quaternion.LookRotation(Vector3.right, Vector3.up), FrameKitNorth, KitFrameName + " north");
                }
                else Skin(b.nd, north, northLeaf, 1f, FrontRoomsStairKit.LeafInside);
                break;
            }
            case 4:
            {
                // S5. The far door's plates (REENTRY ON THIS FLOOR on its stair face, NOT AN EXIT outside), its rose and lever.
                var nd = b.nd;
                if (b.north == null || nd == null) break;
                var face = ModuleUnits.DoorLeafThickness * .5f;
                Plate(nd, owner, FrontRoomsStairSigns.Plate.FarDoor, k, new Vector3(face + PlateOut, 1.524f, .5f), Vector3.right);
                Plate(nd, owner, FrontRoomsStairSigns.Plate.NotAnExit, k, new Vector3(-face, 1.524f, .5f), Vector3.left);
                var rose = Spawn("Kit_Lock_Rose", nd, new Vector3(face, .968f, .92f), Quaternion.Euler(0f, 90f, 0f));
                if (rose != null) Spawn("Kit_Lock_Lever", rose, new Vector3(0f, 0f, .01f), Quaternion.identity);
                break;
            }
            case 5:
            {
                // S6. The sealed south leaf (shown from the seal on: the EXIT door seen from X on this floor and the next): its
                // stair face, as the map leaf's: knuckles, the closer (its shoe on the frame head's face), NO REENTRY. The
                // south hinge's +X faces N, so the stair side is -X (push = +1 as the map's EXIT).
                var south = b.south = t.Find("Door hinge stairwell south");
                if (south == null) break;
                var sd = b.sd = NewChild(south, SealedLeafDressName);
                Knuckles(sd, -1f);
                // Stairwell doors: the sealed leaf as the EXIT's stair face (a 1.12 m opening's leaf, every face the own lights)
                if (kits) KitUnder(sd, LeafKitWide, 1f, KitLeafName, true);
                // Door vision set A: the same slot, seen from the stair, dead: dark wired glass (nothing behind it to show).
                var cube = south.Find("Door leaf");
                if (ExitLiteHole(south, cube, out var liteRect, out var liteHole))
                {
                    var inside = kits ? FrontRoomsStairKit.Get(DoorSteelInsideName) : FrontRoomsStairKit.LeafInside;
                    var kit = HangExitLite(sd, cube, 1f, liteHole, inside, inside, !kits);
                    if (kit != null) FrontRoomsDoorLite.AttachDead(kit, south, liteRect);
                }
                break;
            }
            case 6:
            {
                // S7. Its NO REENTRY, the closer on its lining side, and the doorway's frame.
                var south = b.south;
                var sd = b.sd;
                if (south == null || sd == null) break;
                Plate(sd, owner, FrontRoomsStairSigns.Plate.ExitDoor, k, new Vector3(-ModuleUnits.DoorLeafThickness * .5f, 1.524f, .5f), Vector3.left);
                var lining = NewChild(south, "lining side");
                s.closer = BuildCloser(sd, lining, kits ? SealedShoeOutKit : SealedShoeOut, 1f);
                SolveCloser(s.closer, true);
                s.sealedLeaf = sd.gameObject;
                lining.SetParent(sd, true);
                // the doorway's frame stands from the start (the EXIT door is seen through it until the seal)
                if (kits) KitAtHinge(root, t, south, south.localRotation, FrameKitSouth, KitFrameName + " south");
                break;
            }
            case 7:
            {
                // S8. The 4 ft two-lamp wraparound on the slab, across X (it replaces the map's housing and lens).
                var wrap = Spawn("Kit_WrapFixture_4ft", root, new Vector3(0f, ceiling, 0f), Quaternion.identity);
                if (wrap != null)
                {
                    foreach (var r in wrap.GetComponentsInChildren<Renderer>(true))
                    {
                        r.shadowCastingMode = ShadowCastingMode.Off;
                        var mats = r.sharedMaterials;
                        for (var i = 0; i < mats.Length; i++)
                            if (mats[i] != null && mats[i].name.StartsWith("Run_WrapLens")) { s.lenses.Add(r); s.lensSlots.Add(i); }
                    }
                    if (s.housing != null) s.housing.gameObject.SetActive(false);
                    if (s.lensGo != null) s.lensGo.gameObject.SetActive(false);
                }
                else Debug.LogWarning("[StairwellA] Kit_WrapFixture_4ft is missing: the map's lamp housing stays");
                break;
            }
            case 8:
            {
                // S9. The HALVERSON room marker (N9; FrontRoomsRoomMarkers): X's one, STAIR A and LANDING alike (one cell), on the slab
                // north of the wraparound (VestibuleMarkerZ), its strip along x as the wrap; every slot on its own-lights twin, no shadow.
                // On every platform and under Today, as the receptacle.
                var marker = FrontRoomsRoomMarkers.Spawn(root, new Vector3(0f, ceiling, VestibuleMarkerZ),
                    FrontRoomsRoomMarkers.YawFor(false, map != null && map.Cache != null ? map.Cache.Generator.Seed : 0, sw.Cell), FrontRoomsRoomMarkers.NamePrefix + sw.Cell);
                if (marker != null)
                    foreach (var r in marker.GetComponentsInChildren<Renderer>(true))
                    {
                        r.shadowCastingMode = ShadowCastingMode.Off;
                        var mats = r.sharedMaterials;
                        for (var i = 0; i < mats.Length; i++) mats[i] = FrontRoomsStairShell.OwnLightsTwin(mats[i]);
                        r.sharedMaterials = mats;
                    }
                break;
            }
            case 9:
            {
                // S10. The twin-head battery unit, high on the hinge-side (west) wall by the EXIT, normal power: heads dark, the red
                // AC pilot lit (two 6 V sealed-beam heads, one on each door). Run! B production kits (2026-10-31): the cabinet's
                // origin is on its back face (the wall), so its back is set on the wall from the sidecar's bounds (the r8 look-dev
                // kit's mid-depth origin gave -inner + 0.05); the yoke mounts, the trunnion and the conduit feed come from the
                // sidecar anchors (production: mounts (+-0.112, 0.201, 0.059), feed (0, 0.1965, 0.03)).
                var cabInfo = FrontRoomsKitLibrary.GetInfo("Kit_EmergencyTwinHead");
                var cabBack = cabInfo != null ? cabInfo.Min.z : 0f;
                var cab = Spawn("Kit_EmergencyTwinHead", root, new Vector3(-inner - cabBack, 1.98f, -.95f), Quaternion.Euler(0f, 90f, 0f));
                if (cab != null)
                {
                    foreach (var cr in cab.GetComponentsInChildren<Renderer>(true))
                    {
                        var mats = cr.sharedMaterials;
                        for (var i = 0; i < mats.Length; i++)
                            if (mats[i] != null && mats[i].name.StartsWith("Run_NeonPilot")) { s.pilots.Add(cr); s.pilotSlots.Add(i); }
                    }
                    var aims = new[] { t.TransformPoint(new Vector3(0f, 1.0f, -inner)), t.TransformPoint(new Vector3(0f, .2f, inner)) };
                    var mounts = new[] { KitAnchor(cabInfo, "mount_l", new Vector3(.112f, .201f, .0593f)), KitAnchor(cabInfo, "mount_r", new Vector3(-.112f, .201f, .0593f)) };
                    var trunnion = KitAnchor(FrontRoomsKitLibrary.GetInfo("Kit_EmergencyTwinHead_Yoke"), "trunnion", new Vector3(0f, .085f, 0f));
                    for (var i = 0; i < 2; i++)
                    {
                        var yoke = Spawn("Kit_EmergencyTwinHead_Yoke", cab, mounts[i], Quaternion.identity);
                        if (yoke == null) continue;
                        var head = Spawn("Kit_EmergencyTwinHead_Lamp", yoke, trunnion, Quaternion.identity);
                        if (head == null) continue;
                        var dir = aims[i] - head.position;
                        var dCab = cab.InverseTransformDirection(dir);
                        yoke.localRotation = Quaternion.Euler(0f, Mathf.Atan2(dCab.x, dCab.z) * Mathf.Rad2Deg, 0f);
                        var dYoke = yoke.InverseTransformDirection(dir);
                        head.localRotation = Quaternion.Euler(Mathf.Atan2(-dYoke.y, dYoke.z) * Mathf.Rad2Deg, 0f, 0f);
                    }
                    // EMT from the unit to the slab
                    var feed = root.InverseTransformPoint(cab.TransformPoint(KitAnchor(cabInfo, "feed", new Vector3(0f, .1965f, .03f))));
                    Part(root, "unit feed EMT", FrontRoomsStairKit.EmtRun(Mathf.Max(.05f, ceiling - feed.y)), FrontRoomsStairKit.Conduit, feed, Quaternion.identity, ShadowCastingMode.On);
                }
                break;
            }
            case 10:
            {
                // S11. The stairwell receptacle (A75; FrontRoomsStairReceptacle): a galvanized handy box on the bare east wall, centred,
                // 0.46 m up (1 m off the walk, outside the EXIT leaf's sweep and the north door's), its EMT strapped up to the slab, own
                // lights. It docks at once: X never moves, the player stays in it through the change; while X is hidden its dress root is
                // inactive, and FrontRoomsPhoneDocks.Find skips it. Gameplay, so neither Today nor the reduced tier changes it.
                FrontRoomsStairReceptacle.Build(root, new Vector3(inner, FrontRoomsStairReceptacle.CentreHeight, 0f), Quaternion.LookRotation(Vector3.left, Vector3.up), ceiling, true);
                break;
            }
            case 11:
            {
                // S12. Light: desktop = two soft-shadowed spots under the wraparound; the reduced tier keeps the map's lamp.
                if (!ReducedTier)
                {
                    foreach (var x in new[] { -.3f, .3f })
                    {
                        var go = new GameObject(SpotNamePrefix + (x < 0f ? "W" : "E"));
                        go.transform.SetParent(root, false);
                        go.transform.localPosition = new Vector3(x, ceiling - .09f, 0f);
                        go.transform.localRotation = Quaternion.Euler(90f, 0f, 0f);
                        var l = go.AddComponent<Light>();
                        l.type = LightType.Spot;
                        l.spotAngle = 170f;
                        l.innerSpotAngle = 120f;
                        l.range = SpotRange;
                        l.color = SpotColour;
                        l.intensity = SpotIntensity;
                        l.shadows = LightShadows.Soft;
                        l.shadowStrength = .92f;
                        l.shadowNearPlane = .05f;
                        l.shadowBias = .02f;
                        l.shadowNormalBias = .3f;
                        var extra = go.AddComponent<UniversalAdditionalLightData>();
                        extra.usePipelineSettings = false;
                        s.spots.Add(l);
                    }
                    if (s.mapLamp != null) s.mapLamp.enabled = false;
                }

                // X's own reflection (not Level 0's): desktop a realtime box probe rendered once when lit and shown; the reduced
                // tier a fixed one (a small cube of the room's mean colour).
                var pgo = new GameObject("Stair A reflection");
                pgo.transform.SetParent(root, false);
                pgo.transform.localPosition = new Vector3(0f, ceiling * .5f, 0f);
                var probe = pgo.AddComponent<ReflectionProbe>();
                probe.size = new Vector3(2f * inner, ceiling, 2f * inner);
                probe.center = Vector3.zero;
                probe.boxProjection = true;
                probe.importance = 10;
                probe.blendDistance = 0f;
                probe.resolution = 64;
                probe.hdr = true;
                probe.nearClipPlane = .05f;
                probe.farClipPlane = 6f;
                if (!ReducedTier && QualitySettings.realtimeReflectionProbes)
                {
                    probe.mode = ReflectionProbeMode.Realtime;
                    probe.refreshMode = ReflectionProbeRefreshMode.ViaScripting;
                    probe.timeSlicingMode = ReflectionProbeTimeSlicingMode.AllFacesAtOnce;
                }
                else
                {
                    probe.mode = ReflectionProbeMode.Custom;
                    probe.customBakedTexture = FixedCube();
                    s.probeRendered = true;
                }
                s.probe = probe;
                break;
            }
            default:
            {
                // S13. Dressed: counted, and its first Tick (the root shown or hidden with X, lights and probe to the lamp level).
                s.ready = true;
                ShellsDressed++;
                Tick(s);
                break;
            }
        }
    }

    static void SetLeaf(Transform stairwell, string hinge, Material material, bool hide)
    {
        var h = stairwell.Find(hinge);
        var leaf = h != null ? h.Find("Door leaf") : null;
        var lr = leaf != null ? leaf.GetComponent<Renderer>() : null;
        if (lr != null) lr.sharedMaterial = material;
        // stairwell doors: the leaf kit draws it (render-only; the cube's collider and SetVisible's 'enabled' stay the map's)
        if (lr != null && hide) lr.forceRenderingOff = true;
    }

    static Cubemap fixedCube;
    static Cubemap FixedCube()
    {
        if (fixedCube != null) return fixedCube;
        var c = new Cubemap(8, TextureFormat.RGBAHalf, false) { name = "Stair A fixed reflection", hideFlags = HideFlags.DontSave };
        // the room's mean radiance under its lamp: putty block at about the walk path's post level
        var wall = (Color)FrontRoomsStairKit.BlockPutty.linear * .32f;
        var floorC = (Color)FrontRoomsStairKit.TreadFill.linear * .28f;
        var lamp = new Color(1.4f, 1.36f, 1.3f);
        var px = new Color[64];
        foreach (var f in new[] { CubemapFace.PositiveX, CubemapFace.NegativeX, CubemapFace.PositiveZ, CubemapFace.NegativeZ, CubemapFace.PositiveY, CubemapFace.NegativeY })
        {
            var col = f == CubemapFace.NegativeY ? floorC : f == CubemapFace.PositiveY ? Color.Lerp(wall, lamp, .25f) : wall;
            for (var i = 0; i < px.Length; i++) px[i] = col;
            c.SetPixels(px, f);
        }
        c.Apply(false, true);
        fixedCube = c;
        return c;
    }

    // One wall's band from x0 to x1 along 'along' (0 at 'origin'), leaving out |x| < gap (a doorway and its frame).
    static void BandWall(FrontRoomsStairKit.MB band, FrontRoomsStairKit.MB cut, Vector3 origin, Vector3 normal, Vector3 along, float x0, float x1, float gap)
    {
        var spans = gap > 0f ? new[] { new Vector2(x0, -gap), new Vector2(gap, x1) } : new[] { new Vector2(x0, x1) };
        foreach (var s in spans)
        {
            if (s.y - s.x < .01f) continue;
            var o = origin + normal * .0015f;
            var oc = origin + normal * .002f;
            var y0 = FrontRoomsStairKit.BandTop - FrontRoomsStairKit.CutInHeight * .5f;
            var y1 = FrontRoomsStairKit.BandTop + FrontRoomsStairKit.CutInHeight * .5f;
            band.Quad(o + along * s.x, o + along * s.y, o + along * s.y + Vector3.up * FrontRoomsStairKit.BandTop, o + along * s.x + Vector3.up * FrontRoomsStairKit.BandTop, normal,
                new Vector2(s.x, 0f), new Vector2(s.y, 0f), new Vector2(s.y, FrontRoomsStairKit.BandTop), new Vector2(s.x, FrontRoomsStairKit.BandTop));
            cut.Quad(oc + along * s.x + Vector3.up * y0, oc + along * s.y + Vector3.up * y0, oc + along * s.y + Vector3.up * y1, oc + along * s.x + Vector3.up * y1, normal,
                new Vector2(s.x, y0), new Vector2(s.y, y0), new Vector2(s.y, y1), new Vector2(s.x, y1));
        }
    }

    // ---------------------------------------------------------------- every frame

    void LateUpdate()
    {
        if (!Application.isPlaying) return;
        Tick();
    }

    /// <summary>Tools in edit mode, where LateUpdate does not run: one frame of the mirror (lights, closer).</summary>
    public void TickForTools() => Tick();

    void Tick()
    {
        for (var i = shells.Count - 1; i >= 0; i--)
        {
            var s = shells[i];
            if (s.sw == null || s.root == null) { shells.RemoveAt(i); continue; }
            // a vestibule whose pieces are still queued (behind the title): its last piece ticks it
            if (!s.ready) continue;
            Tick(s);
        }
        if (exit != null)
        {
            if (exit.leafDress == null) exit = null;
            else SolveCloser(exit.closer, false);
        }
    }

    void Tick(ShellDress s)
    {
        var visible = s.sw.Visible;
        var level = s.sw.LampLevel;
        if (s.root.activeSelf != visible) s.root.SetActive(visible);
        if (s.sealedLeaf != null)
        {
            var sealedShown = visible && s.sw.Sealed;
            if (s.sealedLeaf.activeSelf != sealedShown) s.sealedLeaf.SetActive(sealedShown);
        }
        // The map's housing and lens stay off under the wraparound; its lamp stays off where the spots replace it
        // (FrontRoomsStairwell turns it back on with every SetVisible / LampLevel: the stair's light level only).
        if (s.lenses.Count > 0)
        {
            if (s.housing != null && s.housing.gameObject.activeSelf) s.housing.gameObject.SetActive(false);
            if (s.lensGo != null && s.lensGo.gameObject.activeSelf) s.lensGo.gameObject.SetActive(false);
        }
        if (s.spots.Count > 0 && s.mapLamp != null && s.mapLamp.enabled) s.mapLamp.enabled = false;
        if (Mathf.Abs(level - s.lastLevel) > 1e-4f)
        {
            s.lastLevel = level;
            foreach (var l in s.spots)
            {
                l.intensity = SpotIntensity * level;
                l.enabled = level > .001f;
            }
            if (block == null) block = new MaterialPropertyBlock();
            // every LOD's lens and pilot follow the level (the C22 blackout reaches the LOD on screen)
            for (var i = 0; i < s.lenses.Count; i++)
            {
                if (s.lenses[i] == null) continue;
                s.lenses[i].GetPropertyBlock(block, s.lensSlots[i]);
                block.SetColor("_EmissionColor", LensEmission * level);
                s.lenses[i].SetPropertyBlock(block, s.lensSlots[i]);
            }
            for (var i = 0; i < s.pilots.Count; i++)
            {
                if (s.pilots[i] == null) continue;
                // the pilot shows mains power: dark in the blackout
                s.pilots[i].GetPropertyBlock(block, s.pilotSlots[i]);
                block.SetColor("_EmissionColor", PilotEmission * Mathf.Clamp01(level * 2f - 1f));
                s.pilots[i].SetPropertyBlock(block, s.pilotSlots[i]);
            }
            if (s.probe != null) s.probe.intensity = level;
        }
        if (!s.probeRendered && visible && level >= .999f && s.probe != null && s.probe.mode == ReflectionProbeMode.Realtime)
        {
            s.probe.RenderProbe();
            s.probeRendered = true;
        }
        SolveCloser(s.closer, false);
    }

    /// <summary>Tools: render every dressed stairwell's realtime probe now (edit-mode captures).</summary>
    public void RenderProbesForTools()
    {
        foreach (var s in shells)
            if (s.probe != null && s.probe.mode == ReflectionProbeMode.Realtime)
            {
                s.probe.RenderProbe();
                s.probeRendered = true;
            }
    }

    /// <summary>Tools: the dressed stairwells' roots and lights (budgets, the lamp trace).</summary>
    public void ShellsForTools(List<FrontRoomsStairwell> into, List<Light> lights)
    {
        foreach (var s in shells)
        {
            if (s.sw == null) continue;
            if (into != null) into.Add(s.sw);
            if (lights != null)
            {
                lights.AddRange(s.spots);
                if (s.spots.Count == 0 && s.mapLamp != null) lights.Add(s.mapLamp);
            }
        }
    }

    /// <summary>Tools: counts for the leak and duplicate checks.</summary>
    public void CountsForTools(Dictionary<string, int> into)
    {
        into["shells"] = shells.Count;
        into["shellsDressed"] = ShellsDressed;
        into["exitBuildsDressed"] = ExitBuildsDressed;
        into["heldPlates"] = held.Count;
        into["heldFixedPlates"] = heldFixed.Count;
        var pending = 0;
        foreach (var p in held) if (!p.Ready) pending++;
        foreach (var p in heldFixed) if (!p.Ready) pending++;
        into["pendingPlates"] = pending;
    }
}
