using System;
using UnityEngine;
using UnityEngine.Rendering;

/// <summary>
/// The title stream's Low stock room (Descent's LOW, a family of Drift's bag): a 1990 back-of-house stock room under the map's
/// Low soffit, dressed with the newer back-of-house kits (line game visual, stage LOW-PORT of the stream_rooms_2 workflow,
/// 2026-11-13). Red, this line's chat (2026-11-12 about 18:2x, a plain user turn, verbatim in Documentation/TITLE_SEQUENCE.md,
/// "The Low stock room's back-of-house kits"): many of the stream's rooms still use the old models and assets. Before this, the
/// room was a 2.4 m soffit over Level 0's finish with a bookcase, a plywood cabinet, a rolling cabinet, a pallet, two crates, a hand
/// truck and a step stool along the walls (the map's Low_Storage_2x3 kits). Now it takes scene 4's kits (research/structures_assets/
/// 60_build.md G3 / G4: P9's steel shelving, P16's records cartons and fanfold boxes, P19's pallet jack and wrapped loads, P20's
/// welded-wire cage and floor machine), never a new model of them, and keeps what makes the family: the map's Low class (the 2.4 m
/// soffit stepping up to the door heads 1.2 m from each end wall), Level 0's finish (paper, carpet, the 2 x 2 ft lay-in print: the
/// game's Low rooms are Level 0 theme; the station's research: the back rooms are Level 0's paper and the stock rooms), its doors
/// (B-2, back of house: TitleRooms.DoorZoneOf) and its place (Descent between the dock and the night post; Drift's bag).
///
/// What the room is (room space: x across, the side walls' faces at +-5.62; z from the entrance door line, the far door line at 12;
/// y up from the floor; the title camera's axis and the player's walk on x 0, the main aisle):
///   - OPEN STOCK on the left: three double-faced rows of 36 x 18 x 84 in steel shelving across the room (LowRowZ, three units long,
///     LowRowX0 .. LowRowEnd), 1.87 m stock aisles between them, a 1 m perimeter aisle along the left wall, their ends on the main
///     aisle; the middle row a beige lot among the putty ones; records cartons and fanfold boxes of continuous forms on the shelves
///     (LowShelfStock: a seeded fill, printed ends out, never against the soffit); a hand truck parked at the first row's end and a
///     step stool at the second's.
///   - RECEIVING on the right, by the entrance: a stretch-wrapped load still on the pallet jack that brought it in from the dock (the
///     forks in the pallet, the handle toward the aisle), a tall load against the right wall, a platform truck of cartons, records
///     carton stacks and plain cartons along the wall, a strapped bundle of flats on the floor by the entrance.
///   - THE CAGE in the far right corner: P20's welded-wire tenant partition, its front across the room (LowCageZ) and its side along
///     the main aisle (LowCageX), on the kits' own modules (door 1.27, panels 1.52 and 0.76 between post centres), both runs ending on a
///     post against a wall; its 4 ft door padlocked at its hasp on the aisle side, a door that does not open by default (Red
///     2026-11-12 18:46:29): FrontRoomsLockedDoor.AttachKit, so a try rattles it as the keyless basement door. Inside: two shelving
///     units of forms against the far wall, a wrapped load, carton stacks. The cage runs to the deck: its posts and panels pass up
///     through the soffit (and stand to 2.83 m under the end band's 2.9 m ceiling).
///   - THE BACK: the 17 in floor machine stored upright against the far wall left of the far door, plain cartons in the corner;
///     two empty pallets stacked in the front left corner.
/// Lamps: Red 2026-10-31 picked the zone lamps' low-room rule (the low zones as recommended, LO-C: L03 in the low rooms, the 4 ft
/// wraparound only in back-of-house modules; FrontRoomsLampKit.ForCell): a stock room is back of house, so ten 4 ft wraps
/// surface-mounted on the soffit over its aisles, as a stock room lights them: one along each stock aisle (across the room), three
/// in a line along the main aisle, two along the receiving side and one in the cage. Every lamp is a stream channel in the stream's
/// lamp logic (strike, flicker, rise, failing, dead, the lights off behind a shut door, the 1.2 s fade at the start door); the
/// room's odds are back of house (LowDeadChance, LowUnstableChance), and lamp LowDimLamp burns at the map's Dim level (0.42), as the
/// map's own stock room module (Low_Storage_2x3) keeps one dim lamp. Row 4: the wraps over the most stock cast, tight.
/// Phone tier: every kit from its LOD1 (its LOD0 renderers off), its materials' _Phone twins where a surface has one; the wraps' phone
/// mesh. After Space every floor piece is solid (the kits' own boxes; boxes over the plain cartons and the floor machine's handle,
/// the cage's runs either side of its gate, the gate's own locked-door box); the walk line, every aisle and the receiving floor stay
/// open to the body (capsule r 0.30, step 0.30). ASCII only, no tuples; every name here begins with Low.
/// </summary>
public static partial class FrontRoomsTitleVignettes
{
    // ---------------------------------------------------------------------------------------------------------- the plan
    // The Low soffit and its step off the end walls (LowSoffit 2.4, LowStep 1.2) stay declared in FrontRoomsTitleVignettes.cs.

