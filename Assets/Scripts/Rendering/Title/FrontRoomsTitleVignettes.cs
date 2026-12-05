using System;
using System.Reflection;
using UnityEngine;
using UnityEngine.Rendering;
using UnityEngine.Rendering.Universal;

/// <summary>
/// One family room of the title corridor (line game visual, title_stream Build, 2026-11-04; Red 11-04 09:13:40 in this line's
/// chat: "...我希望你在这个无限流房间的里增加上这些不同的房间作为最开始无限流房间的设计"). A vignette is built once, kept in the
/// stream's bank and moved into a sealed stream slot when the title programme gives that slot its family
/// (FrontRoomsRoomStream.TitleRooms). It is drawn at the stream's own module (11.5 m between wall centres, 12 m, 2.9 m; the
/// slot keeps its shell, its walnut pair at the far end and its door wall) and brings what makes the family: its dress, its
/// lamps (or the slot's L03 with its own odds), the finish the slot's walls, floor and ceiling take while it stands there, its
/// zone grade and its reflection zone. Nothing here ticks: the stream drives every lamp through its lamp logic (strike, rise,
/// flicker, dead), so the reveal, the lights-off behind a shut door and the 1.2 s fade at the start door work for every family.
/// Room space: x 0 on the corridor's axis, z 0 on the entrance door line, z 12 on the far door line, y 0 on the floor.
/// Every object name avoids floor, carpet, ceiling, wall, seal and partition (RoomStream.RefreshRoomMaterials).
/// </summary>
public sealed class FrontRoomsTitleVignette
{
    /// <summary>What the stream writes to a lamp's second renderer: nothing, the lens's own block (the pendant's lit ceiling
    /// patch, as the map writes it), or the Run! strip's red tube (its coating lit by the two white tubes, armed).</summary>
    public enum SecondDrive : byte { None, LensBlock, RedTube }

    public FrontRoomsRoomStream.TitleFamily family;
    public GameObject root;
    /// <summary>The vignette brings its own lamps (the slot's twelve L03 are hidden while it stands there).</summary>
    public bool ownLamps;
    /// <summary>Own lamps, but the slot's L03 stay up, dark and dead (the dark pool's overheads).</summary>
    public bool keepSlotFixtures;
    /// <summary>Own lamps in lamp-logic order; <see cref="shadowCount"/> of them cast soft shadows (row 4: the lamps over the
    /// furniture, as tight cones; Run!'s strips all, as its rig, and the four at its ends on the phone tier: V8).</summary>
    public Light[] lights = new Light[0];
    public float[] baseIntensity = new float[0];
    public Renderer[] lens = new Renderer[0];
    public Renderer[] second = new Renderer[0];
    public Renderer[] halo = new Renderer[0];
    public int shadowCount;
    public SecondDrive secondDrive;
    /// <summary>The lamp colour (the Lights) and the lens's emission at full level (lensColor * lensPeak, as the map drives it).</summary>
    public Color lampColor = new Color(1f, .96f, .88f);
    public Color lensColor = new Color(1f, .96f, .88f);
    public float lensPeak = FrontRoomsTrofferKit.LensPeak;
    /// <summary>RedTube: the coating's emission at the white tubes' full level (FrontRoomsRunRig's redTubeBounce, armed).</summary>
    public Color secondColor = new Color(.40f, .045f, .05f);
    /// <summary>The slot's L03 while the vignette rides them (no own lamps): colour above, intensity and range.</summary>
    public float slotIntensity = 5.2f, slotRange = 10f;
    /// <summary>Per-lamp odds of a dead or a failing ballast (the stream's LampOdds for this family).</summary>
    public float deadChance = .02f, unstableChance = .10f;
    /// <summary>The lamps strike from the entrance toward the far door, one cell at a time (Run!'s RESET re-strike).</summary>
    public bool chase;
    /// <summary>The slot shell's finish while the vignette stands in it; null keeps the Level 0 finish.</summary>
    public Material wall, floor, ceiling;
    /// <summary>The vignette lays its own floor (the pool's sunken floor): the slot's carpet box is put away.</summary>
    public bool hideShellFloor;
    /// <summary>The slot's two raised rails are put away (tile rooms, the Office with its own base at the floor, Low; a Level 0
    /// slot puts them away by itself with a programme: TitleRooms.ShowSlotShell).</summary>
    public bool hideBaseboards;
    /// <summary>FrontRoomsLook.ReflectionZone by name for the title camera in this room (a pool zone exists only with the pool look).</summary>
    public string reflectionZone = "Level0";
    /// <summary>The furniture that matters for shadows (room space, plan footprints 0.25-2.45 m tall): row 4 picks the lamps over
    /// it. A family riding the slot's L03 hands it to the stream (ApplyShadowRoles); one with lamps of its own used it at build.</summary>
    public Bounds[] occluders = new Bounds[0];
    /// <summary>Row 4's pick among the slot's twelve L03 for a family riding them (made once by the stream).</summary>
    public int[] slotShadowPicks;
    /// <summary>Components on only while the room can be seen (the pool's water and its mirror cost).</summary>
    public Behaviour[] seenOnly = new Behaviour[0];
    /// <summary>The lit pool's lamps held in the glaze (title_renovation): its box probe, captured once per attach by the stream
    /// (TitleRooms.TickTitlePools). Null for every other family, on the phone tier and where it could not be built.</summary>
    public FrontRoomsTitlePoolGlaze glaze;
    /// <summary>Per lamp, a second Light that goes with it (STREAM-POOL 2026-11-12: P1-A's bounce down from its lit ceiling patch,
    /// bound to its box as the map's rig and scene 4's DownFill bind it); null where none. The stream sets it to its lamp's state
    /// and level (TitleRooms.SyncVignetteFollower) and counts it in the light budget.</summary>
    public Light[] follow = new Light[0];
    public float[] followBase = new float[0];
    /// <summary>Per lamp, its lens's colour and peak where they differ from lensColor / lensPeak (the pool's niches beside its
    /// wall boxes); null: the vignette's for every lamp.</summary>
    public Color[] lensColors;
    public float[] lensPeaks;
    /// <summary>The wet niches among the lamps: FrontRoomsWaterSubmerged.RegisterNiche while the room's water is on.</summary>
    public Light[] niches = new Light[0];
    /// <summary>The plan rectangles of a room's water (room space: x across, y = z along; the pool's basins): where InTitleWater
    /// answers true. No player stands there: the pool's edge guards (FrontRoomsTitleVignettes.Pool.cs) fence them.</summary>
    public Rect[] keepOut = new Rect[0];
    /// <summary>The caustic nets' source radius for this room's lamps (m); 0: the stream's TitleCausticRadius.</summary>
    public float causticRadius;
    /// <summary>The stream sequence it stands in, -1 while it waits in the bank.</summary>
    public int inSequence = -1;
    public int Count => lights.Length;
}

