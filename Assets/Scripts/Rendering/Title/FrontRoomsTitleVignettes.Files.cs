using System;
using System.Collections.Generic;
using UnityEngine;

/// <summary>
/// The title stream's file mezzanine (line game visual, stage FAM-FILES of the title families workflow, 2026-11-13). Red,
/// 2026-11-13 in this line's chat (00:06:36, then 00:06:52; verbatim in Documentation/TITLE_SEQUENCE.md, "The file mezzanine
/// (SP3) in the stream"): the computer room first, then every one of scene 4's rooms offered becomes a room of the title stream,
/// as he wished on 2026-11-04 09:13:40 (the rooms designed elsewhere added as rooms of the opening stream). This is SP3's file
/// mezzanine (scene 4: FrontRoomsStructuresLevel0Beyond.MezzanineNew, the level design line's K3 placing game visual's P16
/// records kits, research/structures_assets/60_build.md G3-a2) fitted to the stream's slot: 12 m between the door lines,
/// 11.24 m between the side walls' faces, 2.9 m high.
///
/// What was cut or flattened to fit (honest fit): SP3's mezzanine is a 5.4 m Level 0 room with a gallery at +2.70 (2.50 clear
/// under it) over its file rows; 2.9 m cannot hold a second floor, so the room is the mezzanine's FILES FLOOR (the records under
/// the gallery) at the slot's own ceiling: the gallery, its glass guards, the B4-S spiral and the B2 flight are cut (a stair into
/// a 2.9 m lid would lead nowhere). SP3's two rows of carriages (a 4-bay and a 5-bay each side of a 0.9 m cross aisle, z 13.0 /
/// 14.4) become two full banks: the cross aisle is the stream's main aisle on the doors' axis, so the carriages' hand wheels face
/// the camera's crawl from both sides. Row 1's ten open end-tab files (backs to the gallery's wall) become six along the far end
/// face either side of the far door; the laterals of SP3's east wall (one drawer out) stand along the entry face; the fiche reader's
/// desk stands by the far door; the cartons are staged by the entrance. Finish and lamps are SP3's: Level 0 paper, carpet and
/// lay-in ceiling (the slot's own: null finishes) under Level 0's L03.
///
/// What the room is (room space: x across, z from the entrance door line, y up):
///   - MAIN AISLE on the axis, door to door: the carriages' laminate end panels at x +-0.85 (1.70 m between them, 1.44 m between
///     the hand wheels' spinner knobs), the walk line and the title camera's crawl clear the whole length;
///   - two BANKS of ten 5-bay mobile carriages (Kit_MobileShelving_5 / _5_Cartons, US 4,984,737-type: double-faced end-tab
///     shelving on a steel carriage riding surface floor rails, the aisle end a wood-grain laminate panel in aluminium trim with
///     the three-spoke hand wheel), 0.615 m apart from z 2.10 to 9.15, each from the main aisle to 0.14 m short of its side wall;
///     ONE AISLE OPEN in each bank (0.90 m, as a mobile system opens one aisle at a time): left after three carriages (z 3.945 ..
///     4.845, under the slot's L03 row at z 4.2), right after nine (z 7.635 .. 8.535, under the row at z 7.8); three rails under each
///     bank (Kit_MobileShelving_Rail, one a line, stretched along its length to the bank, their ramped ends under the end
///     carriages: they show across the open aisles); a file cart left in the left aisle, a lid-off carton on the floor and a stack
///     of three at the far end of the right one; a few records cartons on the carriage tops;
///   - the ENTRY face: four laterals right of the door (4-drawer with its 2nd drawer out, 4-drawer, 5-drawer, a 2-drawer with a
///     carton on it), the incoming cartons left of it (a stack of five, a sagging four, a stack of three, two plain movers, a strapped
///     bundle of flats leaning on the face);
///   - the FAR end: open end-tab files (Kit_OpenShelfFile, the hero; one Gappy) four left and two right of the far door, the
///     microfiche reader's desk right of the door (the reader lit, its page on the screen; static emission, nothing flickers), the
///     task chair pushed back and turned toward the aisle, the empty file cart at the left files, a wall clock over them.
/// The doors: the slot's own at both door lines (the entry and the far door where every family has them); nothing stands within
/// the leaves' swing (x within 1.35 m of the axis and 1.3 m of either door line), the trims of the zone doors' casings included;
/// the entrance pair stays open at 88 degrees when Space comes in the room's first 4 m (the stream freezes it so), its leaves'
/// tips at z 1.22, and the passage between them and the first carriages stays 0.88 m wide.
/// Lamps: SP3 lights its files floor with Level 0's L03 (K3 hangs them under the gallery), so this room keeps the slot's twelve
/// L03 on their 3 m cells (their long side along the rails, across the carriages, as a mobile system is lit so that whichever
/// aisle is opened gets light), with this family's odds and its own row-4 picks (occluders: the carriages at the open aisles, the
/// far end's desk, chair, files and cart, so the four tight shadowed cones fall over the two open aisles and the far end); the
/// stream's lamp logic drives them unchanged (the strike, the rise, a failing ballast's dim sway, a dead lamp, dark behind a shut
/// door, the 1.2 s fade at the start door). The Relay's warning bursts act on the map's lamps only (FrontRoomsWarnLamps, never
/// the start area), so the stream's rooms, this one with every family, carry none.
/// The player after Space is the game's CharacterController (r 0.30, step 0.30): every carriage, lateral, file, desk, chair, cart
/// and carton stack is solid (the kits' sidecar boxes); the hand wheels, the floor cartons and the leaning bundle get boxes
/// of their own (taller than the step, so nobody steps onto a carton); the rails (30 mm) are walked over, as in SP3.
/// Phone tier (FrontRoomsTrofferKit.PhoneTier): the same room, every kit at its LOD1 from the near plane and its LOD2 / cull at
/// its own distances (FrontRoomsTransitionKit's PhoneProp rule), the records surfaces' _Phone twins (Prop_PaperAtlas 1024).
/// The family: FrontRoomsRoomStream.TitleFamily has no member for this room in main yet; the builder takes the member named
/// FilesFamilyName ("Files") once the enum has it, else builds as Level0 (a harness can build and look at it either way). ASCII only.
/// </summary>
public static partial class FrontRoomsTitleVignettes
{
    // ---------------------------------------------------------------------------------------------------------- the plan
    /// <summary>The TitleFamily member this room stands for, by name (the enum gets it with the programmes).</summary>
    public const string FilesFamilyName = "Files";
    /// <summary>The main aisle: the carriages' laminate end panels stand this far either side of the doors' axis.</summary>
    public const float FilesAisleHalf = .85f;
    /// <summary>The banks: the first carriage's face this far from the entrance door line (past the open entrance leaves' tips
    /// at z 1.22 by 0.88 m), the carriages this far apart (0.61 m deep, a 5 mm seam), the open aisle's width.</summary>
    public const float FilesBankZ0 = 2.1f, FilesPitch = .615f, FilesOpenAisle = .9f;
    /// <summary>Carriages a bank; the open aisle comes after this many carriages (left bank, right bank).</summary>
    public const int FilesCarriages = 10, FilesOpenAfterLeft = 3, FilesOpenAfterRight = 9;
    /// <summary>The rails end this far past the end carriages (0: their ramped ends lie under the end carriages; 0.15 m out, at
    /// the first look, the bright ramps read as white tabs on the carpet), their offsets under a 5-bay carriage (scene 4's K3).</summary>
    public const float FilesRailOverrun = 0f, FilesRailOffset = 1.8f;
    /// <summary>The far end: the open files' backs this far off the far face, the reader's desk this far off it (its cord).</summary>
    public const float FilesShelfGap = .005f, FilesDeskOff = .25f;
    /// <summary>This family's lamp odds on the slot's L03 (a back-of-house room a little less kept than Level 0's halls, as the
    /// night post).</summary>
    public static float FilesDeadChance = .04f, FilesUnstableChance = .10f;