    /// <summary>Kit_SteelShelving (P9): its plan half width (posts and straps), the distance from a unit's centre to its back straps
    /// plus half the 3 mm between two units back to back, the half width between its posts' inner faces, the half depth of its pan
    /// shelves, and the six decks' tops (the kit's SH_SHELVES + the 1.2 mm deck's half).</summary>
    public const float LowShelfHalf = .4625f, LowShelfBack = .2355f, LowShelfInner = .419f, LowShelfDeckHalf = .2265f;
    public static readonly float[] LowShelfDecks = { .0766f, .4836f, .8896f, 1.2956f, 1.7026f, 2.1086f };

    /// <summary>The open stock: the rows' spines (z), their wall end (x, a 1 m perimeter aisle from the left wall's face) and their
    /// aisle end (x), three units a row.</summary>
    public static readonly float[] LowRowZ = { 3.05f, 5.85f, 8.65f };
    public const int LowRowUnits = 3;
    public const float LowRowX0 = -SideFace + 1.0f;
    public const float LowRowEnd = LowRowX0 + 2f * LowShelfHalf * LowRowUnits;

    /// <summary>The cage's modules (P20, between post centres: the 4 ft door, the 5 ft and 2.5 ft panels), its posts' half section,
    /// its front's line (z) and its side's (x): each run ends on a post whose outer face meets a wall (the right wall, the far wall).</summary>
    public const float LowCageDoor = 1.27f, LowCagePanel = 1.52f, LowCageHalfPanel = .76f, LowCagePostHalf = .05f;
    public const float LowCageX = SideFace - LowCagePostHalf - (LowCageHalfPanel + LowCageDoor + LowCagePanel);
    public const float LowCageZ = L - EndFace - LowCagePostHalf - (LowCagePanel + LowCagePanel + LowCageHalfPanel);
    /// <summary>How high the cage's body colliders stand (the soffit stops anything higher).</summary>
    const float LowCageColliderTop = 2.38f;

    /// <summary>The fixed dress (the Low vignette is built once into the stream's bank): the seed of the shelves' fill and of the
    /// small turns that keep the pieces from standing on a grid.</summary>
    public const int LowDressSeed = 1990;

    // ---------------------------------------------------------------------------------------------------------- the lamps
    /// <summary>The wraps (room space, on the soffit; along = true: the fixture's long axis along z, the kit's own; false: across):
    /// 0-3 over the front aisle, the two stock aisles and the back aisle (across, over the rows' middle unit); 4-6 along the main
    /// aisle; 7-8 along the receiving side; 9 in the cage (across).</summary>
    public static readonly Vector3[] LowLampAt =
    {
        new Vector3(LowRowX0 + 1.5f * 2f * LowShelfHalf, 0f, 1.92f), new Vector3(LowRowX0 + 1.5f * 2f * LowShelfHalf, 0f, 4.45f),
        new Vector3(LowRowX0 + 1.5f * 2f * LowShelfHalf, 0f, 7.25f), new Vector3(LowRowX0 + 1.5f * 2f * LowShelfHalf, 0f, 9.96f),
        new Vector3(0f, 0f, 2.6f), new Vector3(0f, 0f, 6.0f), new Vector3(0f, 0f, 9.4f),
        new Vector3(3.6f, 0f, 2.6f), new Vector3(3.6f, 0f, 5.6f),
        new Vector3(3.8f, 0f, 9.6f),
    };
    public static readonly bool[] LowLampAlong = { false, false, false, false, true, true, true, true, true, false };
    /// <summary>The lamp that burns at the map's Dim level (the back aisle's: the module's dim lamp) and that level.</summary>
    public const int LowDimLamp = 3;
    public const float LowDimLevel = .42f;
    /// <summary>The wraps' output (today's Low room: a 5 spot at the lens, wide 162 / 96 deg, 9 m) and colour (Level 0's fluorescent).</summary>
    public static float LowLampIntensity = 5f, LowLampRange = 9f;
    public const float LowWideOuter = 162f, LowWideInner = 96f, LowLampDrop = .09f;
    static readonly Color LowLampColour = new Color(1f, .96f, .88f);
    /// <summary>Back-of-house odds (today's Low: dead 0.03, failing 0.12; the dock's dead 0.05): a stock room's lamps are the last
    /// to be serviced (the station's log: a lamp call to a stock room).</summary>
    public const float LowDeadChance = .04f, LowUnstableChance = .14f;