/// <summary>
/// The builders of the title's family rooms (FrontRoomsTitleVignette), each a vignette of a family designed and landed elsewhere,
/// never a new design of it:
///   Office    O-C (Red 10-31 "办公室选择O-C"): twelve lensed-indirect pendants on the map's cell centres (x -3, 0, +3; z 1.5 + 3k,
///             the map's 0.3 m troffer offset), the Office finish, the Office kit's planned cubicle farm (four pods of four
///             stations round its 1.6 m chase lane on the axis, dark CRTs, W2 chairs; OfficeDress), outlets, the Office grade and cube,
///             and the game's Office base (title_renovation 11-05: the 0.10 m rubber cove at the floor, 6 mm proud, in Cove_Base, as
///             the map gives Office faces; the slot's raised rails put away).
///   Run       Run! B armed (R-B strips with the red tube, Red 11-04 06:22 "加，用更亮档"): a 2.84 m corridor on the axis (faces x +-1.42,
///             the map's width; Red 10-31: a corridor stays a corridor), 24 m long over two slots since stream_feedback (Red
///             2026-11-12 18:18:31: twice as long, for the depth a corridor with no width has to make up), FrontRoomsRunDress over
///             an 8-cell layout placed by the map's Corridor(8) rules (VCT and lane, lower tone, cove, bumper rails, sprinkler main,
///             tray, EMT, the fire gear by the entrance, the extinguisher cabinet at z 10.2, three locked side doors: ELECTRICAL
///             ROOM z 5 right, STAFF ONLY z 17 left, NOT AN EXIT z 20 right, the chair dolly and the janitor cart in the first two
///             pools), a strip every cell with its soffit halo, all eight shadowed (the two at each end on the phone tier:
///             V8, RunStripShadowedOnPhone), the two T-A units dark (z 3 right, the goal
///             end's z 18 right); the strips strike from the entrance toward the far door one cell at a time; no EXIT sign (C41).
///             The slot after it holds RunTail (no geometry: the stream's cover for the corridor's second half). run_port (2026-11-12,
///             PORT-AUDIT PA.5 item 1): the dress also takes scene 4's P20 back-of-house kits (FrontRoomsRunDress.TakesServices): the
///             24 x 12 in supply duct high on the right between the two units (square elbows into the right wall at both ends), its
///             strap hangers and fire damper angles; the Class II hose cabinet opposite the extinguisher cabinet (the right block wall
///             opens round its semi-recessed tub, BlockWithOpening); the time clock by the entrance on the left; the mop rack beside
///             NOT AN EXIT's casing on its hinge side.
///   Waiting   a B-floor night post (BS4; walls "这个版本可以" 10-22): the Post Room finish (eggshell, 6 in crash rail, VCT with its
///             dark border), two tandem rows facing across the lane (T-B slate), the magazine rack, the coat stand, the smoking
///             stand, the guard's counter with his jacket on the chair, a wall clock (its dark wall TV went with Red's 2026-11-12
///             18:19:31 "no small TV in the stream rooms": stream_feedback). WAITING-PORT (2026-11-13; FrontRoomsTitleVignettes.
///             Waiting.cs) gave it the station's own ceiling and lamps: its L03 on the station's cells in the station's set modes
///             (Steady beside the way in, Dim, the axis cell before the far door off), the gypsum bands over both doors, the
///             station trim's own profiles round all four sides, and the post as the station's counter faces its way in, with the
///             key board, the annunciator, the key cabinet, the sign-out sheet and the watchclock hook.
///   Pool      a pool-level room (bathroom_rooms D1, the pool look's PL_Chain as built in W/proj_unlock 11-04: floor -0.15, ankle
///             water -0.03 between dry sills, the slot's L03) until STREAM-POOL (2026-11-12) rebuilt it to image 1's standard
///             (FrontRoomsTitleVignettes.Pool.cs): a tiled causeway on the doors' axis between two real basins (1.07 m at the
///             entry steps to 1.52 m at the deep end) behind image 1's roll-out edge, end and side decks, the cove, the lane line
///             and its target, drains, inlets and blank depth inlays, the ring buoys either side of the far door, and image 2's
///             lamps as the zone lamps line built them (P1-A wall boxes with their bounces, P2-A wet niches), the slot's L03 put
///             away; the player is kept out of the basins. Its materials, grade, zone look and water come from the pool look
///             (soft references); without it, main's stand-ins. Kept from title_renovation (11-05, Red 13:1x
///             "我看了一下，这个瓷砖非常work，因此我需要你在无限流房间里利用这个瓷砖来做新无限流房间的纹理材质和水光。水色需要最深"):
///             the lamps held in the glaze (FrontRoomsTitlePoolGlaze, desktop), 游戏视觉's water light at Recommended while a
///             title pool water is on (TitleRooms), caustic nets from two of the room's lamps (the boxes' bounces); the deep basins
///             take image 1's water colour (absorbScale 4: over 1.07-1.52 m of water a deeper colour than the 11-05 ankle water's
///             12 over 0.12 m).
///   Low       a Low stock room (Red 10-31 "低矮区按推荐"): a 2.4 m soffit stepping up to the door head 1.2 m from each end wall,
///             no base (the game's Low rooms are Level 0 theme). Since LOW-PORT (2026-11-13; FrontRoomsTitleVignettes.Low.cs) a 1990
///             back-of-house stock room in scene 4's kits: three double-faced rows of steel shelving stocked with records cartons and
///             fanfold forms, a load on its pallet jack, a tall load, a platform truck and carton stacks by the entrance, P20's wire
///             cage in the far right corner (its padlocked door a locked door), the floor machine by the far door; ten Lo-C wraps
///             over its aisles, one at the map's Dim level.
///   DarkPool  the same pool room with every wall box dead (no light, a dark lens, no lit patch) and its six P2-A niches the
///             only light, wet niches of the water while it is on (their light comes up out of the basin); no probe (its cube
///             Refl_PoolDead holds the niches).
///   Computer  (title families, 2026-11-13; FrontRoomsTitleVignettes.Computer.cs) scene 4's SP3 computer room: the access floor,
///             two rows of 1989 system cabinets across a 6 m operator floor, the reel drives facing the crawl on the far wall, the
///             console and the band printer by the entrance, the halon power-off stations; Level 0's finish under the slot's L03.
///   Files     (FrontRoomsTitleVignettes.Files.cs) SP3's file mezzanine as its files floor: two banks of ten mobile carriages
///             either side of the axis, one aisle open in each, the laterals and the incoming cartons by the entrance, the open
///             files and the fiche reader by the far door; Level 0's finish under the slot's L03.
///   Training  (FrontRoomsTitleVignettes.Training.cs) SP3's training room flattened to the slot: ganged training tables either
///             side of a centre aisle facing the far wall's screen and board, the overhead, the lectern, the instructor's table;
///             its own L03 in a training room's layout (the row over the screen switched off); Level 0's finish.
///   Dock      (FrontRoomsTitleVignettes.Dock.cs) SP5's loading dock: a platform on the walk line, the truck well with the
///             leveler, bumpers and edge guard, the coiling door half up on the sodium-lit areaway, the stair down; Run! B's block
///             and soffit; its own strips, the dock light and two sodium heads (DockLampDeal).
/// Not built: the club (no locker or bench kits exist: it waits on the pool look's club dress), the stairwell (a 3 m safe zone),
/// the Tall and pool halls (5.4 m: RoomHeight is a const).
/// Shadows (技术美术调研 row 4, FrontRoomsRoomStream.FamilyShadows): each family casts only from the lamps over its furniture
/// (PickShadowLamps), as tight cones; Run! keeps its rig's strips. Every lamp gets URP's per-light data at creation with its
/// soft-shadow filter set explicitly: the map's FrontRoomsMapWorld.ShippedShadowFilter (row 16, option D: Low), so the filter
/// every lamp ships with lives in one place.
/// </summary>
public static partial class FrontRoomsTitleVignettes
{
    const float W = FrontRoomsRoomStream.RoomWidth, L = FrontRoomsRoomStream.RoomLength, H = FrontRoomsRoomStream.RoomHeight;
    /// <summary>The slot's side walls' inner faces (0.26 m walls on x +-5.75).</summary>
    public const float SideFace = 5.62f;
    /// <summary>The end walls' faces (the 0.04 m door walls on z 0 and z 12).</summary>
    public const float EndFace = .02f;
    /// <summary>Where the end walls' trims stop beside the doors, half width: the zone doors' frame kit's face edge (1.2628,
    /// Kit_DoorFrame_SteelPair_DA), since every door touching a family room wears it (research/double_doors/20_design.md A3.6);
    /// under FrontRoomsDoubleDoorKit.Today today's 1.27 (it counted the walnut kit's 19 mm lining twice: the trims stopped 20 mm
    /// short of the casing's 1.250 edge). Read when the bank is built.</summary>
    public static float DoorCasingHalf => FrontRoomsDoubleDoorKit.TrimStopHalf;
    /// <summary>The door's head casing top (the frame kit's 2.7228; today's 2.73 under Today).</summary>
    public static float DoorCasingTop => FrontRoomsDoubleDoorKit.TrimStopTop;
    /// <summary>The office furniture keeps this far from the door line's axis (the planner's keep-outs, OfficeDress): today's
    /// casing number, kept so the seeded layout (OfficeDressSeed) does not move.</summary>
    const float DoorKeepHalf = 1.27f;
    const float LampDrop = .06f;        // FrontRooms.Map.ModuleUnits.LampDrop
    const float CellOffsetZ = .3f;      // FrontRooms.Map.ModuleUnits.TrofferOffsetZ
    const float Cell = 3f;