    const string FilesCarriage = "Kit_MobileShelving_5", FilesCarriageCartons = "Kit_MobileShelving_5_Cartons";
    const string FilesRail = "Kit_MobileShelving_Rail", FilesShelf = "Kit_OpenShelfFile", FilesShelfGappy = "Kit_OpenShelfFile_Gappy";
    // which carriages carry cartons on their lower tiers (true), along each bank from the entrance: the faces seen are the bank's
    // two ends and the two faces of its open aisle
    static readonly bool[] FilesCartonsLeft = { false, false, true, false, false, true, false, false, false, true };
    static readonly bool[] FilesCartonsRight = { true, false, false, false, true, false, false, false, false, true };

    /// <summary>The bank's carriage k's centre z (the open aisle after <paramref name="openAfter"/> carriages).</summary>
    public static float FilesCarriageZ(int k, int openAfter)
    {
        return FilesBankZ0 + FilesPitch * (k + .5f) + (k >= openAfter ? FilesOpenAisle : 0f);
    }

    /// <summary>The far end of the banks (the far cross aisle starts here).</summary>
    public static float FilesBankZ1 => FilesBankZ0 + FilesPitch * FilesCarriages + FilesOpenAisle;

    /// <summary>The open aisle of a bank (side -1 left, +1 right) as z0..z1.</summary>
    public static Vector2 FilesOpenAisleZ(int side)
    {
        var z0 = FilesBankZ0 + FilesPitch * (side < 0 ? FilesOpenAfterLeft : FilesOpenAfterRight);
        return new Vector2(z0, z0 + FilesOpenAisle);
    }