    // ---------------------------------------------------------------------------------------------------------- the room
    static FrontRoomsTitleVignette Low(Transform bank)
    {
        var v = Begin(FrontRoomsRoomStream.TitleFamily.Low, bank, "Low stock room");
        var t = v.root.transform;
        var phone = Phone;
        v.ownLamps = true;
        v.secondDrive = FrontRoomsTitleVignette.SecondDrive.None;
        v.lampColor = LowLampColour;
        v.lensColor = Normalised(LowLampColour);
        v.lensPeak = FrontRoomsLampKit.WrapLensPeak;
        v.deadChance = LowDeadChance;
        v.unstableChance = LowUnstableChance;
        v.reflectionZone = "Level0";
        // The game's Low rooms are Level 0 theme: the slot's paper, carpet and lay-in print, no base (title_renovation: the slot's
        // raised rails put away).
        v.hideBaseboards = true;
        LowShell(t);
        var dress = new GameObject("low dress").transform;
        dress.SetParent(t, false);
        var rng = new System.Random(LowDressSeed);
        LowOpenStock(dress, phone, rng);
        LowReceiving(dress, phone, rng);
        LowCage(dress, phone, rng);
        LowBack(dress, phone, rng);
        LowLamps(v, t, phone);
        // Row 4: the wraps over the most stock cast, tight; the rest light unshadowed at the wrap's wide cone.
        v.occluders = Occluders(t, dress);
        PickOwnShadows(v, LowWideOuter, LowWideInner, LowLampRange);
        return v;
    }

    /// <summary>The dropped soffit (the 2 x 2 ft print, world-projected, so it lines up with the slot's ceiling) and its two bulkhead
    /// faces in Level 0's paper: the map's Low class, as before.</summary>
    static void LowShell(Transform t)
    {
        var tile = FrontRoomsSurfaces.Room(RoomRule.Lobby, FrontRoomsSurfaces.Slot.Ceiling);
        var paper = FrontRoomsSurfaces.Room(RoomRule.Lobby, FrontRoomsSurfaces.Slot.Wall);
        var z0 = LowStep;
        var z1 = L - LowStep;
        Slab(t, "low soffit", new Vector3(0f, (LowSoffit + H) * .5f, (z0 + z1) * .5f), new Vector3(SideFace * 2f + .02f, H - LowSoffit, z1 - z0), tile, true, ShadowCastingMode.On);
        Slab(t, "low bulkhead entry", new Vector3(0f, (LowSoffit + H) * .5f, z0 - .001f), new Vector3(SideFace * 2f, H - LowSoffit, .002f), paper, false, ShadowCastingMode.Off);
        Slab(t, "low bulkhead far", new Vector3(0f, (LowSoffit + H) * .5f, z1 + .001f), new Vector3(SideFace * 2f, H - LowSoffit, .002f), paper, false, ShadowCastingMode.Off);
    }