    // ---------------------------------------------------------------------------------------------------------- entry points
    /// <summary>True when the family can be built in this project (its kits and finishes are present).</summary>
    public static bool Available(FrontRoomsRoomStream.TitleFamily family)
    {
        switch (family)
        {
            case FrontRoomsRoomStream.TitleFamily.Office: return FrontRoomsLampKit.Available(FrontRoomsLampKit.Family.Pendant);
            case FrontRoomsRoomStream.TitleFamily.Run:
            case FrontRoomsRoomStream.TitleFamily.RunTail: return FrontRoomsLampKit.Available(FrontRoomsLampKit.Family.Strip) && FrontRoomsSurfaces.TryGet("RunB_Floor") != null;
            case FrontRoomsRoomStream.TitleFamily.Waiting: return FrontRoomsSurfaces.TryGet("Station_Wall") != null && FrontRoomsKitLibrary.Has("Kit_TandemBeam3");
            case FrontRoomsRoomStream.TitleFamily.Low: return FrontRoomsLampKit.Available(FrontRoomsLampKit.Family.Wrap);
            case FrontRoomsRoomStream.TitleFamily.Pool:
            case FrontRoomsRoomStream.TitleFamily.DarkPool: return true;
            // Title families (2026-11-13): each room's own check of the kits and surfaces it needs (its file)
            case FrontRoomsRoomStream.TitleFamily.Computer: return ComputerAvailable;
            case FrontRoomsRoomStream.TitleFamily.Files: return FilesReady();
            case FrontRoomsRoomStream.TitleFamily.Training: return TrainingAvailable;
            case FrontRoomsRoomStream.TitleFamily.Dock: return DockAvailable();
            default: return false;
        }
    }

    /// <summary>Builds the family's vignette, inactive, under <paramref name="bank"/>. Null for Level 0 and for a family this
    /// project cannot build (Available).</summary>
    public static FrontRoomsTitleVignette Build(FrontRoomsRoomStream.TitleFamily family, Transform bank, int seed)
    {
        if (!Available(family)) return null;
        switch (family)
        {
            case FrontRoomsRoomStream.TitleFamily.Office: return Office(bank, seed);
            case FrontRoomsRoomStream.TitleFamily.Run: return Run(bank);
            case FrontRoomsRoomStream.TitleFamily.RunTail: return RunTail(bank);
            case FrontRoomsRoomStream.TitleFamily.Waiting: return Waiting(bank);
            case FrontRoomsRoomStream.TitleFamily.Pool: return Pool(bank, false);
            case FrontRoomsRoomStream.TitleFamily.DarkPool: return Pool(bank, true);
            case FrontRoomsRoomStream.TitleFamily.Low: return Low(bank);
            case FrontRoomsRoomStream.TitleFamily.Computer: return Computer(bank, seed);
            case FrontRoomsRoomStream.TitleFamily.Files: return Files(bank, seed);
            case FrontRoomsRoomStream.TitleFamily.Training: return Training(bank, seed);
            case FrontRoomsRoomStream.TitleFamily.Dock: return Dock(bank, seed);
            default: return null;
        }
    }

    static FrontRoomsTitleVignette Begin(FrontRoomsRoomStream.TitleFamily family, Transform bank, string label)
    {
        var go = new GameObject("Title room / " + label);
        go.SetActive(false);
        go.transform.SetParent(bank, false);
        return new FrontRoomsTitleVignette { family = family, root = go };
    }

    static bool Phone => FrontRoomsTrofferKit.PhoneTier;

    // ---------------------------------------------------------------------------------------------------------- Office (O-C)
    static FrontRoomsTitleVignette Office(Transform bank, int seed)
    {
        var v = Begin(FrontRoomsRoomStream.TitleFamily.Office, bank, "Office O-C");
        var t = v.root.transform;
        v.wall = FrontRoomsSurfaces.Room(RoomRule.Office, FrontRoomsSurfaces.Slot.Wall);
        v.floor = FrontRoomsSurfaces.Room(RoomRule.Office, FrontRoomsSurfaces.Slot.Floor);
        v.ceiling = FrontRoomsSurfaces.Room(RoomRule.Office, FrontRoomsSurfaces.Slot.Ceiling);
        v.ownLamps = true;
        v.secondDrive = FrontRoomsTitleVignette.SecondDrive.LensBlock;
        // The map's Office lamp (.90, .96, 1) at 6; O-C's lens as seen: the zone lens tint at PendantLensPeak (LampKit.LensDrive).
        v.lampColor = new Color(.90f, .96f, 1f);
        v.lensColor = Normalised(new Color(.90f, .96f, 1f));
        v.lensPeak = FrontRoomsLampKit.PendantLensPeak;
        v.deadChance = .03f;
        v.unstableChance = .06f;
        v.reflectionZone = "Office";
        // The game's Office base at the floor instead of the slot's raised rails (title_renovation).
        v.hideBaseboards = true;
        OfficeBase(t);
        // Twelve pendants on the map's cell centres, the centre column first; which of them cast is row 4's pick (below).
        var columns = new[] { 0f, -Cell, Cell };
        var count = columns.Length * 4;
        Alloc(v, count, true, false);
        var phone = Phone;
        for (var c = 0; c < columns.Length; c++)
        for (var r = 0; r < 4; r++)
        {
            var i = c * 4 + r;
            var frame = new GameObject("office pendant " + i).transform;
            frame.SetParent(t, false);
            frame.localPosition = new Vector3(columns[c], H, Cell * .5f + Cell * r + CellOffsetZ);
            MeshRenderer glow;
            v.lens[i] = FrontRoomsLampKit.Build(FrontRoomsLampKit.Family.Pendant, frame, Vector3.zero, Quaternion.identity, "office pendant lens " + i, phone, out glow);
            v.second[i] = glow;
            // "fluorescent light N": the sound line's fixture hum finds it by name (lensed-indirect T8 tubes); the stream keys
            // its own troffers by their lens names, so the name changes nothing else here.
            v.lights[i] = DownLight(frame, "fluorescent light " + i, LampDrop, 162f, 96f, v.lampColor, 6f, 10f, false);
            v.baseIntensity[i] = 6f;
        }
        // Outlets on the Office faces (the stream's planner, the Office class), then the bullpen: the Office kit's own planned
        // cubicle farm (FrontRoomsOfficeKit.Dress) with its chase lane on the corridor's axis (OfficeDress).
        var outlets = new GameObject("office outlets").transform;
        outlets.SetParent(t, false);
        FrontRoomsWallFixtures.InstallLocal(outlets, FrontRoomsRoomStream.StreamFaces(RoomRule.Office), seed,
            FrontRoomsWallFixtures.StreamClass(RoomRule.Office), v.wall);
        var dress = OfficeDress(t, OfficeDressSeed);
        // Dark CRTs (the O-C reference's monitors are dark; the T6 set is the title's only screen): the desk screens the kit
        // attaches go before they ever wake (the vignette is built inactive), so each monitor shows the kit's own dark face.
        var screens = dress.GetComponentsInChildren<FrontRoomsScreenVideo>(true);
        for (var i = 0; i < screens.Length; i++) DropComponent(screens[i]);
        // Row 4: the pendants over the pods and desks cast, tight; the rest light unshadowed at 162 deg.
        v.occluders = Occluders(t, dress);
        PickOwnShadows(v, 162f, 96f, 10f);
        Grade(t, "Office", new Vector3(0f, H * .5f, L * .5f), new Vector3(W - .3f, H, L - .3f), 1f);
        return v;
    }

    /// <summary>The Office dress's seed: the kit's planner with this seed fills the module with four pods round the chase lane
    /// and keeps its wall units on the end walls (chosen from seeds 0-399 by FrontRoomsTitleStreamSmoke.OfficeSeeds, 11-04).</summary>
    public const int OfficeDressSeed = 285;