    /// <summary>True when the room's kits are in this build (P16, structures_l0_props: the carriage, its rail, the open file).</summary>
    public static bool FilesReady()
    {
        return FrontRoomsKitLibrary.Has(FilesCarriage) && FrontRoomsKitLibrary.Has(FilesRail) && FrontRoomsKitLibrary.Has(FilesShelf);
    }

    /// <summary>The TitleFamily named FilesFamilyName, Level0 while the enum has no such member.</summary>
    static FrontRoomsRoomStream.TitleFamily FilesFamily()
    {
        FrontRoomsRoomStream.TitleFamily f;
        return Enum.TryParse(FilesFamilyName, false, out f) && f.ToString() == FilesFamilyName ? f : FrontRoomsRoomStream.TitleFamily.Level0;
    }

    // ---------------------------------------------------------------------------------------------------------- the room
    static FrontRoomsTitleVignette Files(Transform bank, int seed)
    {
        var v = Begin(FilesFamily(), bank, "File mezzanine");
        var t = v.root.transform;
        // SP3's finish (Level 0: the slot's own paper, carpet and lay-in) and its lamps (the slot's twelve L03, Level 0's colour and
        // output), this family's odds; no base (the game's Level 0 walls have none); the Level 0 cube.
        v.wall = null;
        v.floor = null;
        v.ceiling = null;
        v.hideBaseboards = true;
        v.reflectionZone = "Level0";
        v.ownLamps = false;
        v.lampColor = new Color(1f, .96f, .88f);
        v.lensColor = v.lampColor;
        v.slotIntensity = 5.2f;
        v.slotRange = 10f;
        v.deadChance = FilesDeadChance;
        v.unstableChance = FilesUnstableChance;
        var kits = new List<GameObject>(72);
        var shade = new List<Transform>(4);
        // ---------------------------------------------------------------- the two banks, the main aisle between them
        var banks = FilesGroup(t, "files banks");
        var aisleLeft = FilesGroup(t, "files open aisle left");
        var aisleRight = FilesGroup(t, "files open aisle right");
        shade.Add(aisleLeft);
        shade.Add(aisleRight);
        FilesBank(banks, aisleLeft, -1, FilesOpenAfterLeft, FilesCartonsLeft, FilesOpenAfterLeft, kits);
        FilesBank(banks, aisleRight, 1, FilesOpenAfterRight, FilesCartonsRight, FilesOpenAfterRight - 1, kits);
        // what was left in the open aisles: a file cart (handle toward the main aisle), a lid-off carton on the floor, a stack of
        // three at the right aisle's far end
        var left = FilesOpenAisleZ(-1);
        var right = FilesOpenAisleZ(1);
        FilesKit(aisleLeft, "Kit_FileCart", new Vector3(-2.6f, 0f, (left.x + left.y) * .5f), 180f, "files cart in the aisle", true, kits);
        // (the carton and its lid between the rails at x 1.36 and 3.16, the stack between 3.16 and 4.96)
        var lidOff = FilesKit(aisleRight, "Kit_RecordsCarton_LidOff", new Vector3(2.85f, 0f, (right.x + right.y) * .5f), 180f, "files carton lid off", false, kits);
        FilesSolid(lidOff, new Vector3(.19f, .25f, .028f), new Vector3(.69f, .5f, .44f));
        FilesKit(aisleRight, "Kit_RecordsCarton_Stack3", new Vector3(4.45f, 0f, (right.x + right.y) * .5f + .04f), 92f, "files carton stack in the aisle", true, kits);
        // cartons stored on a few carriage tops near the aisle ends (out of reach: no collider)
        var top = FilesCarriageTop();
        FilesKit(banks, "Kit_RecordsCarton", new Vector3(-1.32f, top, FilesCarriageZ(1, FilesOpenAfterLeft)), 94f, "files carton on a carriage L1", false, kits);
        FilesKit(banks, "Kit_RecordsCarton", new Vector3(-1.75f, top, FilesCarriageZ(6, FilesOpenAfterLeft) + .02f), 87f, "files carton on a carriage L6", false, kits);
        FilesKit(banks, "Kit_RecordsCarton", new Vector3(1.4f, top, FilesCarriageZ(3, FilesOpenAfterRight) - .01f), -88f, "files carton on a carriage R3", false, kits);
        FilesKit(banks, "Kit_RecordsCarton", new Vector3(1.86f, top, FilesCarriageZ(3, FilesOpenAfterRight) + .02f), -93f, "files carton on a carriage R3 b", false, kits);
        FilesKit(banks, "Kit_RecordsCarton", new Vector3(1.38f, top, FilesCarriageZ(6, FilesOpenAfterRight)), -91f, "files carton on a carriage R6", false, kits);
        // ---------------------------------------------------------------- the entry face: laterals right, incoming cartons left
        var entry = FilesGroup(t, "files entry");
        var back = EndFace + .005f;
        FilesKit(entry, "Kit_LateralFile_4_Open", new Vector3(1.95f, 0f, back + .229f), 0f, "files lateral open drawer", true, kits);
        FilesKit(entry, "Kit_LateralFile_4", new Vector3(2.88f, 0f, back + .229f), 0f, "files lateral 4", true, kits);
        FilesKit(entry, "Kit_LateralFile_5", new Vector3(3.81f, 0f, back + .229f), 0f, "files lateral 5", true, kits);
        FilesKit(entry, "Kit_LateralFile_2", new Vector3(4.74f, 0f, back + .229f), 0f, "files lateral 2", true, kits);
        FilesKit(entry, "Kit_RecordsCarton", new Vector3(4.7f, .724f, back + .25f), 8f, "files carton on the lateral", false, kits);
        FilesKit(entry, "Kit_RecordsCarton_Stack5", new Vector3(-1.95f, 0f, back + .203f), 0f, "files carton stack five", true, kits);
        FilesKit(entry, "Kit_RecordsCarton_Sagging", new Vector3(-2.56f, 0f, back + .216f), 6f, "files carton stack sagging", true, kits);
        FilesKit(entry, "Kit_RecordsCarton_Stack3", new Vector3(-2.98f, 0f, back + .212f), -4f, "files carton stack three", true, kits);
        var plain = FilesKit(entry, "Kit_RecordsCarton_Plain", new Vector3(-3.62f, 0f, back + .244f), 3f, "files mover", false, kits);
        FilesSolid(plain, new Vector3(0f, .46f, 0f), new Vector3(.48f, .92f, .48f));
        FilesKit(entry, "Kit_RecordsCarton_Plain", new Vector3(-3.6f, .458f, back + .28f), 14f, "files mover on top", false, kits);
        FilesLeaningBundle(entry, new Vector3(-4.45f, 0f, EndFace), kits);
        // ---------------------------------------------------------------- the far end: open files, the reader's desk, the cart
        var far = FilesGroup(t, "files far end");
        shade.Add(far);
        var shelfZ = L - EndFace - FilesShelfGap - .153f;
        for (var i = 0; i < 4; i++)
            FilesKit(far, i == 1 ? FilesShelfGappy : FilesShelf, new Vector3(-(1.75f + .457f + .914f * i), 0f, shelfZ), 180f, "files open shelf left " + i, true, kits);
        for (var i = 0; i < 2; i++)
            FilesKit(far, i == 0 ? FilesShelfGappy : FilesShelf, new Vector3(3.4f + .457f + .914f * i, 0f, shelfZ), 180f, "files open shelf right " + i, true, kits);
        var deskZ = L - EndFace - FilesDeskOff - .381f;
        var desk = FilesKit(far, "Kit_OfficeDesk", new Vector3(2.55f, 0f, deskZ), 180f, "files reader desk", true, kits);
        // the reader on the desk's monitor point (its cord runs back to the face behind the desk), facing the chair; the chair
        // pushed back from the desk's chair point and turned toward the main aisle
        Vector3 monitor, chair;
        var deskInfo = FrontRoomsKitLibrary.GetInfo("Kit_OfficeDesk");
        if (deskInfo == null || !deskInfo.TryAnchor("monitor", out monitor)) monitor = new Vector3(.2f, .74f, -.08f);
        if (deskInfo == null || !deskInfo.TryAnchor("chair", out chair)) chair = new Vector3(.2f, 0f, .62f);
        var deskTop = deskInfo != null ? deskInfo.Max.y : .741f;
        var deskRot = Quaternion.Euler(0f, 180f, 0f);
        var readerAt = new Vector3(2.55f, 0f, deskZ) + deskRot * new Vector3(monitor.x, 0f, monitor.z);
        if (desk != null)
            FilesKit(far, FrontRoomsKitLibrary.Has("Kit_MicroficheReader_Lit") ? "Kit_MicroficheReader_Lit" : "Kit_MicroficheReader", new Vector3(readerAt.x, deskTop, readerAt.z), 180f, "files fiche reader", false, kits);
        var chairAt = new Vector3(2.55f, 0f, deskZ) + deskRot * new Vector3(chair.x, 0f, chair.z);
        FilesKit(far, "Kit_TaskChair", new Vector3(chairAt.x - .1f, 0f, chairAt.z - .25f), -25f, "files reader chair", true, kits);
        FilesKit(far, "Kit_FileCart_Empty", new Vector3(-3.4f, 0f, 11.1f), 0f, "files cart at the shelves", true, kits);
        WallKit(far, "Kit_WallClock", new Vector3(-3.578f, 2.42f, L - EndFace), Vector3.back, "files clock");
        // ---------------------------------------------------------------- the phone tier, row 4
        if (Phone)
            for (var i = 0; i < kits.Count; i++) FilesPhoneKit(kits[i]);
        // Row 4 (the slot's L03 riding this room): the stream picks at most four lamps over these, tight; the rest light wide.
        var occ = new List<Bounds>(48);
        for (var i = 0; i < shade.Count; i++) occ.AddRange(Occluders(t, shade[i]));
        v.occluders = occ.ToArray();
        return v;
    }