    // ---------------------------------------------------------------------------------------------------------- the open stock
    /// <summary>Three double-faced rows (two units back to back, their back straps 3 mm apart), three units from the perimeter aisle to
    /// the main aisle; the middle row a beige lot. The units nearest the main aisle are filled fuller (they are the ones seen).</summary>
    static void LowOpenStock(Transform dress, bool phone, System.Random rng)
    {
        if (!FrontRoomsKitLibrary.Has("Kit_SteelShelving")) return;
        var stock = new GameObject("low open stock").transform;
        stock.SetParent(dress, false);
        for (var r = 0; r < LowRowZ.Length; r++)
        {
            var kit = r == 1 && FrontRoomsKitLibrary.Has("Kit_SteelShelving_Beige") ? "Kit_SteelShelving_Beige" : "Kit_SteelShelving";
            for (var u = 0; u < LowRowUnits; u++)
            {
                var x = LowRowX0 + LowShelfHalf + 2f * LowShelfHalf * u;
                var full = u == LowRowUnits - 1 ? .85f : .7f;
                for (var face = 0; face < 2; face++)
                {
                    // face 0 toward the entrance (-z), face 1 toward the far wall (+z)
                    var yaw = face == 0 ? 180f : 0f;
                    var at = new Vector3(x, 0f, LowRowZ[r] + (face == 0 ? -LowShelfBack : LowShelfBack));
                    var label = "low shelving r" + r + " u" + u + (face == 0 ? " front" : " back");
                    if (LowKit(stock, kit, at, yaw, label, true, phone) == null) continue;
                    LowShelfStock(stock, at, yaw, label, full, false, true, phone, rng);
                }
            }
        }
        // A hand truck of cartons parked at the first row's end, a step stool at the second's (their own boxes).
        LowKit(stock, "Kit_HandTruck_Cartons", new Vector3(LowRowEnd + .32f, 0f, LowRowZ[0] - .05f), 74f + LowJitter(rng, 4f), "low hand truck", true, phone);
        LowKit(stock, "Kit_StepStool", new Vector3(LowRowEnd + .26f, 0f, LowRowZ[1] + .12f), 96f + LowJitter(rng, 5f), "low step stool", true, phone);
    }

    /// <summary>A shelving unit's stock (unit at <paramref name="at"/>, turned <paramref name="yaw"/>, its front its local +Z): per
    /// deck, from the seed, nothing, one or two records cartons (printed end out), a fanfold box of continuous forms, or a carton with
    /// its lid off set down beside it; fronts a few centimetres behind the deck's edge, small turns. Under the soffit nothing reaches
    /// within 10 mm of it (fanfold boxes stay off the top deck there); <paramref name="forms"/> favours the fanfold boxes (the cage).
    /// Render only (inside the unit's own box).</summary>
    static void LowShelfStock(Transform parent, Vector3 at, float yaw, string label, float full, bool forms, bool underSoffit, bool phone, System.Random rng)
    {
        var turn = Quaternion.Euler(0f, yaw, 0f);
        var hasCarton = FrontRoomsKitLibrary.Has("Kit_RecordsCarton");
        var hasForms = FrontRoomsKitLibrary.Has("Kit_FanfoldBox");
        var hasLid = FrontRoomsKitLibrary.Has("Kit_RecordsCarton_LidOff");
        for (var d = 0; d < LowShelfDecks.Length; d++)
        {
            var y = LowShelfDecks[d];
            var top = d == LowShelfDecks.Length - 1;
            var room = top && underSoffit ? LowSoffit - y - .01f : 9f;
            var roll = rng.NextDouble();
            var pick = rng.NextDouble();
            if (roll > full) continue;
            var back = (float)(rng.NextDouble() * .03);
            if (forms && hasForms && room > .29f && pick < .7)
            {
                LowShelfPiece(parent, "Kit_FanfoldBox", at, turn, new Vector3(LowJitter(rng, .1f), y, LowShelfDeckHalf - .229f - back * .2f), LowJitter(rng, 2f), label + " forms " + d, phone);
                continue;
            }
            if (!forms && hasForms && room > .29f && pick < .18)
            {
                LowShelfPiece(parent, "Kit_FanfoldBox", at, turn, new Vector3(LowJitter(rng, .12f), y, LowShelfDeckHalf - .229f - back * .2f), LowJitter(rng, 2f), label + " forms " + d, phone);
                continue;
            }
            if (!hasCarton) continue;
            if (hasLid && pick > .93)
            {
                // the lid set down upside down beside its box (the kit's own pair, the lid on +x): the pair kept between the posts
                LowShelfPiece(parent, "Kit_RecordsCarton_LidOff", at, turn, new Vector3(-.19f + LowJitter(rng, .05f), y, -.025f), LowJitter(rng, 2f), label + " lid off " + d, phone);
                continue;
            }
            var z = LowShelfDeckHalf - .1945f - back;
            if (pick > .55)
            {
                LowShelfPiece(parent, "Kit_RecordsCarton", at, turn, new Vector3(-.21f + LowJitter(rng, .02f), y, z), LowJitter(rng, 2.5f), label + " carton " + d + "a", phone);
                LowShelfPiece(parent, "Kit_RecordsCarton", at, turn, new Vector3(.17f + LowJitter(rng, .02f), y, z - (float)(rng.NextDouble() * .02)), LowJitter(rng, 2.5f), label + " carton " + d + "b", phone);
            }
            else
                LowShelfPiece(parent, "Kit_RecordsCarton", at, turn, new Vector3(LowJitter(rng, .24f), y, z), LowJitter(rng, 3f), label + " carton " + d, phone);
        }
    }