    /// <summary>OFFICE-PORT (2026-11-12): the records' own seed in the title Office (FrontRoomsOfficeKit's records and screens,
    /// on with FrontRoomsOfficeKit.TitleRecords; the pods, wall units and every desk are OfficeDressSeed's, unmoved). Picked from
    /// 2,000 records seeds in the layout simulator for what the Tour's camera meets: open-shelf end-tab files on the east wall's
    /// near half and the west wall's far half (seen over the pods), a 2-drawer counter and the one open drawer between the copier
    /// and the far door, the stack of chairs in the far right corner, two freestanding screens on the far pods' near ends facing
    /// the camera across the cross aisle.</summary>
    public const int OfficeRecordsSeed = 607;

    /// <summary>The title Office's bullpen: the Office kit's planned cubicle farm (FrontRoomsOfficeKit.Dress, the map's own
    /// planner and pods) on the room's floor, its 1.6 m chase lane centred on the corridor's axis (the planner centres its pod
    /// grid, so the lane between the two pod columns falls on x 0; a 0.5 m keepClear strip holds it), clear approaches at both
    /// doors (the leaves swing 1.2 m into the room), no columns (the stream module has none); since OFFICE-PORT, with
    /// FrontRoomsOfficeKit.TitleRecords the records kits and screens where the walls and the pods' ends leave room
    /// (OfficeRecordsSeed). Public for the seed search.</summary>
    public static Transform OfficeDress(Transform room, int seed)
    {
        var dress = new GameObject("office dress").transform;
        dress.SetParent(room, false);
        var area = new Rect(-SideFace, .35f, SideFace * 2f, L - .7f);
        var keep = new[]
        {
            // The lane strip is 0.5 m: the planner reserves 0.25 m round it on its 0.25 m cells, so a wider strip takes the cell
            // under the pods' inner edge (x +-0.80) and every pod is refused (seed search, 11-04: 1 m strips gave 2 pods at best).
            new Rect(-.25f, .35f, .5f, L - .7f),
            new Rect(-DoorKeepHalf - .03f, .35f, (DoorKeepHalf + .03f) * 2f, 1.2f),
            new Rect(-DoorKeepHalf - .03f, L - .35f - 1.2f, (DoorKeepHalf + .03f) * 2f, 1.2f),
        };
        FrontRoomsOfficeKit.Dress(dress, area, H, seed, keep, new Rect[0], FrontRoomsOfficeKit.TitleRecords, OfficeRecordsSeed);
        return dress;
    }

    /// <summary>The game's Office base (the transition kit's rubber cove: FrontRooms.Map.ModuleUnits.CoveHeight 0.10, CoveProud
    /// 0.006; MapWorld.AddWallFaces gives it to Office faces only), in Cove_Base, whose surface detail is laid out for a base at
    /// the floor.</summary>
    public const float OfficeBaseHeight = .10f, OfficeBaseProud = .006f;

    /// <summary>The Office base on the module's faces (title_renovation): both long walls end face to end face, and both end walls
    /// from the door casing to the long walls' base; no collider, no shadow.</summary>
    static void OfficeBase(Transform room)
    {
        var cove = FrontRoomsSurfaces.CoveBase;
        if (cove == null) return;
        var zLen = L - 2f * EndFace;
        for (var s = -1; s <= 1; s += 2)
            Slab(room, s < 0 ? "office cove base left" : "office cove base right", new Vector3(s * (SideFace - OfficeBaseProud * .5f), OfficeBaseHeight * .5f, L * .5f),
                new Vector3(OfficeBaseProud, OfficeBaseHeight, zLen), cove, false, ShadowCastingMode.Off);
        var span = SideFace - OfficeBaseProud - DoorCasingHalf;
        for (var e = 0; e < 2; e++)
        {
            var z = e == 0 ? EndFace + OfficeBaseProud * .5f : L - EndFace - OfficeBaseProud * .5f;
            for (var s = -1; s <= 1; s += 2)
                Slab(room, "office cove base end " + e + (s < 0 ? " left" : " right"), new Vector3(s * (DoorCasingHalf + span * .5f), OfficeBaseHeight * .5f, z),
                    new Vector3(span, OfficeBaseHeight, OfficeBaseProud), cove, false, ShadowCastingMode.Off);
        }
    }

    // ---------------------------------------------------------------------------------------------------------- Run! B, armed
    /// <summary>The corridor's half width (the map's Run! corridor: faces at x +-1.42, clear 2.84 m).</summary>
    public const float RunHalf = 1.42f;

    /// <summary>stream_feedback: the Run! room's length, two slots (Red 2026-11-12 18:18:31 item 3), and its cells (3 m, the map's).</summary>
    public const float RunLength = 2f * L;
    public const int RunCells = 8;

    /// <summary>V8 (Lighting B, 2026-12-04 18:10, T/briefs/visual.md; Red 2026-12-04 21:22 in 游戏视觉's chat, "全部按推荐"): on the
    /// phone tier (iPhone, iPad, WebGL) half the strips cast, 8 -> 4, so the start-room view after the title's handoff keeps
    /// URP's additional-light shadow slices at full size (the handheld 4096 atlas holds 16 slices at the 1024 tier; past 16 URP
    /// halves every slice to 512). The desktop keeps all eight. Which four keep their shadow: the two at each end, k 0 and 1 by
    /// the entrance, 6 and 7 by the far door. The title strips are not behind the Run rooms' box gate (_FR_RunGateB is the map
    /// rig's), so an open (unshadowed) strip lights through every wall within its range, and the end strips stand 1.78 m (k 0)
    /// and 1.18 m (k 7) from the 4 cm door walls of the room before the corridor and of the start room past its far door (k 1
    /// and 6: 4.78 and 4.18 m). Open at 10 m, k 0 would put 33 % and k 7 45 % of a corridor pool's level on those rooms' floors,
    /// and no range short enough to stop them at those walls keeps their pools (the floor is 2.81 m below them; k 1 at 4.78 m
    /// already loses 21 % of its own pool). Every second strip leaves k 0 or k 7 open, so the open four are the middle ones.</summary>
    static bool RunStripShadowedOnPhone(int k) => k < 2 || k >= RunCells - 2;

    /// <summary>V8: an open strip's range on the phone tier. After the handoff the map stands beside the stream rooms: its
    /// start-area walls run on x +-7.5 (faces at 7.42) the whole length of the start area (FrontRoomsMapWorld.SetStartArea,
    /// FrontRooms3DGame.StartRunInPlace), and the tail's far door wall faces k 5 at 7.18 m. At 7.1 m an open strip's light ends
    /// 8 cm short of that door wall and 32 cm short of the map's walls: it reaches no room but its own (at 10 m the middle four
    /// put 0.25 % of a pool's level on the floor of the room before, 0.63 % on the start room's and 0.40 % in the map beside).</summary>
    const float RunOpenStripRange = 7.1f;

    /// <summary>V8: the open strips' intensity (5.5 x 1.08 = 5.94), so the corridor keeps its level with the shorter range (URP
    /// 17.6's punctual model, against today): the floor within -9.0 % (at the wall foot midway between k 3 and k 4) and +0 %,
    /// its mean -3.9 %, every pool centre within -4 %; the walls within -8.0 % and +7.7 %. Without it the floor would drop 15.6 %.</summary>
    const float RunOpenStripGain = 1.08f;