    // ---------------------------------------------------------------------------------------------------------- the banks
    /// <summary>One bank of carriages on side -1 (left, x &lt; 0) or +1, its hand wheels toward the axis, its open aisle after
    /// <paramref name="openAfter"/> carriages, its rails; carriage <paramref name="shadeIndex"/> (one face of the open aisle) goes
    /// under the aisle's group, which row 4 reads.</summary>
    static void FilesBank(Transform bank, Transform aisle, int side, int openAfter, bool[] cartons, int shadeIndex, List<GameObject> kits)
    {
        var info = FrontRoomsKitLibrary.GetInfo(FilesCarriage);
        Vector3 end;
        if (info == null || !info.TryAnchor("aisleEnd", out end)) end = new Vector3(2.313f, 0f, 0f);
        var tip = info != null ? info.Max.x : end.x + .132f;
        // the aisle end (local +X) toward the axis: the left bank as exported, the right turned round
        var cx = side * (FilesAisleHalf + end.x);
        var yaw = side < 0 ? 0f : 180f;
        for (var k = 0; k < FilesCarriages; k++)
        {
            var kit = cartons != null && k < cartons.Length && cartons[k] && FrontRoomsKitLibrary.Has(FilesCarriageCartons) ? FilesCarriageCartons : FilesCarriage;
            var go = FilesKit(k == shadeIndex ? aisle : bank, kit, new Vector3(cx, 0f, FilesCarriageZ(k, openAfter)), yaw,
                "files carriage " + (side < 0 ? "L" : "R") + k, true, kits);
            // the hand wheel stands 0.13 m proud of the panel (and of the sidecar's box): its own box, so nobody walks into it
            if (go != null && tip > end.x + .01f) FilesSolid(go, new Vector3((end.x + tip) * .5f, 1.05f, 0f), new Vector3(tip - end.x, .40f, .38f));
        }
        // the rails, one a line under the carriages, stretched along their length to the bank and a little past it
        var z0 = FilesBankZ0 - FilesRailOverrun;
        var z1 = FilesBankZ1 + FilesRailOverrun;
        var railInfo = FrontRoomsKitLibrary.GetInfo(FilesRail);
        var railLength = railInfo != null ? railInfo.Size.z : 3f;
        var stretch = new Vector3(1f, 1f, (z1 - z0) / Mathf.Max(.5f, railLength));
        for (var r = -1; r <= 1; r++)
        {
            var go = FrontRoomsKitLibrary.Spawn(FilesRail, bank, new Vector3(cx + r * FilesRailOffset, 0f, (z0 + z1) * .5f), Quaternion.identity, stretch, false,
                "files rail " + (side < 0 ? "L" : "R") + (r + 1), false);
            if (go != null) kits.Add(go);
        }
    }