    /// <summary>One piece on a shelf: <paramref name="local"/> in the unit's frame (its front +Z), a small turn of its own; no collider,
    /// and no shadow of its own: it stands in its unit's shadow (the decks and posts cast), and a hundred cartons drawn again into each
    /// of row 4's four shadow maps cost about 400 draws for contact shadows the SSAO already gives.</summary>
    static void LowShelfPiece(Transform parent, string kit, Vector3 unitAt, Quaternion unitTurn, Vector3 local, float yaw, string label, bool phone)
    {
        var go = FrontRoomsKitLibrary.Spawn(kit, parent, unitAt + unitTurn * local, unitTurn * Quaternion.Euler(0f, yaw, 0f), null, false, label, false);
        if (go == null) return;
        var renderers = go.GetComponentsInChildren<Renderer>(true);
        for (var i = 0; i < renderers.Length; i++) renderers[i].shadowCastingMode = ShadowCastingMode.Off;
        if (phone) LowPhoneKit(go);
    }

    // ---------------------------------------------------------------------------------------------------------- receiving
    /// <summary>The right side by the entrance: the load still on its pallet jack (P19: the forks in the pallet's 40 in face, run along
    /// its stringers; the jack's handle toward the main aisle), a tall load against the right wall, the platform truck of cartons, the
    /// carton stacks and plain cartons along the wall, a bundle of flats on the floor by the entrance.</summary>
    static void LowReceiving(Transform dress, bool phone, System.Random rng)
    {
        var rec = new GameObject("low receiving").transform;
        rec.SetParent(dress, false);
        // The jack's forks (its local z -0.95 .. 0.27) centred in the pallet (the load's 48 in along x): the jack turned so its +Z
        // looks down the main aisle's side (-x), 0.34 m short of the pallet's centre.
        var load = new Vector3(2.85f, 0f, 2.55f);
        LowKit(rec, "Kit_PalletLoad_Wrapped", load, LowJitter(rng, 1f), "low load on the jack", true, phone);
        LowKit(rec, "Kit_PalletJack", load - new Vector3(.34f, 0f, 0f), -90f, "low pallet jack", true, phone);
        LowKit(rec, "Kit_PalletLoad_Wrapped_High", new Vector3(SideFace - .53f, 0f, 2.45f), 90f + LowJitter(rng, 1.5f), "low load tall", true, phone);
        LowKit(rec, "Kit_PlatformTruck_Cartons", new Vector3(3.15f, 0f, 5.25f), 180f + LowJitter(rng, 4f), "low platform truck", true, phone);
        LowKit(rec, "Kit_RecordsCarton_Stack5", new Vector3(SideFace - .22f, 0f, 4.15f), 270f + LowJitter(rng, 2f), "low carton stack", true, phone);
        LowKit(rec, "Kit_RecordsCarton_Sagging", new Vector3(SideFace - .21f, 0f, 4.86f), 265f + LowJitter(rng, 2f), "low carton stack sagging", true, phone);
        for (var k = 0; k < 2; k++)
            LowKit(rec, "Kit_RecordsCarton_Plain", new Vector3(SideFace - .26f + LowJitter(rng, .02f), .458f * k, 5.6f + LowJitter(rng, .02f)), 270f + LowJitter(rng, 5f), "low plain carton " + k, false, phone);
        LowSolid(rec, "low plain cartons solid", new Vector3(SideFace - .26f, .458f, 5.6f), new Vector3(.5f, .916f, .5f));
        LowKit(rec, "Kit_RecordsCarton_FlatBundle", new Vector3(3.95f, 0f, .74f), 88f + LowJitter(rng, 3f), "low flats bundle", false, phone);
    }