    static FrontRoomsTitleVignette Run(Transform bank)
    {
        var v = Begin(FrontRoomsRoomStream.TitleFamily.Run, bank, "Run B armed");
        var t = v.root.transform;
        v.ownLamps = true;
        v.secondDrive = FrontRoomsTitleVignette.SecondDrive.RedTube;
        // The rig's armed strips: wrapColor (.90, .95, 1) at wrapIntensity 5.5, range 10, outer 172 / inner 124; the bare tubes'
        // lens at stripLensEmission (.90, .95, 1) x 2.6; the red tube's coating at redTubeBounce x their level.
        v.lampColor = new Color(.90f, .95f, 1f);
        v.lensColor = new Color(.90f, .95f, 1f);
        v.lensPeak = 2.6f;
        v.secondColor = new Color(.40f, .045f, .05f);
        v.deadChance = 0f;
        v.unstableChance = 0f;
        v.chase = true;
        v.reflectionZone = "Level0";
        // The end walls inside the corridor are the stream's door reveals (beside the walnut casing, 0.15 m a side, and the
        // 0.17 m over its head): they wear the upper tone while the vignette stands in the slot (RefreshRoomMaterials); the far
        // end's are the tail slot's (RunTail wears the same upper tone).
        v.wall = FrontRoomsSurfaces.TryGet("RunB_BlockUpper");
        // The corridor's structure: two block walls on the axis's sides (colliders, both faces) over both slots, the end walls are
        // the stream's (the head's entrance, the tail's far door); the door line between the slots is the seam (no wall).
        var block = FrontRoomsSurfaces.TryGet("RunB_BlockUpper") ?? FrontRoomsSurfaces.Room(RoomRule.Run, FrontRoomsSurfaces.Slot.Wall);
        const float len = RunLength;
        var sideZ0 = EndFace;
        var sideZ1 = len - EndFace;
        // The dress over an 8-cell layout: the map's rules for the finishes, the fire gear and the services, skinned on the
        // corridor's faces (2 mm, 5 mm clear of the stream's door reveals), the VCT 1 mm over the slots' floor. The doors, cabinet,
        // units and obstacles stand where RunRigLayout.Corridor(8) puts them on the map ("every position from the cell count by
        // the rules, never by scaling"), the ends being the stream's door walls instead of the map's arch and goal door.
        var l = new RunRigLayout
        {
            name = "TitleRun8",
            halfWidth = RunHalf, length = len, height = H,
            skinShell = true, buildShell = false,
            floorX0 = -RunHalf, floorX1 = RunHalf, floorZ0 = 0f, floorZ1 = len,
            laneHalf = .45f, accentRowsX = new[] { -.6f, .6f },
            // The services ride 0.18 / 0.06 m higher than the map's (main 2.62, tray 2.70): over the walnut pair's head casing
            // (2.73 m), where the map's corridor has its 2.2 m arch.
            mainX = .55f, mainY = 2.80f, trayX = -.60f, trayY = 2.76f, emtWallX = -RunHalf, runZ0 = EndFace, runZ1 = len - EndFace,
            goalPoint = new Vector3(0f, 1.05f, len), goalHalf = FrontRoomsDoubleDoorKit.Width * .5f, goalTop = FrontRoomsDoubleDoorKit.HeadBottom,
            // run_port: the entrance is the stream's door pair too (not the map's 1.4 m arch): the duct's rule reads both openings.
            archHalf = FrontRoomsDoubleDoorKit.Width * .5f, archTop = FrontRoomsDoubleDoorKit.HeadBottom,
        };
        const float faceInset = .005f;
        const float a0 = EndFace + faceInset;
        // Corridor(8): ELECTRICAL ROOM 2 m into cell 1 on the right, STAFF ONLY 2 m into cell 5 on the left (it stands a cell or
        // more short of NOT AN EXIT), NOT AN EXIT 2 m into the cell two before the goal on the right; one cabinet at z 10.2 on the
        // left (the next would be 31.2: past the goal); the T-A units on the odd lines from the entrance (z 3) and the goal unit
        // two cells before the goal wall (z 18), both on the right (the remote heads between them come with the trip, which the
        // title never plays); an obstacle in each pool but the goal's, between the units, on alternate walls from the right.
        const float cell = Cell;
        var doorElectrical = cell * 1 + 2f;
        var doorStaff = cell * 5 + 2f;
        var doorStencil = cell * (RunCells - 2) + 2f;
        const float cabinetZ = 10.2f;
        var sideDoors = new System.Collections.Generic.List<RunSideDoor> { new RunSideDoor { z = doorElectrical, side = 1f, face = "electrical" } };
        if (doorStaff <= doorStencil - cell) sideDoors.Add(new RunSideDoor { z = doorStaff, side = -1f, face = "staff" });
        sideDoors.Add(new RunSideDoor { z = doorStencil, side = 1f, face = "stencil" });
        var leftGaps = new System.Collections.Generic.List<Vector2> { new Vector2(cabinetZ - .16f - a0, cabinetZ + .16f - a0) };
        var rightGaps = new System.Collections.Generic.List<Vector2>();
        for (var i = 0; i < sideDoors.Count; i++)
        {
            var d = sideDoors[i];
            (d.side > 0f ? rightGaps : leftGaps).Add(new Vector2(d.z - FrontRoomsRunDress.SideDoorHalfGap - a0, d.z + FrontRoomsRunDress.SideDoorHalfGap - a0));
        }
        leftGaps.Sort((p, q) => p.x.CompareTo(q.x));
        rightGaps.Sort((p, q) => p.x.CompareTo(q.x));
        var left = new RunWallFace { start = new Vector3(-RunHalf, 0f, a0), along = Vector3.forward, length = len - 2f * a0, normal = Vector3.right, gaps = leftGaps.ToArray() };
        var right = new RunWallFace { start = new Vector3(RunHalf, 0f, a0), along = Vector3.forward, length = len - 2f * a0, normal = Vector3.left, gaps = rightGaps.ToArray() };
        // Only the long faces: an end face would grow an arch reveal through the walnut frame (RunDress.Reveal); the end walls'
        // upper tone is the reveals' (above), their lower tone and cove the four strips below.
        l.walls = new[] { left, right };
        l.sideDoors = sideDoors.ToArray();
        l.wallItems = new[]
        {
            new RunWallItem { kit = "Kit_PullStation", point = new Vector3(RunHalf, 1.2f - .09f, 1f), normal = Vector3.left },
            new RunWallItem { kit = "Kit_FireBell", point = new Vector3(RunHalf, 2.3f, 1f), normal = Vector3.left },
            new RunWallItem { kit = "Kit_ExtinguisherCabinet", point = new Vector3(-RunHalf, 1.1f - .305f, cabinetZ), normal = Vector3.right },
            new RunWallItem { kit = "Kit_AlarmZoneCard", point = new Vector3(-RunHalf, 1.55f, .9f), normal = Vector3.right },
        };
        // The obstacles in a pool of light each (darkness is never cover): the map's pool kits relative to their pool's centre, on
        // their own wall's side (RunRigLayout's PoolObstacles), pools between the units at z 3, 9 and 18.
        l.obstacles = new[]
        {
            new RunObstacle { kit = "Kit_ChairDolly8", position = new Vector3(1.0f, 0f, 6f + .4f), yaw = 90f },
            new RunObstacle { kit = "Kit_JanitorCart", position = new Vector3(-.63f, 0f, 13.5f), yaw = 90f },
        };
        // run_port: the T-A units in the layout (the dress keeps the duct clear of them), placed below from it.
        l.units = new[] { new RunUnitDef { z = cell * 1, side = 1f }, new RunUnitDef { z = cell * (RunCells - 2), side = 1f } };
        // The block walls. run_port: the hose cabinet is semi-recessed (its tub 0.12 into the block, FrontRoomsRunDress.HoseCabinetAt:
        // opposite the extinguisher cabinet): the block wall on its side opens round its rough opening (the dress's finishes do too),
        // its collider whole.
        var hoseZ = 0f;
        var hoseSide = 0f;
        var hoseOn = FrontRoomsKitLibrary.Has(FrontRoomsRunDress.HoseCabinetKit) && FrontRoomsRunDress.HoseCabinetAt(l, out hoseZ, out hoseSide);
        for (var s = -1; s <= 1; s += 2)
        {
            var blockName = s < 0 ? "run b corridor block left" : "run b corridor block right";
            if (hoseOn && (s > 0) == (hoseSide > 0f))
                BlockWithOpening(t, blockName, s * (RunHalf + .08f), sideZ0, sideZ1, hoseZ - FrontRoomsRunDress.HoseOpeningHalf, hoseZ + FrontRoomsRunDress.HoseOpeningHalf,
                    FrontRoomsRunDress.HoseOpeningBottom, FrontRoomsRunDress.HoseOpeningTop, block);
            else
                Slab(t, blockName, new Vector3(s * (RunHalf + .08f), H * .5f, (sideZ0 + sideZ1) * .5f), new Vector3(.16f, H, sideZ1 - sideZ0), block, true, ShadowCastingMode.On);
        }
        FrontRoomsRunDress.Build(t, l, true);
        var lower = FrontRoomsSurfaces.TryGet("RunB_BlockLower");
        var cove = FrontRoomsSurfaces.TryGet("RunB_Cove");
        var strip = RunHalf - DoorCasingHalf;
        for (var e = 0; e < 2; e++)
        for (var s = -1; s <= 1; s += 2)
        {
            var z = e == 0 ? EndFace + .006f : len - EndFace - .006f;
            var x = s * (DoorCasingHalf + strip * .5f);
            if (lower != null) Slab(t, "run b end lower tone " + e + (s < 0 ? " left" : " right"), new Vector3(x, .6f, z), new Vector3(strip, 1.2f, .002f), lower, false, ShadowCastingMode.Off);
            if (cove != null) Slab(t, "run b end cove " + e + (s < 0 ? " left" : " right"), new Vector3(x, .051f, z + (e == 0 ? .0015f : -.0015f)), new Vector3(strip, .102f, .003f), cove, false, ShadowCastingMode.Off);
        }
        // The T-A units, dark while armed (their heads come with the trip, which the title never plays): by the entrance and the
        // goal end's, Corridor(8)'s units 0 and 2 (z 3 and z 18, both on the right).
        for (var u = 0; u < l.units.Length; u++)
            WallKit(t, "Kit_EmergencyTwinHead", new Vector3(l.units[u].side * RunHalf, 2.45f - .1f, l.units[u].z), l.units[u].side > 0f ? Vector3.left : Vector3.right,
                u == 0 ? "run b twin head unit" : "run b twin head unit goal");
        // A strip every cell (z 1.8 + 3k), its channel on the soffit, its long axis along the corridor; each Light shadowed (F7).
        // V8: on the phone tier only the two at each end cast (RunStripShadowedOnPhone); the middle four are open, at a range
        // that ends short of every wall round other rooms (RunOpenStripRange) and an intensity that keeps the floor's level
        // (RunOpenStripGain). The desktop builds every strip as before (cast, 5.5, 10 m).
        var count = RunCells;
        Alloc(v, count, true, true);
        var phone = Phone || FrontRoomsRunRig.WebGLTier;
        var haloMaterial = FrontRoomsRunRig.CreateHaloMaterial(new Color(.45f, .47f, .50f));
        v.shadowCount = 0;
        for (var k = 0; k < count; k++)
        {
            var frame = new GameObject("run b strip " + k).transform;
            frame.SetParent(t, false);
            frame.localPosition = new Vector3(0f, H, 1.8f + Cell * k);
            MeshRenderer red;
            v.lens[k] = FrontRoomsLampKit.Build(FrontRoomsLampKit.Family.Strip, frame, Vector3.zero, Quaternion.identity, "run b strip tubes " + k, phone, out red);
            v.second[k] = red;
            var cast = !phone || RunStripShadowedOnPhone(k);
            var intensity = cast ? 5.5f : 5.5f * RunOpenStripGain;
            v.lights[k] = DownLight(frame, "run b wrap light " + k, .092f, 172f, 124f, v.lampColor, intensity, cast ? 10f : RunOpenStripRange, cast);
            v.baseIntensity[k] = intensity;
            if (cast) v.shadowCount++;
            v.halo[k] = FrontRoomsRunRig.BuildHalo(frame, new Vector3(0f, -.003f, 0f), haloMaterial);
        }
        Grade(t, "Run_B", new Vector3(0f, H * .5f, len * .5f), new Vector3(RunHalf * 2f + .16f, H, len - .3f), 1f);
        return v;
    }