    /// <summary>The carriage's top (where cartons are stored on it).</summary>
    static float FilesCarriageTop()
    {
        var info = FrontRoomsKitLibrary.GetInfo(FilesCarriage);
        return info != null ? info.Max.y - .002f : 2.136f;
    }

    // ---------------------------------------------------------------------------------------------------------- helpers
    static Transform FilesGroup(Transform parent, string name)
    {
        var g = new GameObject(name).transform;
        g.SetParent(parent, false);
        return g;
    }

    /// <summary>One kit, its sidecar colliders when asked; null when the kit is absent (the library logs it once).</summary>
    static GameObject FilesKit(Transform parent, string kit, Vector3 at, float yaw, string label, bool colliders, List<GameObject> kits)
    {
        var go = FrontRoomsKitLibrary.Spawn(kit, parent, at, yaw, null, colliders, label, false);
        if (go != null) kits.Add(go);
        return go;
    }

    /// <summary>A box collider on a kit, in its own frame (a wheel, a carton on the floor: taller than the step offset).</summary>
    static void FilesSolid(GameObject kit, Vector3 centre, Vector3 size)
    {
        if (kit == null) return;
        var c = kit.AddComponent<BoxCollider>();
        c.center = centre;
        c.size = size;
    }

    /// <summary>The strapped bundle of flattened cartons leaning on the entry face: stood on its short end, its face 12 degrees
    /// off the vertical against the face (the room's z at the face, x across), a box round it.</summary>
    static void FilesLeaningBundle(Transform parent, Vector3 faceFoot, List<GameObject> kits)
    {
        const string Kit = "Kit_RecordsCarton_FlatBundle";
        var info = FrontRoomsKitLibrary.GetInfo(Kit);
        if (info == null) return;
        var rotation = Quaternion.Euler(-78f, 180f, 0f);
        // the bundle's middle (local), its half length along its length and its half thickness
        var mid = (info.Min + info.Max) * .5f;
        var halfLength = info.Size.z * .5f;
        var halfThick = info.Size.y * .5f;
        var along = rotation * Vector3.forward;   // up the bundle, leaning back toward the face (-z)
        var normal = rotation * Vector3.up;       // its face, into the room
        // the lowest edge on the carpet, the top edge's back on the face
        var lowest = halfLength * along.y + halfThick * Mathf.Abs(normal.y);
        var wallward = halfLength * -along.z + halfThick * Mathf.Abs(normal.z);
        var centre = new Vector3(faceFoot.x, lowest + .001f, faceFoot.z + wallward + .003f);
        var go = FrontRoomsKitLibrary.Spawn(Kit, parent, centre - rotation * mid, rotation, null, false, "files flats leaning", false);
        if (go == null) return;
        kits.Add(go);
        var guard = new GameObject("files flats guard");
        guard.transform.SetParent(parent, false);
        guard.transform.localPosition = new Vector3(faceFoot.x, .46f, faceFoot.z + .16f);
        guard.AddComponent<BoxCollider>().size = new Vector3(info.Size.x + .02f, .92f, .30f);
    }