    // ---------------------------------------------------------------------------------------------------------- the cage
    /// <summary>P20's welded-wire partition across the far right corner (see the class summary): the front (the kits' fronts toward the
    /// entrance) is the 2.5 ft panel, the padlocked 4 ft door hinged on the wall side, the 5 ft panel; the side (fronts toward the main
    /// aisle) two 5 ft panels and a 2.5 ft one; seven posts. Its body colliders run either side of the door; the door is a
    /// FrontRoomsLockedDoor (its own box over the leaf). Stocked inside with forms on two shelving units, a wrapped load, cartons.</summary>
    static void LowCage(Transform dress, bool phone, System.Random rng)
    {
        if (!FrontRoomsKitLibrary.Has("Kit_WireCagePartition_Door") || !FrontRoomsKitLibrary.Has("Kit_WireCagePartition_Panel1520")
            || !FrontRoomsKitLibrary.Has("Kit_WireCagePartition_Panel760") || !FrontRoomsKitLibrary.Has("Kit_WireCagePartition_Post")) return;
        var cage = new GameObject("low cage").transform;
        cage.SetParent(dress, false);
        // the front, from the corner post toward the right wall: 2.5 ft panel, door, 5 ft panel
        var x0 = LowCageX;
        var x1 = x0 + LowCageHalfPanel;
        var x2 = x1 + LowCageDoor;
        var x3 = x2 + LowCagePanel;
        var z0 = LowCageZ;
        var z1 = z0 + LowCagePanel;
        var z2 = z1 + LowCagePanel;
        var z3 = z2 + LowCageHalfPanel;
        const float front = 180f, side = -90f;
        LowKit(cage, "Kit_WireCagePartition_Post", new Vector3(x0, 0f, z0), front, "low cage post corner", false, phone);
        LowKit(cage, "Kit_WireCagePartition_Post", new Vector3(x1, 0f, z0), front, "low cage post latch", false, phone);
        LowKit(cage, "Kit_WireCagePartition_Post", new Vector3(x2, 0f, z0), front, "low cage post hinge", false, phone);
        LowKit(cage, "Kit_WireCagePartition_Post", new Vector3(x3, 0f, z0), front, "low cage post wall", false, phone);
        LowKit(cage, "Kit_WireCagePartition_Panel760", new Vector3((x0 + x1) * .5f, 0f, z0), front, "low cage panel front a", false, phone);
        // yaw 180: the door kit's hinge (its -x) on the wall side post, its hasp and padlock (its +x, +z) at the latch post, toward the
        // entrance and the aisle
        var gate = LowKit(cage, "Kit_WireCagePartition_Door", new Vector3((x1 + x2) * .5f, 0f, z0), front, "low cage gate", false, phone);
        LowKit(cage, "Kit_WireCagePartition_Panel1520", new Vector3((x2 + x3) * .5f, 0f, z0), front, "low cage panel front b", false, phone);
        LowKit(cage, "Kit_WireCagePartition_Post", new Vector3(x0, 0f, z1), side, "low cage post side a", false, phone);
        LowKit(cage, "Kit_WireCagePartition_Post", new Vector3(x0, 0f, z2), side, "low cage post side b", false, phone);
        LowKit(cage, "Kit_WireCagePartition_Post", new Vector3(x0, 0f, z3), side, "low cage post far", false, phone);
        LowKit(cage, "Kit_WireCagePartition_Panel1520", new Vector3(x0, 0f, (z0 + z1) * .5f), side, "low cage panel side a", false, phone);
        LowKit(cage, "Kit_WireCagePartition_Panel1520", new Vector3(x0, 0f, (z1 + z2) * .5f), side, "low cage panel side b", false, phone);
        LowKit(cage, "Kit_WireCagePartition_Panel760", new Vector3(x0, 0f, (z2 + z3) * .5f), side, "low cage panel side c", false, phone);
        // The body's runs (sight still crosses the mesh): the front either side of the door, the side whole. The door: Red
        // 2026-11-12 18:46:29, a door that does not open by default rattles as the keyless basement door (its box 1 mm before the
        // leaf's aisle face, the turn about the kit's hinge anchor, the lock point at its hasp).
        LowSolid(cage, "low cage run front a", new Vector3((x0 + x1) * .5f, LowCageColliderTop * .5f, z0), new Vector3(x1 - x0, LowCageColliderTop, .06f));
        LowSolid(cage, "low cage run front b", new Vector3((x2 + x3) * .5f, LowCageColliderTop * .5f, z0), new Vector3(x3 - x2, LowCageColliderTop, .06f));
        LowSolid(cage, "low cage run side", new Vector3(x0, LowCageColliderTop * .5f, (z0 + z3) * .5f), new Vector3(.06f, LowCageColliderTop, z3 - z0));
        if (gate != null) FrontRoomsLockedDoor.AttachKit(gate, "Kit_WireCagePartition_Door", gate.transform.forward, null, "low cage gate");
        // Inside: two units of forms against the far wall (beyond the bulkhead, under the 2.9 m ceiling), a wrapped load, cartons.
        if (FrontRoomsKitLibrary.Has("Kit_SteelShelving"))
            for (var u = 0; u < 2; u++)
            {
                var at = new Vector3(SideFace - .0125f - LowShelfHalf - 2f * LowShelfHalf * (1 - u), 0f, L - EndFace - .004f - .234f);
                var label = "low cage shelving " + u;
                if (LowKit(cage, "Kit_SteelShelving", at, 180f, label, true, phone) != null)
                    LowShelfStock(cage, at, 180f, label, .9f, true, false, phone, rng);
            }
        LowKit(cage, "Kit_PalletLoad_Wrapped", new Vector3(x0 + 1.07f, 0f, 10.85f), LowJitter(rng, 2f), "low cage load", true, phone);
        LowKit(cage, "Kit_RecordsCarton_Stack5", new Vector3(x3 - .75f, 0f, z0 + .55f), 180f + LowJitter(rng, 3f), "low cage carton stack", true, phone);
        LowKit(cage, "Kit_RecordsCarton_Sagging", new Vector3(SideFace - .3f, 0f, z0 + 1.35f), 200f + LowJitter(rng, 4f), "low cage carton stack sagging", true, phone);
    }