    /// <summary>stream_feedback: the Run! room's second slot. No geometry and no lamps of its own: the head's 24 m vignette covers
    /// it; standing in its slot it puts the slot's twelve L03 and rails away and gives its walls (the far door's reveals) the
    /// Run's upper tone.</summary>
    static FrontRoomsTitleVignette RunTail(Transform bank)
    {
        var v = Begin(FrontRoomsRoomStream.TitleFamily.RunTail, bank, "Run B tail (cover)");
        v.ownLamps = true;
        v.hideBaseboards = true;
        v.wall = FrontRoomsSurfaces.TryGet("RunB_BlockUpper");
        v.reflectionZone = "Level0";
        v.lampColor = new Color(.90f, .95f, 1f);
        v.lensColor = new Color(.90f, .95f, 1f);
        v.deadChance = 0f;
        v.unstableChance = 0f;
        return v;
    }

    /// <summary>run_port: a corridor block wall (centre x, z0 - z1 long, the room's height, 0.16 m thick) with a rough opening oz0 - oz1 by
    /// oy0 - oy1 through it (the hose cabinet's: its tub is semi-recessed): four render pieces round the opening, casting as the whole wall
    /// did, and one collider for the whole wall, so the walk is as before (the cabinet's trim and door cover the opening). The dress's skin
    /// hides the block's inner face, so the pieces' own metre UVs never show.</summary>
    static void BlockWithOpening(Transform t, string name, float x, float z0, float z1, float oz0, float oz1, float oy0, float oy1, Material block)
    {
        Slab(t, name + " before the opening", new Vector3(x, H * .5f, (z0 + oz0) * .5f), new Vector3(.16f, H, oz0 - z0), block, false, ShadowCastingMode.On);
        Slab(t, name + " past the opening", new Vector3(x, H * .5f, (oz1 + z1) * .5f), new Vector3(.16f, H, z1 - oz1), block, false, ShadowCastingMode.On);
        Slab(t, name + " under the opening", new Vector3(x, oy0 * .5f, (oz0 + oz1) * .5f), new Vector3(.16f, oy0, oz1 - oz0), block, false, ShadowCastingMode.On);
        Slab(t, name + " over the opening", new Vector3(x, (oy1 + H) * .5f, (oz0 + oz1) * .5f), new Vector3(.16f, H - oy1, oz1 - oz0), block, false, ShadowCastingMode.On);
        var c = new GameObject(name + " collider");
        c.transform.SetParent(t, false);
        c.transform.localPosition = new Vector3(x, H * .5f, (z0 + z1) * .5f);
        c.AddComponent<BoxCollider>().size = new Vector3(.16f, H, z1 - z0);
    }

    // ---------------------------------------------------------------------------------------------------------- the waiting room
    // The night post (Waiting) is built in FrontRoomsTitleVignettes.Waiting.cs (WAITING-PORT, 2026-11-13). WallTv below is the
    // station set this room hung until stream_feedback (Red 2026-11-12 18:19:31: no small TV in the stream rooms); nothing calls it.

    /// <summary>The station's wall TV (Kit_TVWallBracket + Kit_CRTTV_Station on its set_mount, 20 deg down), dark.</summary>
    static void WallTv(Transform parent, Vector3 wallPoint, Vector3 normal)
    {
        var bracketInfo = FrontRoomsKitLibrary.GetInfo("Kit_TVWallBracket");
        var setInfo = FrontRoomsKitLibrary.GetInfo("Kit_CRTTV_Station");
        if (bracketInfo == null || setInfo == null || !bracketInfo.TryAnchor("set_mount", out var mount)) return;
        var holder = new GameObject("post wall tv").transform;
        holder.SetParent(parent, false);
        holder.localPosition = wallPoint + normal * .001f;
        holder.localRotation = Quaternion.LookRotation(normal, Vector3.up);
        FrontRoomsKitLibrary.Spawn("Kit_TVWallBracket", holder, Vector3.zero, 0f, null, false, "post tv bracket", false);
        var pitch = Quaternion.Euler(20f, 0f, 0f);
        FrontRoomsKitLibrary.Spawn("Kit_CRTTV_Station", holder, mount - pitch * new Vector3(0f, setInfo.Min.y, setInfo.Min.z), pitch, null, false, "post tv set", false);
    }

    // ---------------------------------------------------------------------------------------------------------- the pool level
    // The pool rooms (Pool, DarkPool): FrontRoomsTitleVignettes.Pool.cs (STREAM-POOL, 2026-11-12).