    static readonly Dictionary<Material, Material> filesPhoneTwins = new Dictionary<Material, Material>();

    /// <summary>The phone tier (FrontRoomsTransitionKit's PhoneProp rule): the kit's LOD1 from the near plane (LOD0's renderers
    /// off), LOD2 and the cull at their own heights; every records surface its _Phone twin where the build has one.</summary>
    static void FilesPhoneKit(GameObject kit)
    {
        if (kit == null) return;
        var group = kit.GetComponent<LODGroup>();
        if (group != null)
        {
            var lods = group.GetLODs();
            if (lods.Length >= 2 && lods[1].renderers != null && lods[1].renderers.Length > 0)
            {
                var lod1 = lods[1].renderers;
                var keep = new LOD[lods.Length - 1];
                keep[0] = new LOD(lods[1].screenRelativeTransitionHeight, lod1);
                for (var i = 2; i < lods.Length; i++) keep[i - 1] = lods[i];
                group.SetLODs(keep);
                if (lods[0].renderers != null)
                    for (var i = 0; i < lods[0].renderers.Length; i++)
                    {
                        var r = lods[0].renderers[i];
                        if (r != null && Array.IndexOf(lod1, r) < 0) r.enabled = false;
                    }
            }
        }
        var renderers = kit.GetComponentsInChildren<Renderer>(true);
        for (var i = 0; i < renderers.Length; i++)
        {
            var r = renderers[i];
            var mats = r.sharedMaterials;
            var changed = false;
            for (var k = 0; k < mats.Length; k++)
            {
                var twin = FilesPhoneTwin(mats[k]);
                if (twin == null || twin == mats[k]) continue;
                mats[k] = twin;
                changed = true;
            }
            if (changed) r.sharedMaterials = mats;
        }
    }

    static Material FilesPhoneTwin(Material m)
    {
        if (m == null) return null;
        Material twin;
        if (filesPhoneTwins.TryGetValue(m, out twin)) return twin;
        twin = m.name.EndsWith("_Phone", StringComparison.Ordinal) ? null : FrontRoomsSurfaces.TryGet(m.name + "_Phone");
        filesPhoneTwins[m] = twin;
        return twin;
    }
}