    // ---------------------------------------------------------------------------------------------------------- the back
    /// <summary>The floor machine stored upright against the far wall left of the far door (clear of its leaves' swing), its handle
    /// boxed; plain cartons in the far left corner; two empty pallets stacked in the front left corner (low enough to step on).</summary>
    static void LowBack(Transform dress, bool phone, System.Random rng)
    {
        var back = new GameObject("low back").transform;
        back.SetParent(dress, false);
        var machine = new Vector3(-2.3f, 0f, L - EndFace - .31f);
        if (LowKit(back, "Kit_FloorMachine", machine, 180f + LowJitter(rng, 4f), "low floor machine", true, phone) != null)
            LowSolid(back, "low floor machine solid", machine + new Vector3(0f, .57f, 0f), new Vector3(.54f, 1.14f, .56f));
        for (var k = 0; k < 3; k++)
        {
            var at = k < 2 ? new Vector3(-SideFace + .27f, .458f * k, L - EndFace - .27f) : new Vector3(-SideFace + .79f, 0f, L - EndFace - .26f);
            LowKit(back, "Kit_RecordsCarton_Plain", at + new Vector3(LowJitter(rng, .015f), 0f, LowJitter(rng, .015f)), LowJitter(rng, 6f), "low back carton " + k, false, phone);
        }
        LowSolid(back, "low back cartons solid", new Vector3(-SideFace + .27f, .458f, L - EndFace - .27f), new Vector3(.5f, .916f, .5f));
        LowSolid(back, "low back carton solid", new Vector3(-SideFace + .79f, .229f, L - EndFace - .26f), new Vector3(.5f, .458f, .5f));
        for (var k = 0; k < 2; k++)
            LowKit(back, "Kit_Pallet", new Vector3(-SideFace + 1.08f + LowJitter(rng, .02f), .144f * k, .68f + LowJitter(rng, .02f)), LowJitter(rng, 2.5f), "low empty pallet " + k, k == 0, phone);
        LowSolid(back, "low empty pallets solid", new Vector3(-SideFace + 1.08f, .144f, .68f), new Vector3(1.22f, .288f, 1.02f));
    }