    // ---------------------------------------------------------------------------------------------------------- the Low stock room
    /// <summary>The Low soffit (the map's Low class) and how far it stays off each end wall (under it the door head would show).</summary>
    public const float LowSoffit = 2.4f, LowStep = 1.2f;
    // The Low stock room's builder: FrontRoomsTitleVignettes.Low.cs (LOW-PORT, 2026-11-13: scene 4's back-of-house kits).

    // ---------------------------------------------------------------------------------------------------------- helpers
    static void Alloc(FrontRoomsTitleVignette v, int n, bool second, bool halo)
    {
        v.lights = new Light[n];
        v.baseIntensity = new float[n];
        v.lens = new Renderer[n];
        v.second = second ? new Renderer[n] : new Renderer[0];
        v.halo = halo ? new Renderer[n] : new Renderer[0];
    }

    static Color Normalised(Color c)
    {
        var m = Mathf.Max(1e-4f, c.maxColorComponent);
        return new Color(c.r / m, c.g / m, c.b / m, 1f);
    }

    /// <summary>A downward spot under a lamp (the map's and the stream's: shadows soft on the casters).</summary>
    static Light DownLight(Transform frame, string name, float drop, float outer, float inner, Color color, float intensity, float range, bool shadows)
    {
        var go = new GameObject(name);
        go.transform.SetParent(frame, false);
        go.transform.localPosition = new Vector3(0f, -drop, 0f);
        go.transform.localRotation = Quaternion.Euler(90f, 0f, 0f);
        var light = go.AddComponent<Light>();
        light.type = LightType.Spot;
        light.spotAngle = outer;
        light.innerSpotAngle = inner;
        light.color = color;
        light.range = range;
        light.intensity = intensity;
        light.shadows = shadows ? LightShadows.Soft : LightShadows.None;
        light.shadowStrength = 1f;   // a wall stops it (at .92 8 % passed: Lighting's V2 / W4, 20_light_leaks.md 4.3)
        light.shadowNearPlane = .1f;
        FrontRoomsMapWorld.ShippedShadowFilter(light);
        return light;
    }

    // The soft-shadow filter of every vignette lamp (技术美术调研 row 16, option D; Red 2026-11-04 14:14 in that chat, "按推荐"):
    // FrontRoomsMapWorld.ShippedShadowFilter at creation (DownLight, the pool niches), the map's one place for it: URP's per-light
    // data with Low set, biases left on the pipeline's settings, so the Editor, the clones and every player draw what ships.

    // ---------------------------------------------------------------------------------------------------------- row 4 shadows
    /// <summary>How far round the point under a lamp its furniture counts (metres, plan).</summary>
    const float ShadowReach = 2.2f;
    /// <summary>Plan area (m2, weighted by height) under a lamp below which it is not worth a shadow map.</summary>
    const float MinShadowScore = .2f;

    /// <summary>The furniture under <paramref name="from"/> as room-space plan boxes: shadow-casting LOD0 meshes 0.25-2.45 m tall
    /// and smaller than 6 m across (no shell piece, no lamp, no rail or border strip). From the meshes, not Renderer.bounds: the
    /// vignette is built inactive, where a renderer's bounds are empty.</summary>
    static Bounds[] Occluders(Transform roomRoot, Transform from)
    {
        var list = new System.Collections.Generic.List<Bounds>(64);
        var filters = from.GetComponentsInChildren<MeshFilter>(true);
        var origin = roomRoot.position;
        for (var i = 0; i < filters.Length; i++)
        {
            var f = filters[i];
            var mesh = f != null ? f.sharedMesh : null;
            var r = f != null ? f.GetComponent<MeshRenderer>() : null;
            if (mesh == null || r == null || r.shadowCastingMode == ShadowCastingMode.Off) continue;
            var n = f.gameObject.name;
            if (n.IndexOf("_LOD", StringComparison.Ordinal) >= 0 && n.IndexOf("_LOD0", StringComparison.Ordinal) < 0) continue;
            var m = f.transform.localToWorldMatrix;
            var lb = mesh.bounds;
            var b = new Bounds(m.MultiplyPoint3x4(lb.center), Vector3.zero);
            for (var c = 0; c < 8; c++)
                b.Encapsulate(m.MultiplyPoint3x4(lb.center + Vector3.Scale(lb.extents, new Vector3((c & 1) == 0 ? -1f : 1f, (c & 2) == 0 ? -1f : 1f, (c & 4) == 0 ? -1f : 1f))));
            if (b.size.y < .25f || b.max.y - origin.y > 2.45f || b.size.x > 6f || b.size.z > 6f) continue;
            list.Add(new Bounds(b.center - origin, b.size));
        }
        return list.ToArray();
    }

    /// <summary>Row 4: the lamps (room-space points) over the furniture that matters, best first, at most <paramref name="max"/>.
    /// A lamp's score is the plan area of furniture within ShadowReach of the point under it, weighted by height (a desk
    /// counts more than a bin); lamps under MinShadowScore are left out.</summary>
    public static int[] PickShadowLamps(Vector3[] lamps, Bounds[] occluders, int max)
    {
        if (lamps == null || occluders == null || max <= 0) return new int[0];
        var score = new float[lamps.Length];
        for (var i = 0; i < lamps.Length; i++)
        {
            if (lamps[i].y < 0f) { score[i] = -1f; continue; }
            float x0 = lamps[i].x - ShadowReach, x1 = lamps[i].x + ShadowReach, z0 = lamps[i].z - ShadowReach, z1 = lamps[i].z + ShadowReach;
            for (var k = 0; k < occluders.Length; k++)
            {
                var b = occluders[k];
                var dx = Mathf.Min(b.max.x, x1) - Mathf.Max(b.min.x, x0);
                var dz = Mathf.Min(b.max.z, z1) - Mathf.Max(b.min.z, z0);
                if (dx <= 0f || dz <= 0f) continue;
                score[i] += dx * dz * Mathf.Clamp01(b.size.y / 1.2f);
            }
        }
        var picks = new System.Collections.Generic.List<int>(max);
        while (picks.Count < max)
        {
            var best = -1;
            for (var i = 0; i < score.Length; i++)
                if (score[i] >= MinShadowScore && !picks.Contains(i) && (best < 0 || score[i] > score[best])) best = i;
            if (best < 0) break;
            picks.Add(best);
        }
        return picks.ToArray();
    }

    /// <summary>A lamp's row-4 role: shadowed as a tight cone, or unshadowed at the family's wide cone and range.</summary>
    public static void SetShadowRole(Light light, bool tight, float wideOuter, float wideInner, float wideRange)
    {
        if (light == null) return;
        light.shadows = tight ? LightShadows.Soft : LightShadows.None;
        light.spotAngle = tight ? FrontRoomsRoomStream.TightShadowCone : wideOuter;
        light.innerSpotAngle = tight ? FrontRoomsRoomStream.TightShadowInner : wideInner;
        light.range = tight ? FrontRoomsRoomStream.TightShadowRange : wideRange;
    }

    /// <summary>Row 4 for a family's own lamps: pick over its occluders, set every lamp's role, count the shadowed.</summary>
    static void PickOwnShadows(FrontRoomsTitleVignette v, float wideOuter, float wideInner, float wideRange)
    {
        var at = new Vector3[v.lights.Length];
        for (var i = 0; i < at.Length; i++)
            at[i] = v.lights[i] != null ? v.lights[i].transform.position - v.root.transform.position : new Vector3(0f, -100f, 0f);
        var picks = FrontRoomsRoomStream.FamilyShadows ? PickShadowLamps(at, v.occluders, FrontRoomsRoomStream.FamilyShadowLamps) : new[] { 0, 1, 2, 3 };
        v.shadowCount = 0;
        for (var i = 0; i < v.lights.Length; i++)
        {
            var tight = Array.IndexOf(picks, i) >= 0;
            if (FrontRoomsRoomStream.FamilyShadows) SetShadowRole(v.lights[i], tight, wideOuter, wideInner, wideRange);
            else if (v.lights[i] != null) v.lights[i].shadows = tight ? LightShadows.Soft : LightShadows.None;
            if (tight) v.shadowCount++;
        }
    }