    // ---------------------------------------------------------------------------------------------------------- the lamps
    /// <summary>The ten wraps (LowLampAt): Lo-C's 4 ft wraparound surface-mounted on the soffit (FrontRoomsLampKit's Wrap: one renderer,
    /// the kit's LOD0 on desktop, its phone mesh on phones), a wide downward spot under each ("fluorescent light N": the sound line's
    /// fixture hum finds a tube lamp by name), the dim lamp at the map's Dim level (its Light and its lens).</summary>
    static void LowLamps(FrontRoomsTitleVignette v, Transform t, bool phone)
    {
        var n = LowLampAt.Length;
        Alloc(v, n, false, false);
        v.lensPeaks = new float[n];
        var lamps = new GameObject("low lamps").transform;
        lamps.SetParent(t, false);
        for (var i = 0; i < n; i++)
        {
            var p = LowLampAt[i];
            var frame = new GameObject("low wrap " + i).transform;
            frame.SetParent(lamps, false);
            frame.localPosition = new Vector3(p.x, LowSoffit, p.z);
            var turn = LowLampAlong[i] ? Quaternion.identity : Quaternion.Euler(0f, 90f, 0f);
            v.lens[i] = FrontRoomsLampKit.Build(FrontRoomsLampKit.Family.Wrap, frame, Vector3.zero, turn, "low wrap lens " + i, phone);
            var level = i == LowDimLamp ? LowDimLevel : 1f;
            v.lights[i] = DownLight(frame, "fluorescent light " + i, LowLampDrop, LowWideOuter, LowWideInner, v.lampColor, LowLampIntensity * level, LowLampRange, false);
            v.baseIntensity[i] = LowLampIntensity * level;
            v.lensPeaks[i] = FrontRoomsLampKit.WrapLensPeak * level;
        }
    }

    // ---------------------------------------------------------------------------------------------------------- helpers
    /// <summary>A kit of the library at a place and yaw (its front +Z turned by yaw), its sidecar colliders when asked, no EXAMINE; the
    /// phone tier's form of it (LowPhoneKit).</summary>
    static GameObject LowKit(Transform parent, string kit, Vector3 at, float yaw, string label, bool colliders, bool phone)
    {
        var go = FrontRoomsKitLibrary.Spawn(kit, parent, at, Quaternion.Euler(0f, yaw, 0f), null, colliders, label, false);
        if (go != null && phone) LowPhoneKit(go);
        return go;
    }

    /// <summary>The phone tier (desktop is the reference): the kit starts at LOD1 (its LOD0 renderers off, LOD1 takes their range,
    /// the group's own culls stay), and every material takes its _Phone twin where the surface has one (as the dock's kits).</summary>
    static void LowPhoneKit(GameObject go)
    {
        var group = go.GetComponent<LODGroup>();
        if (group != null)
        {
            var lods = group.GetLODs();
            if (lods.Length >= 2)
            {
                var keep = new LOD[lods.Length - 1];
                keep[0] = new LOD(lods[1].screenRelativeTransitionHeight, lods[1].renderers);
                for (var i = 2; i < lods.Length; i++) keep[i - 1] = lods[i];
                group.SetLODs(keep);
                if (lods[0].renderers != null)
                    for (var i = 0; i < lods[0].renderers.Length; i++)
                        if (lods[0].renderers[i] != null) lods[0].renderers[i].enabled = false;
            }
        }
        var renderers = go.GetComponentsInChildren<Renderer>(true);
        for (var r = 0; r < renderers.Length; r++)
        {
            var mats = renderers[r].sharedMaterials;
            var changed = false;
            for (var i = 0; i < mats.Length; i++)
            {
                var m = mats[i];
                if (m == null || m.name.EndsWith("_Phone", StringComparison.Ordinal)) continue;
                var twin = FrontRoomsSurfaces.TryGet(m.name + "_Phone");
                if (twin == null || twin == m) continue;
                mats[i] = twin;
                changed = true;
            }
            if (changed) renderers[r].sharedMaterials = mats;
        }
    }

    /// <summary>An invisible box the body cannot pass or step onto (a kit with no collider of its own, or one lower than its body).</summary>
    static void LowSolid(Transform parent, string name, Vector3 centre, Vector3 size)
    {
        var go = new GameObject(name);
        go.transform.SetParent(parent, false);
        var c = go.AddComponent<BoxCollider>();
        c.center = centre;
        c.size = size;
    }

    static float LowJitter(System.Random rng, float amount)
    {
        return (float)(rng.NextDouble() * 2.0 - 1.0) * amount;
    }
}