    static GameObject Slab(Transform parent, string name, Vector3 centre, Vector3 size, Material material, bool collider, ShadowCastingMode shadows)
    {
        var go = new GameObject(name);
        go.transform.SetParent(parent, false);
        go.transform.localPosition = centre;
        go.AddComponent<MeshFilter>().sharedMesh = FrontRoomsFilmMesh.GetPlanarBox(size);
        var r = go.AddComponent<MeshRenderer>();
        r.sharedMaterial = material;
        r.shadowCastingMode = shadows;
        if (collider) go.AddComponent<BoxCollider>().size = size;
        return go;
    }

    /// <summary>Removes a component of the inactive vignette at once: a deferred Destroy would let it wake first when the
    /// vignette is attached in the same frame (Initialize), and a desk screen would leave its picture quad behind with its
    /// material gone (magenta, 11-04 captures/office_farm).</summary>
    static void DropComponent(Component c)
    {
        if (c != null) UnityEngine.Object.DestroyImmediate(c);
    }

    static GameObject FloorKit(Transform parent, string kit, Vector3 position, float yaw, string label)
    {
        return FrontRoomsKitLibrary.Spawn(kit, parent, position, yaw, null, true, label, false);
    }

    /// <summary>A wall-mounted kit: its back (local z 0) on the wall point, its front along the wall's inward normal.</summary>
    static GameObject WallKit(Transform parent, string kit, Vector3 wallPoint, Vector3 normal, string label)
    {
        return FrontRoomsKitLibrary.Spawn(kit, parent, wallPoint + normal * .001f, Quaternion.LookRotation(normal, Vector3.up), null, false, label, false);
    }

    /// <summary>A floor kit with its back to a long wall (side -1 left, +1 right) at z, its front toward the lane.</summary>
    static GameObject WallFloorKit(Transform parent, string kit, float side, float z, string label)
    {
        var info = FrontRoomsKitLibrary.GetInfo(kit);
        var back = info != null ? -info.Min.z : .25f;
        var x = side * (SideFace - back - .01f);
        return FloorKit(parent, kit, new Vector3(x, 0f, z), side < 0f ? 90f : 270f, label);
    }

    /// <summary>A zone's grade (Resources/Rendering/FrontRoomsPost_&lt;zone&gt;) over the room, blending in at its doors. Null, and
    /// nothing built, when the project has no such profile (a pool zone in a project without the pool look).</summary>
    static void Grade(Transform parent, string zone, Vector3 centre, Vector3 size, float blend)
    {
        FrontRoomsPostStack.EnsureZoneVolume(parent, zone, new Bounds(centre, size), blend);
    }

    // ---------------------------------------------------------------------------------------------------------- the pool look, soft
    // The pool look (the game visual line's pool look run) landed in main on 2026-11-04 (pool_zone_look, pool_tile, pool_water).
    // Everything it brings is still reached by name, so this file compiles and runs if that code moves or is absent: its tile
    // (Resources/Surfaces/Pool/Prop_PoolTile_<kind>[_Phone], world-planar), its zone look (FrontRoomsZoneLookVolume.Ensure), its
    // water (FrontRooms/Water + FrontRoomsWaterSurface). Direct calls are a follow-up (one hunk, game visual).
    static Material PoolTile(string kind, Material fallback)
    {
        Material m = null;
        if (Phone) m = Resources.Load<Material>("Surfaces/Pool/Prop_PoolTile_" + kind + "_Phone");
        if (m == null) m = Resources.Load<Material>("Surfaces/Pool/Prop_PoolTile_" + kind);
        return m != null ? m : fallback;
    }

    /// <summary>True when the pool look's tile is in the project (else the vignette wears main's stand-in tile).</summary>
    public static bool PoolLookPresent => Resources.Load<Material>("Surfaces/Pool/Prop_PoolTile_Field") != null;

    static void ZoneLook(Transform parent, string zone, Vector3 centre, Vector3 size, float blend, float waterY)
    {
        var type = FindType("FrontRoomsZoneLookVolume");
        if (type == null) return;
        var ensure = type.GetMethod("Ensure", BindingFlags.Public | BindingFlags.Static, null,
            new[] { typeof(Transform), typeof(string), typeof(Bounds), typeof(float), typeof(float) }, null);
        if (ensure == null) return;
        try { ensure.Invoke(null, new object[] { parent, zone, new Bounds(centre, size), blend, waterY }); }
        catch (Exception e) { Debug.LogWarning("[FrontRooms3D] title pool: the pool look's zone look refused " + zone + " (" + e.GetBaseException().Message + ")"); }
    }

    /// <summary>The water over a rectangle (room space) at y: the pool look's FrontRooms/Water and FrontRoomsWaterSurface (an ankle
    /// body at <paramref name="absorbScale"/>, its room the rectangle grown by <paramref name="roomMargin"/>) when present, else
    /// main's stand-in water. Returns the component the stream switches with the room's visibility.</summary>
    static Behaviour Water(Transform parent, Rect area, float y, float roomHeight, float absorbScale, Vector2 roomMargin)
    {
        var go = new GameObject("pool water");
        go.SetActive(false);
        go.transform.SetParent(parent, false);
        var mesh = new Mesh { name = "Title pool water", hideFlags = HideFlags.DontSave };
        mesh.vertices = new[]
        {
            new Vector3(area.xMin, y, area.yMin), new Vector3(area.xMin, y, area.yMax),
            new Vector3(area.xMax, y, area.yMax), new Vector3(area.xMax, y, area.yMin)
        };
        mesh.normals = new[] { Vector3.up, Vector3.up, Vector3.up, Vector3.up };
        mesh.uv = new[] { new Vector2(area.xMin, area.yMin), new Vector2(area.xMin, area.yMax), new Vector2(area.xMax, area.yMax), new Vector2(area.xMax, area.yMin) };
        mesh.triangles = new[] { 0, 1, 2, 0, 2, 3 };
        mesh.RecalculateBounds();
        go.AddComponent<MeshFilter>().sharedMesh = mesh;
        var r = go.AddComponent<MeshRenderer>();
        r.shadowCastingMode = ShadowCastingMode.Off;
        r.receiveShadows = false;
        Behaviour surface = null;
        var shader = Shader.Find("FrontRooms/Water");
        var type = FindType("FrontRoomsWaterSurface");
        if (shader != null && shader.isSupported && type != null)
        {
            r.sharedMaterial = new Material(shader) { name = "Title pool water (FrontRooms/Water)", renderQueue = (int)RenderQueue.Transparent, hideFlags = HideFlags.DontSave };
            r.reflectionProbeUsage = ReflectionProbeUsage.Off;
            // On the water layer from the start (the surface puts it there when it first enables): the pool's probe captures the
            // room before its water is on and leaves the water layer out (title_renovation).
            go.layer = FrontRoomsWaterPlanar.WaterLayer;
            surface = go.AddComponent(type) as Behaviour;
            SetField(surface, "roomHeight", roomHeight);
            SetField(surface, "roomMargin", roomMargin);
            SetField(surface, "absorbScale", absorbScale);
            var kind = type.GetNestedType("Kind");
            if (kind != null) SetField(surface, "kind", Enum.ToObject(kind, 1));     // Ankle
            if (surface != null) surface.enabled = false;
        }
        else
        {
            r.sharedMaterial = FrontRoomsPoolMaterials.WaterOf(FrontRoomsPoolMaterials.Water.Level);
            // The stand-in has nothing to switch: the renderer itself goes with the room.
            surface = null;
        }
        go.SetActive(true);
        return surface;
    }

    /// <summary>A type of the game's own assembly by name (the pool look's code lives there too), or null.</summary>
    static Type FindType(string name)
    {
        return Type.GetType(name + ", Assembly-CSharp");
    }

    static void SetField(object target, string name, object value)
    {
        if (target == null) return;
        var f = target.GetType().GetField(name, BindingFlags.Public | BindingFlags.Instance);
        if (f == null) return;
        try { f.SetValue(target, value); } catch (Exception) { }
    }
}
