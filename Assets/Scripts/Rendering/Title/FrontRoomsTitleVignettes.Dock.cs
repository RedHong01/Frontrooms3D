using System;
using System.Collections.Generic;
using UnityEngine;
using UnityEngine.Rendering;

/// <summary>
/// The title stream's loading dock: scene 4's SP5 dock (structures G4-a, P19 structures_dock, as K4 places it in
/// FrontRoomsStructuresRun.BuildDock) as a room of the title's infinite stream (line game visual, stage FAM-DOCK of the
/// title_families workflow, 2026-11-13). Red, this line's chat (plain user turns, verbatim in the staged section
/// title_family_dock.md): 2026-11-13 00:06:36, the computer room first (the recommendation), then 00:06:52, every one of them: all
/// four of scene 4's rooms offered become rooms of the stream (the computer room, the file mezzanine, the training room and this
/// dock), as Red's 2026-11-04 09:13:40 wish asked for the designed rooms in the title's first stream. Research/structures_assets/
/// 60_build.md "Porting the structures upgrades to the game: audit", PA.4 / PA.5 item 3.
///
/// What the room is (room space: x across, z from the entrance door line, y up from the doors' level):
///   - a PLATFORM at the doors' level over the left part of the slot (x -5.62 .. DockFace), door to door: the title camera's axis and
///     the player's walk keep their line on it; steel shelving, two stretch-wrapped pallet loads, a pallet jack, the receiving desk,
///     a hand truck and a stack of empty pallets against the left wall, a third wrapped load staged by the leveler;
///   - a TRUCK WELL on the right (x DockFace .. 5.62, z DockWellZ0 .. DockWellZ1), DockWell (1.20 m, a 48 in dock) below the platform,
///     closed on its ends by two block masses that fill the slot's right corners up to the soffit (an enclosed well: the trucks back
///     in through the outer wall; the platform has no edge but the dock face); its floor sealed concrete with sawcuts and an area
///     drain at the door;
///   - the DOCK FACE (concrete, its galvanised curb angle) with SP5's kits on it: the 6 x 8 ft pit leveler stored flush on the door's
///     axis (its deck in the platform, its 16 in lip on the face), a laminated bumper either side, two wheel chocks hung on the face,
///     the edge guard on the platform (yellow stanchions on 1.1 m centres, chains on snap hooks, the self-closing gate at the leveler)
///     and the swing-arm dock light on its post, its PAR flood aimed into the well;
///   - the 12 x 14 ft COILING DOOR half up on the outer wall (Kit_OverheadCoilingDoor, its bar 1.20 m over the well floor, the hand
///     chain at its far jamb), a bollard in front of each jamb, the CCTV camera on the outer wall looking at it, the front-load
///     dumpster against the well's far mass and a platform truck by the stair; never a way out: the 1.2 m gap under the bar is lower
///     than the player (the curtain's collider stops the body on the well floor);
///   - the AREAWAY behind the door (SP5's yard, cut to what the slot's side can hold): a concrete apron 1.24 m deep closed by block
///     walls, seen only through the gap under the curtain, lit by SP5's two HPS wall packs low on its side walls (shadowed at full
///     strength, so the outer wall and the curtain stop every ray but the gap's): the sodium slot under the door and its spill on the
///     well floor (SP5's "brightest thing in the dock", 63 Q3). Nothing of the dock passes x DockYardX1: once Space is pressed the
///     map is built round the stream rooms, and its start area's side walls stand on the cell lines 7.5 m either side of the
///     stream's centreline (FrontRooms3DGame.StartAreaHalfCells 2, walls 0.16 m thick, faces at 7.42). A yard beyond them stood in
///     the maze's cells, and its sodium heads, shadowed by the map's wall, left the well dark from Space on;
///   - one way down: a concrete STAIR of DockRisers risers 0.15 / 0.30 along the well's near mass (SP5 has two), steel nosings, a
///     pipe rail on its open side.
/// Fitted to the stream's 12 x 11.5 x 2.9 m slot (said plainly, against SP5's 9 x 12 m dock with its 4.2 / 5.4 m clear heights):
/// the platform keeps the doors' level and the slot's 2.9 m ceiling (SP5: 4.2 m over the platform), the well is 3.92 m deep from the
/// face (SP5's bay: 6.0 m) and 8 m along it, so a truck's tail, not a whole truck, would stand in it; the door's head, its hood and
/// its hoist case are above the slot's soffit (the curtain and its guides run up into it, the hand chain hangs out of it); one stair,
/// not SP5's two; SP5's yard and its ramp are cut to the areaway (1.24 m to its far wall, inside the map's start-area wall); the
/// receiving desk stands by the wall, not at the face.
/// Lamps (12, the stream's channel count, in this order): DockStripCount Run! B strips (SP5's dock strips, x1.0, their soffit halos,
/// the red tube's coating armed), the dock light's PAR38 flood (DockFloodLamp) and the two sodium wall packs outside
/// (DockSodiumFirst, shadowed: the slot under the curtain is the only way their light gets in). Every lamp is a stream channel: the
/// stream strikes, dims, kills and fades them with the room. DockLampDeal is the room's deal on top of the stream's (FAM-INTEGRATE
/// calls it from ConfigureVignetteLamps): the strips strike with at most DockStripFlicks flick, the PAR comes up on its filament
/// with no flick and never sways, the sodium heads are burning on their photocell when the door shows them (no flick, no sway, never
/// dealt dead). Their restrike (HpsTick: out on a dip, cool, pink-violet, mercury blue, sodium) belongs to the Relay's warning,
/// which the title never plays.
/// The family is found by name (DockFamilyName) so this file compiles on a stream whose TitleFamily has no Dock yet; Available and
/// Build take DockAvailable and Dock when FAM-INTEGRATE adds the member. Everything is render only but the platform's, the well's,
/// the masses', the stair's and the guards' colliders, the kits' own boxes and two solid boxes over kits whose own are low steps (the
/// platform truck's deck, the empty pallets): the body walks the platform and the well, takes the stair, stops at every piece of
/// furniture, the edge guard, the gate and the curtain, and climbs onto nothing. ASCII only, no tuples; every name here begins with Dock.
/// </summary>
public static partial class FrontRoomsTitleVignettes
{
    // ---------------------------------------------------------------------------------------------------------- the plan
    /// <summary>The TitleFamily member this room stands for, by name (the enum gets it with the programmes).</summary>
    public const string DockFamilyName = "Dock";
    /// <summary>The platform's edge (x; the platform is x &lt; DockFace at y 0) and the dock face's concrete skin in front of it.</summary>
    public const float DockFace = 1.70f, DockFaceSkin = .02f;
    /// <summary>The well's floor (a 48 in dock) and its ends, the block masses' faces (z).</summary>
    public const float DockWell = -1.20f, DockWellZ0 = 2.0f, DockWellZ1 = 10.0f;
    /// <summary>The coiling door's centre on the outer wall and the leveler's axis (z); half its 12 ft opening (the curtain 3.658 m).</summary>
    public const float DockDoorZ = 6.0f, DockDoorHalf = 1.829f;
    /// <summary>The edge guard's stanchion axes (x, 0.12 m behind the face as SP5) and their places along the face (z): 1.1 m centres,
    /// the gate hung on DockGateStanchion and shut on the next, over the leveler.</summary>
    public const float DockGuardX = 1.60f;
    public static readonly float[] DockStanchionZ = { 3.2f, 4.3f, 5.4f, 6.6f, 7.7f, 8.8f, 9.9f };
    public const int DockGateStanchion = 2;
    /// <summary>The stair along the near mass (z DockWellZ0 .. DockStairZ1), down from the face toward the outer wall.</summary>
    public const float DockStairZ1 = 3.2f, DockRiser = .15f, DockTread = .30f;
    public const int DockRisers = 8;
    /// <summary>The stair's foot (x): the last nosing, where the last riser meets the well's floor.</summary>
    public const float DockStairFoot = DockFace + (DockRisers - 1) * DockTread;
    /// <summary>The dock light's post (0.22 m behind the face, as SP5), between two stanchions.</summary>
    public const float DockPostX = 1.50f, DockPostZ = 7.15f;
    /// <summary>The areaway behind the door: its side walls' faces (z), its far wall's face (x, the apron's end) and the far wall's
    /// back (x): the dock's outermost point, 0.08 m short of the map's start-area side wall (its face at 7.42 once the run starts).</summary>
    public const float DockYardZ0 = 3.5f, DockYardZ1 = 8.5f, DockApronX = 7.12f, DockYardX1 = 7.34f;
    /// <summary>The sodium wall packs low on the areaway's side walls (x, y): 2.05 m over the apron and 1.02 m out from the outer
    /// wall, so the ray under the wall's foot reaches 1.2 m into the well (SP5's spill under its door).</summary>
    public const float DockSodiumX = 6.9f, DockSodiumY = .85f;

    // ---------------------------------------------------------------------------------------------------------- the lamps
    /// <summary>The lamps in channel order: strips 0..DockStripCount-1, the PAR flood, the two sodium heads.</summary>
    public const int DockStripCount = 9, DockFloodLamp = 9, DockSodiumFirst = 10, DockLampCount = 12;
    /// <summary>The strips (x, z): the walk line, the storage side, the well (each a strip along z, on the soffit).</summary>
    public static readonly Vector2[] DockStripAt =
    {
        new Vector2(0f, 2f), new Vector2(0f, 6f), new Vector2(0f, 10f),
        new Vector2(-3.4f, 2f), new Vector2(-3.4f, 6f), new Vector2(-3.4f, 10f),
        new Vector2(3.67f, 3.4f), new Vector2(3.67f, 6f), new Vector2(3.67f, 8.6f),
    };
    /// <summary>Lamp outputs (static so a tool may set them before the bank is built; the game never changes them): SP5's numbers
    /// (the dock's R-B strips at x1.0, range 14 over the bay; the dock light 4 / 10). The sodium heads 100 / 8: SP5's 240 / 16 lit
    /// the spill from 6.2 m, the areaway's heads stand 3.6 m from it (the same light on the well floor).</summary>
    public static float DockStripIntensity = 5.5f, DockStripRange = 10f, DockWellStripRange = 14f;
    public static float DockFloodIntensity = 4f, DockFloodRange = 10f;
    public static float DockSodiumIntensity = 100f, DockSodiumRange = 8f;
    /// <summary>How many strips may cast a tight row-4 shadow (the one over the most furniture); the flood and the sodium heads cast
    /// theirs (the sodium heads must: unshadowed, they would light the well through the outer wall).</summary>
    public const int DockStripShadows = 1;
    /// <summary>The most flicks a strip strikes with (DockLampDeal; the waiting room's photosafety cap, StrikeCapped).</summary>
    public const int DockStripFlicks = 1;
    /// <summary>The dealt odds (strips only: DockLampDeal keeps the PAR from swaying and the sodium heads from failing).</summary>
    public const float DockDeadChance = .05f, DockUnstableChance = .10f;
    static readonly Color DockStripColour = new Color(.90f, .95f, 1f);      // Run! B's tubes (RunTint)
    static readonly Color DockFloodColour = new Color(1f, .95f, .85f);      // SP5's dock light
    static readonly Color DockRedTube = new Color(.40f, .045f, .05f);       // the red tube's coating, armed (FrontRoomsRunRig)
    const float DockStripLensPeak = 2.6f;

    /// <summary>The TitleFamily named DockFamilyName, Level0 while the enum has no such member (a tool builds it then).</summary>
    public static FrontRoomsRoomStream.TitleFamily DockFamily
    {
        get
        {
            FrontRoomsRoomStream.TitleFamily f;
            return Enum.TryParse(DockFamilyName, false, out f) ? f : FrontRoomsRoomStream.TitleFamily.Level0;
        }
    }

    /// <summary>True when the dock can be built in this project (SP5's kits, the strip and the Run! B block): Available returns this.</summary>
    public static bool DockAvailable()
    {
        return FrontRoomsKitLibrary.Has("Kit_OverheadCoilingDoor") && FrontRoomsKitLibrary.Has("Kit_DockLeveler")
            && FrontRoomsLampKit.Available(FrontRoomsLampKit.Family.Strip) && FrontRoomsSurfaces.TryGet("RunB_BlockUpper") != null;
    }

    // ---------------------------------------------------------------------------------------------------------- the room
    static FrontRoomsTitleVignette Dock(Transform bank, int seed)
    {
        var v = Begin(DockFamily, bank, "Loading dock SP5");
        var t = v.root.transform;
        var phone = Phone;
        var rng = new System.Random(seed);
        var upper = DockSurface("RunB_BlockUpper", phone, new Color(.85f, .84f, .80f));
        var lower = DockSurface("RunB_BlockLower", phone, new Color(.56f, .58f, .55f));
        var deck = DockSurface("RunB_Floor", phone, new Color(.62f, .61f, .58f));
        var soffit = DockSurface("RunB_Soffit", phone, new Color(.27f, .27f, .25f));
        var cove = DockSurface("RunB_Cove", phone, new Color(.20f, .20f, .18f));
        var galv = DockSurface("RunB_GalvSteel", phone, new Color(.60f, .61f, .60f));
        var paint = DockSurface("Painted_Metal", phone, new Color(.42f, .41f, .38f));
        var nosing = DockSurface("Prop_SteelBlack", phone, new Color(.08f, .08f, .08f));
        var cut = DockSurface("Plenum_Dark", phone, new Color(.06f, .06f, .05f));
        // SP5's sealed concrete (its stand-in's real surface in NEW, Stair_Fill) without the stairwell's own-lights cut-off: the
        // dock's lamps reach 10-16 m
        var concrete = FrontRoomsStructuresAssets.SceneLit(DockSurface("Stair_Fill", phone, new Color(.74f, .74f, .72f)));

        // The slot's shell while the dock stands in it: Run! B's upper block on its walls and door walls, SP5's dark soffit, no carpet
        // (the platform and the well are laid here), no raised rails (the dock's walls take Run! B's lower tone and cove).
        v.wall = upper;
        v.floor = null;
        v.ceiling = soffit;
        v.hideShellFloor = true;
        v.hideBaseboards = true;
        v.reflectionZone = "Level0";
        v.deadChance = DockDeadChance;
        v.unstableChance = DockUnstableChance;

        DockShell(t, upper, lower, deck, concrete, cove, galv, cut);
        DockStair(t, concrete, nosing, paint);
        DockYard(t, lower, concrete, cut);
        var dress = new GameObject("dock dress").transform;
        dress.SetParent(t, false);
        DockFaceKits(dress, phone);
        DockWellKits(dress, phone, rng);
        DockPlatformKits(dress, phone, rng);
        DockLamps(v, t, phone);
        // Row 4: one strip over the most furniture casts, tight; the flood and the sodium heads cast theirs (DockLamps).
        v.occluders = Occluders(t, dress);
        DockStripShadowRoles(v, t, phone);
        Grade(t, "Run_B", new Vector3(0f, (H + DockWell) * .5f, L * .5f), new Vector3(SideFace * 2f, H - DockWell, L - .3f), 1f);
        return v;
    }

    // ---------------------------------------------------------------------------------------------------------- the shell
    static void DockShell(Transform t, Material upper, Material lower, Material deck, Material concrete, Material cove, Material galv, Material cut)
    {
        var shell = new GameObject("dock shell").transform;
        shell.SetParent(t, false);
        var off = ShadowCastingMode.Off;
        var on = ShadowCastingMode.On;
        // The platform: the doors' level from the left wall to the face, door line to door line (2 cm into the next rooms' decks).
        DockBox(shell, "dock platform deck", -SideFace - .08f, DockFace, -.24f, 0f, -.02f, L + .02f, deck, true, on);
        // The dock face along the well (the stair has its own risers), its curb angle stopped either side of the leveler's lip hinge.
        var face = DockFace + DockFaceSkin;
        DockBox(shell, "dock face", DockFace, face, DockWell, 0f, DockStairZ1, DockWellZ1, concrete, true, on);
        DockBox(shell, "dock curb angle a", DockFace - .06f, face + .005f, -.065f, .005f, DockStairZ1, DockDoorZ - .91f, galv, false, off);
        DockBox(shell, "dock curb angle b", DockFace - .06f, face + .005f, -.065f, .005f, DockDoorZ + .91f, DockWellZ1, galv, false, off);
        // The well's floor, out under the door to the outer wall's far face.
        DockBox(shell, "dock well base", face, SideFace + .26f, DockWell - .25f, DockWell, DockWellZ0, DockWellZ1, concrete, true, on);
        // The two block masses that close the well's ends and fill the slot's right corners, floor of the well to the soffit.
        DockBox(shell, "dock mass near", DockFace, SideFace + .08f, DockWell, H + .02f, EndFace, DockWellZ0, upper, true, on);
        DockBox(shell, "dock mass far", DockFace, SideFace + .08f, DockWell, H + .02f, DockWellZ1, L - EndFace, upper, true, on);
        // The outer wall under the slot's (y 0 down to the well), open for the coiling door.
        var d0 = DockDoorZ - DockDoorHalf;
        var d1 = DockDoorZ + DockDoorHalf;
        DockBox(shell, "dock outer lower near", SideFace, SideFace + .26f, DockWell, 0f, DockWellZ0, d0, lower, true, on);
        DockBox(shell, "dock outer lower far", SideFace, SideFace + .26f, DockWell, 0f, d1, DockWellZ1, lower, true, on);
        // Run! B's lower tone (1.2 m over each level, SP5's paint line) and its cove: the platform's faces at y 0, the well's at its floor.
        const float Band = 1.2f, Skin = .002f, CoveH = .102f, CoveT = .003f;
        var zLen = L - 2f * EndFace;
        DockBox(shell, "dock band left", -SideFace, -SideFace + Skin, 0f, Band, EndFace, L - EndFace, lower, false, off);
        DockBox(shell, "dock cove left", -SideFace, -SideFace + CoveT, 0f, CoveH, EndFace, EndFace + zLen, cove, false, off);
        var casing = DoorCasingHalf;
        for (var e = 0; e < 2; e++)
        {
            var z0 = e == 0 ? EndFace + .005f : L - EndFace - .005f - Skin;
            var zc = e == 0 ? EndFace + .005f : L - EndFace - .005f - CoveT;
            DockBox(shell, "dock band end " + e + " left", -SideFace, -casing, 0f, Band, z0, z0 + Skin, lower, false, off);
            DockBox(shell, "dock band end " + e + " right", casing, DockFace, 0f, Band, z0, z0 + Skin, lower, false, off);
            DockBox(shell, "dock cove end " + e + " left", -SideFace, -casing, 0f, CoveH, zc, zc + CoveT, cove, false, off);
            DockBox(shell, "dock cove end " + e + " right", casing, DockFace, 0f, CoveH, zc, zc + CoveT, cove, false, off);
        }
        for (var m = 0; m < 2; m++)
        {
            float za = m == 0 ? EndFace : DockWellZ1, zb = m == 0 ? DockWellZ0 : L - EndFace;
            DockBox(shell, "dock band mass " + m, DockFace - Skin, DockFace, 0f, Band, za, zb, lower, false, off);
            DockBox(shell, "dock cove mass " + m, DockFace - CoveT, DockFace, 0f, CoveH, za, zb, cove, false, off);
            // the well's faces of the masses: lower tone from the well floor to the platform's level, the cove at their feet
            var zf = m == 0 ? DockWellZ0 : DockWellZ1 - Skin;
            var zfc = m == 0 ? DockWellZ0 : DockWellZ1 - CoveT;
            DockBox(shell, "dock band well " + m, face, SideFace, DockWell, 0f, zf, zf + Skin, lower, false, off);
            DockBox(shell, "dock cove well " + m, m == 0 ? DockStairFoot : face, SideFace, DockWell, DockWell + CoveH, zfc, zfc + CoveT, cove, false, off);
        }
        DockBox(shell, "dock cove outer near", SideFace - CoveT, SideFace, DockWell, DockWell + CoveH, DockWellZ0, d0, cove, false, off);
        DockBox(shell, "dock cove outer far", SideFace - CoveT, SideFace, DockWell, DockWell + CoveH, d1, DockWellZ1, cove, false, off);
        // The well slab's sawcuts (5 mm, render only), as SP5's bay: one along the well, one across it on the door's axis.
        DockBox(shell, "dock sawcut along", 3.665f, 3.67f, DockWell, DockWell + .002f, DockWellZ0 + .05f, DockWellZ1 - .05f, cut, false, off);
        DockBox(shell, "dock sawcut across", face + .05f, SideFace + .2f, DockWell, DockWell + .002f, DockDoorZ - .0025f, DockDoorZ + .0025f, cut, false, off);
    }

    // ---------------------------------------------------------------------------------------------------------- the stair
    /// <summary>One way down: DockRisers risers along the near mass, from the face toward the outer wall; concrete steps (their
    /// colliders), a steel nosing on every nose, a pipe rail on the open side (its collider a box over each tread, 1.07 m tall).</summary>
    static void DockStair(Transform t, Material concrete, Material nosing, Material paint)
    {
        var stair = new GameObject("dock stair").transform;
        stair.SetParent(t, false);
        const float RailZ = DockStairZ1 - .03f, RailH = 1.07f, Post = .042f;
        var treads = DockRisers - 1;
        for (var k = 1; k <= treads; k++)
        {
            var x0 = DockFace + DockTread * (k - 1);
            DockBox(stair, "dock stair step " + k, x0, x0 + DockTread, DockWell, -DockRiser * k, DockWellZ0, DockStairZ1, concrete, true, ShadowCastingMode.On);
        }
        for (var k = 0; k <= treads; k++)
        {
            var x = DockFace + DockTread * k;
            var y = -DockRiser * k;
            DockBox(stair, "dock stair nosing " + k, x - .045f, x + .002f, y - .028f, y + .002f, DockWellZ0, DockStairZ1, nosing, false, ShadowCastingMode.Off);
            // the rail's collider over this tread (the deck's edge for k 0): nobody steps off the open side into the well
            var c = new GameObject("dock stair guard " + k);
            c.transform.SetParent(stair, false);
            var box = c.AddComponent<BoxCollider>();
            var xa = k == 0 ? DockFace - .02f : x - DockTread;
            box.center = new Vector3((xa + x) * .5f + (k == 0 ? .01f : 0f), y + RailH * .5f, DockStairZ1);
            box.size = new Vector3(k == 0 ? .04f : DockTread + .02f, RailH, .06f);
        }
        // the rail: posts at the top, the middle and the foot on the nosing line, a top rail and a mid rail along its slope
        var foot = DockStairFoot;
        var posts = new[] { DockFace + .12f, (DockFace + foot) * .5f, foot - .04f };
        for (var i = 0; i < posts.Length; i++)
        {
            var y = -(posts[i] - DockFace) * (DockRiser / DockTread);
            DockBox(stair, "dock stair post " + i, posts[i] - Post * .5f, posts[i] + Post * .5f, y, y + RailH, RailZ - Post * .5f, RailZ + Post * .5f, paint, false, ShadowCastingMode.On);
        }
        var a = new Vector3(DockFace, RailH, RailZ);
        var b = new Vector3(foot, -DockRiser * treads + RailH, RailZ);
        DockBar(stair, "dock stair top rail", a, b, .048f, paint);
        DockBar(stair, "dock stair mid rail", a - Vector3.up * .53f, b - Vector3.up * .53f, .034f, paint);
    }

    // ---------------------------------------------------------------------------------------------------------- the areaway
    /// <summary>SP5's outside, cut to what the slot's side holds (see the class summary): a concrete apron at the well's level out to
    /// DockApronX, closed on three sides by block walls (Run! B's lower tone, as SP5's retaining walls) up to the slot's height, the
    /// apron's sawcut on the door's axis. Seen only through the gap under the curtain; no colliders (out of reach). The walls cast,
    /// so the sodium heads' light stays in the areaway (from Space on the map's start-area wall stands 0.08 m behind the far wall,
    /// the maze's cells behind it).</summary>
    static void DockYard(Transform t, Material lower, Material concrete, Material cut)
    {
        var yard = new GameObject("dock yard").transform;
        yard.SetParent(t, false);
        var x0 = SideFace + .26f;
        const float Wall = .22f;
        var on = ShadowCastingMode.On;
        DockBox(yard, "dock yard apron", x0, DockApronX, DockWell - .25f, DockWell, DockYardZ0, DockYardZ1, concrete, false, ShadowCastingMode.Off);
        DockBox(yard, "dock yard wall near", x0, DockYardX1, DockWell - .25f, H, DockYardZ0 - Wall, DockYardZ0, lower, false, on);
        DockBox(yard, "dock yard wall far", x0, DockYardX1, DockWell - .25f, H, DockYardZ1, DockYardZ1 + Wall, lower, false, on);
        DockBox(yard, "dock yard wall end", DockApronX, DockYardX1, DockWell - .25f, H, DockYardZ0, DockYardZ1, lower, false, on);
        DockBox(yard, "dock yard sawcut", x0 + .05f, DockApronX - .05f, DockWell, DockWell + .002f, DockDoorZ - .0025f, DockDoorZ + .0025f, cut, false, ShadowCastingMode.Off);
    }

    // ---------------------------------------------------------------------------------------------------------- the kits
    /// <summary>SP5's dock face (G4a.2, as K4 places them): the leveler on the door's axis, the bumpers and hung chocks, the edge guard
    /// with its gate (the stanchions' run colliders as SP5's), the dock light's post.</summary>
    static void DockFaceKits(Transform dress, bool phone)
    {
        var face = DockFace + DockFaceSkin;
        DockKit(dress, "Kit_DockLeveler", new Vector3(face, 0f, DockDoorZ), 90f, "dock leveler", false, phone);
        DockKit(dress, "Kit_DockBumper", new Vector3(face, -.70f, DockDoorZ - 1.2f), 90f, "dock bumper near", true, phone);
        DockKit(dress, "Kit_DockBumper", new Vector3(face, -.70f, DockDoorZ + 1.2f), 90f, "dock bumper far", true, phone);
        DockKit(dress, "Kit_WheelChock_Hung", new Vector3(face, -.25f, DockDoorZ - 1.9f), 90f, "dock chock near", false, phone);
        DockKit(dress, "Kit_WheelChock_Hung", new Vector3(face, -.25f, DockDoorZ + 1.9f), 90f, "dock chock far", false, phone);
        for (var k = 0; k < DockStanchionZ.Length; k++)
            DockKit(dress, "Kit_DockEdgeGuard_Stanchion", new Vector3(DockGuardX, 0f, DockStanchionZ[k]), -90f, "dock guard stanchion " + k, false, phone);
        for (var k = 0; k + 1 < DockStanchionZ.Length; k++)
        {
            if (k == DockGateStanchion) continue;
            var za = DockStanchionZ[k];
            var zb = DockStanchionZ[k + 1];
            DockKit(dress, zb - za > 1.25f ? "Kit_DockEdgeGuard_Chain_1400" : "Kit_DockEdgeGuard_Chain_1100", new Vector3(DockGuardX, 1f, (za + zb) * .5f), -90f, "dock guard chain " + k, false, phone);
        }
        DockKit(dress, "Kit_DockEdgeGuard_Gate", new Vector3(DockGuardX, 0f, DockStanchionZ[DockGateStanchion]), -90f, "dock guard gate", true, phone);
        DockGuardRun(dress, "dock guard run near", DockStanchionZ[0], DockStanchionZ[DockGateStanchion]);
        DockGuardRun(dress, "dock guard run far", DockStanchionZ[DockGateStanchion + 1], DockWellZ1);
        DockKit(dress, "Kit_DockLightPost", new Vector3(DockPostX, 0f, DockPostZ), 90f, "dock light post", true, phone);
    }

    /// <summary>The well: the coiling door half up (its curtain's collider), the bollards at its jambs, the CCTV, the dumpster, the
    /// platform truck (its load drawn from the seed), the area drain.</summary>
    static void DockWellKits(Transform dress, bool phone, System.Random rng)
    {
        DockKit(dress, "Kit_OverheadCoilingDoor", new Vector3(SideFace, DockWell, DockDoorZ), -90f, "dock coiling door", true, phone);
        DockKit(dress, "Kit_Bollard", new Vector3(SideFace - .22f, DockWell, DockDoorZ - DockDoorHalf - .22f), 0f, "dock bollard near", true, phone);
        DockKit(dress, "Kit_Bollard", new Vector3(SideFace - .22f, DockWell, DockDoorZ + DockDoorHalf + .22f), 0f, "dock bollard far", true, phone);
        DockKit(dress, "Kit_CCTVCamera", new Vector3(SideFace - .001f, 2.15f, DockWellZ0 + .75f), -90f, "dock cctv", false, phone);
        DockKit(dress, "Kit_DumpsterFrontLoad", new Vector3(3.67f, DockWell, DockWellZ1 - .89f), 180f, "dock dumpster", true, phone);
        var trucks = new[] { "Kit_PlatformTruck_Cartons", "Kit_PlatformTruck_Pads", "Kit_PlatformTruck" };
        var truck = trucks[rng.Next(trucks.Length)];
        if (!FrontRoomsKitLibrary.Has(truck)) truck = "Kit_PlatformTruck";
        DockKit(dress, truck, new Vector3(4.0f, DockWell, 4.6f), DockJitter(rng, 3f), "dock platform truck", true, phone);
        DockSolid(dress, "dock platform truck solid", new Vector3(4.0f, DockWell + .3f, 4.6f), new Vector3(.82f, .6f, 1.26f));
        if (FrontRoomsKitLibrary.Has("Kit_FloorDrain"))
            DockKit(dress, "Kit_FloorDrain", new Vector3(4.65f, DockWell + .001f, DockDoorZ), 0f, "dock area drain", false, phone);
    }

    /// <summary>The platform's stock along the left wall and one load staged by the leveler; the walk line (x -1.0 .. 1.3) stays clear.</summary>
    static void DockPlatformKits(Transform dress, bool phone, System.Random rng)
    {
        DockKit(dress, "Kit_SteelShelving", new Vector3(-SideFace + .245f, 0f, 1.0f), 90f, "dock shelving", true, phone);
        DockKit(dress, "Kit_PalletLoad_Wrapped_High", new Vector3(-SideFace + .54f, 0f, 2.3f), 90f, "dock load high", true, phone);
        DockKit(dress, "Kit_PalletLoad_Wrapped", new Vector3(-SideFace + .54f, 0f, 3.62f), 90f + DockJitter(rng, 2f), "dock load", true, phone);
        DockKit(dress, "Kit_PalletJack", new Vector3(-3.4f, 0f, 5.3f), 30f + DockJitter(rng, 6f), "dock pallet jack", true, phone);
        DockKit(dress, "Kit_ReceivingDesk", new Vector3(-SideFace + .325f, 0f, 7.2f), 90f, "dock receiving desk", true, phone);
        DockKit(dress, "Kit_PalletLoad_Wrapped", new Vector3(-1.85f, 0f, 8.6f), 90f + DockJitter(rng, 3f), "dock load staged", true, phone);
        DockKit(dress, "Kit_HandTruck_Cartons", new Vector3(-4.6f, 0f, 9.6f), 200f + DockJitter(rng, 10f), "dock hand truck", true, phone);
        for (var k = 0; k < 3; k++)
            DockKit(dress, "Kit_Pallet", new Vector3(-SideFace + .62f, .144f * k, 11.2f), DockJitter(rng, 2f), "dock empty pallet " + k, true, phone);
        DockSolid(dress, "dock empty pallets solid", new Vector3(-SideFace + .62f, .216f, 11.2f), new Vector3(1.24f, .432f, 1.04f));
    }

    // ---------------------------------------------------------------------------------------------------------- the lamps
    /// <summary>The twelve lamps (see the class summary): R-B strips with their halos and red tubes, the dock light's PAR on its arm,
    /// the two HPS wall packs on the areaway's side walls; each lens with its own colour and peak.</summary>
    static void DockLamps(FrontRoomsTitleVignette v, Transform t, bool phone)
    {
        v.ownLamps = true;
        v.keepSlotFixtures = false;
        v.secondDrive = FrontRoomsTitleVignette.SecondDrive.RedTube;
        v.lampColor = DockStripColour;
        v.lensColor = DockStripColour;
        v.lensPeak = DockStripLensPeak;
        v.secondColor = DockRedTube;
        v.chase = false;
        Alloc(v, DockLampCount, true, true);
        v.lensColors = new Color[DockLampCount];
        v.lensPeaks = new float[DockLampCount];
        var lamps = new GameObject("dock lamps").transform;
        lamps.SetParent(t, false);
        var stripPhone = phone || FrontRoomsRunRig.WebGLTier;
        var halo = FrontRoomsRunRig.CreateHaloMaterial(new Color(.45f, .47f, .50f));
        for (var i = 0; i < DockStripCount; i++)
        {
            var p = DockStripAt[i];
            var frame = new GameObject("dock strip " + i).transform;
            frame.SetParent(lamps, false);
            frame.localPosition = new Vector3(p.x, H, p.y);
            MeshRenderer red;
            v.lens[i] = FrontRoomsLampKit.Build(FrontRoomsLampKit.Family.Strip, frame, Vector3.zero, Quaternion.identity, "dock strip tubes " + i, stripPhone, out red);
            v.second[i] = red;
            // "fluorescent light N": the sound line's fixture hum finds a tube lamp by name (as the Office's and Low's)
            v.lights[i] = DownLight(frame, "fluorescent light " + i, .092f, 172f, 124f, DockStripColour, DockStripIntensity, p.x > DockFace ? DockWellStripRange : DockStripRange, false);
            v.baseIntensity[i] = DockStripIntensity;
            v.halo[i] = FrontRoomsRunRig.BuildHalo(frame, new Vector3(0f, -.003f, 0f), halo);
            v.lensColors[i] = DockStripColour;
            v.lensPeaks[i] = DockStripLensPeak;
        }
        // The dock light (Kit_DockLightArm on the post's arm_mount, 2.40 m up its well-side face; the arm swung 40 degrees toward
        // the leveler; the PAR's flood along the post's +Z into the well, 25 degrees down: SP5's layout turned to face the well).
        var arm = Quaternion.Euler(0f, 90f, 0f);
        var post = new Vector3(DockPostX, 0f, DockPostZ);
        var mount = post + arm * new Vector3(0f, 2.4f, .0572f);
        v.lens[DockFloodLamp] = FrontRoomsLampKit.Build(FrontRoomsLampKit.Family.DockArm, lamps, mount, arm, "dock flood lens", phone);
        var flood = SpotLight(lamps, "dock flood light", mount + arm * new Vector3(.653f, -.118f, .993f),
            Quaternion.LookRotation(arm * new Vector3(0f, -.4226f, .9063f), Vector3.up), 60f, 40f, DockFloodColour, DockFloodIntensity, DockFloodRange);
        DockShadowed(flood, !phone, 1f);   // a wall stops it (at .92 8 % passed: Lighting's title batch, as V2 / W4 for the stream's lamps)
        v.lights[DockFloodLamp] = flood;
        v.baseIntensity[DockFloodLamp] = DockFloodIntensity;
        v.lensColors[DockFloodLamp] = DockFloodColour;
        v.lensPeaks[DockFloodLamp] = FrontRoomsLampKit.DockArmLensPeak;
        // The sodium heads (Kit_WallPackHPS) low on the areaway's side walls, facing across it, aimed at the gap under the curtain
        // (SP5's aim turned to the door); always shadowed: the slot under the curtain clips their spill on the well floor.
        for (var s = 0; s < 2; s++)
        {
            var i = DockSodiumFirst + s;
            var wall = s == 0 ? DockYardZ0 : DockYardZ1;
            var faceRot = s == 0 ? Quaternion.identity : Quaternion.Euler(0f, 180f, 0f);
            var at = new Vector3(DockSodiumX, DockSodiumY, wall);
            v.lens[i] = FrontRoomsLampKit.Build(FrontRoomsLampKit.Family.WallPack, lamps, at, faceRot, "dock sodium refractor " + s, phone);
            // from the light (0.15 m off the wall) to the gap's middle in the door's plane
            var aim = new Vector3(-1.15f, -1.42f, s == 0 ? 2.35f : -2.35f);
            var head = SpotLight(lamps, "sodium light " + s, at + faceRot * new Vector3(0f, -.03f, .15f), Quaternion.LookRotation(aim.normalized, Vector3.up),
                90f, 60f, FrontRoomsLampKit.HpsSodium, DockSodiumIntensity, DockSodiumRange);
            // full strength: at the game's 0.92, 8 % of a 240 head came through the outer wall and tinted the well's upper walls
            DockShadowed(head, true, 1f);
            v.lights[i] = head;
            v.baseIntensity[i] = DockSodiumIntensity;
            v.lensColors[i] = FrontRoomsLampKit.HpsSodium;
            v.lensPeaks[i] = FrontRoomsLampKit.WallPackLensPeak;
        }
    }

    /// <summary>Row 4 for the strips: the one over the most furniture casts, as a tight cone (none on the phone tier); the others light
    /// unshadowed at the strip's wide cone. The flood (desktop) and the two sodium heads cast theirs (DockLamps).</summary>
    static void DockStripShadowRoles(FrontRoomsTitleVignette v, Transform t, bool phone)
    {
        var at = new Vector3[DockStripCount];
        for (var i = 0; i < DockStripCount; i++)
            at[i] = v.lights[i] != null ? v.lights[i].transform.position - t.position : new Vector3(0f, -100f, 0f);
        var picks = phone || !FrontRoomsRoomStream.FamilyShadows ? new int[0] : PickShadowLamps(at, v.occluders, DockStripShadows);
        v.shadowCount = 0;
        for (var i = 0; i < DockStripCount; i++)
        {
            var tight = Array.IndexOf(picks, i) >= 0;
            SetShadowRole(v.lights[i], tight, 172f, 124f, DockStripAt[i].x > DockFace ? DockWellStripRange : DockStripRange);
            if (tight) v.shadowCount++;
        }
        for (var i = DockStripCount; i < DockLampCount; i++)
            if (v.lights[i] != null && v.lights[i].shadows != LightShadows.None) v.shadowCount++;
    }

    /// <summary>The dock's deal on top of the stream's (FAM-INTEGRATE: ConfigureVignetteLamps calls it for the dock and returns; the
    /// arrays are the slot's lampFlickerCount, lampDelay, lampRevealSeconds, lampDead and lampUnstable). Strips: their own strike, at
    /// most DockStripFlicks flick. The PAR flood: a filament (no ballast): no flick, up in 0.25 s, never sways, dead as dealt. The
    /// sodium heads: burning on their photocell when the door shows them: no delay, no flick, up in 0.3 s (the door's reveal, not a
    /// warm-up), never sway, never dealt dead.</summary>
    public static void DockLampDeal(FrontRoomsTitleVignette v, int[] flicks, float[] delay, float[] rise, bool[] dead, bool[] unstable)
    {
        if (v == null || flicks == null || delay == null || rise == null || dead == null || unstable == null) return;
        var n = Mathf.Min(Mathf.Min(v.Count, flicks.Length), Mathf.Min(Mathf.Min(delay.Length, rise.Length), Mathf.Min(dead.Length, unstable.Length)));
        for (var i = 0; i < n; i++)
        {
            if (i < DockStripCount)
            {
                if (flicks[i] > DockStripFlicks) flicks[i] = DockStripFlicks;
                continue;
            }
            flicks[i] = 0;
            unstable[i] = false;
            if (i == DockFloodLamp)
            {
                rise[i] = .25f;
                continue;
            }
            delay[i] = 0f;
            rise[i] = .3f;
            dead[i] = false;
        }
    }

    // ---------------------------------------------------------------------------------------------------------- helpers
    static readonly Dictionary<Material, Material> dockPhoneTwins = new Dictionary<Material, Material>();

    /// <summary>A surface by name (its _Phone twin on the phone tier where there is one), else a plain stand-in in the given colour.</summary>
    static Material DockSurface(string name, bool phone, Color fallback)
    {
        Material m = null;
        if (phone) m = FrontRoomsSurfaces.TryGet(name + "_Phone");
        if (m == null) m = FrontRoomsSurfaces.TryGet(name);
        return m != null ? m : FrontRoomsSurfaces.Lit("Dock stand-in / " + name, fallback, .25f);
    }

    /// <summary>A box between two corners (room space).</summary>
    static GameObject DockBox(Transform parent, string name, float x0, float x1, float y0, float y1, float z0, float z1, Material m, bool collider, ShadowCastingMode shadows)
    {
        return Slab(parent, name, new Vector3((x0 + x1) * .5f, (y0 + y1) * .5f, (z0 + z1) * .5f), new Vector3(x1 - x0, y1 - y0, z1 - z0), m, collider, shadows);
    }

    /// <summary>A square bar from a to b (a rail along a slope), render only.</summary>
    static void DockBar(Transform parent, string name, Vector3 a, Vector3 b, float size, Material m)
    {
        var d = b - a;
        var len = d.magnitude;
        if (len < .01f) return;
        var go = new GameObject(name);
        go.transform.SetParent(parent, false);
        go.transform.localPosition = (a + b) * .5f;
        go.transform.localRotation = Quaternion.LookRotation(d / len, Vector3.up);
        go.AddComponent<MeshFilter>().sharedMesh = FrontRoomsFilmMesh.GetPlanarBox(new Vector3(size, size, len));
        var r = go.AddComponent<MeshRenderer>();
        r.sharedMaterial = m;
        r.shadowCastingMode = ShadowCastingMode.On;
    }

    /// <summary>The edge guard's run collider between two places on the face (as SP5's: the chain's 1.07 m, 0.06 m thick).</summary>
    static void DockGuardRun(Transform parent, string name, float z0, float z1)
    {
        var go = new GameObject(name);
        go.transform.SetParent(parent, false);
        var c = go.AddComponent<BoxCollider>();
        c.center = new Vector3(DockGuardX, .535f, (z0 + z1) * .5f);
        c.size = new Vector3(.06f, 1.07f, z1 - z0);
    }

    /// <summary>A kit of the library at a place and yaw (front +Z turned by yaw), its sidecar colliders when asked; the phone tier's
    /// form of it (DockPhoneKit).</summary>
    static GameObject DockKit(Transform parent, string kit, Vector3 at, float yaw, string label, bool colliders, bool phone)
    {
        var go = FrontRoomsKitLibrary.Spawn(kit, parent, at, Quaternion.Euler(0f, yaw, 0f), null, colliders, label, false);
        if (go != null && phone) DockPhoneKit(go);
        return go;
    }

    /// <summary>The phone tier (desktop is the reference): the kit starts at LOD1 (its LOD0 renderers off, LOD1 takes their range,
    /// the group's own culls stay), and every material takes its _Phone twin where the surface has one.</summary>
    static void DockPhoneKit(GameObject go)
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
                var twin = DockPhoneTwin(mats[i]);
                if (twin == null || twin == mats[i]) continue;
                mats[i] = twin;
                changed = true;
            }
            if (changed) renderers[r].sharedMaterials = mats;
        }
    }

    static Material DockPhoneTwin(Material m)
    {
        if (m == null) return null;
        Material twin;
        if (dockPhoneTwins.TryGetValue(m, out twin)) return twin;
        twin = m.name.EndsWith("_Phone", StringComparison.Ordinal) ? null : FrontRoomsSurfaces.TryGet(m.name + "_Phone");
        dockPhoneTwins[m] = twin;
        return twin;
    }

    static void DockShadowed(Light light, bool on, float strength)
    {
        if (light == null) return;
        light.shadows = on ? LightShadows.Soft : LightShadows.None;
        light.shadowStrength = strength;
        light.shadowNearPlane = .1f;
    }

    /// <summary>An invisible box the body cannot step onto (a kit whose own boxes are low steps: the platform truck's 0.31 m deck,
    /// a stack of pallets at 0.144 m a pallet).</summary>
    static void DockSolid(Transform parent, string name, Vector3 centre, Vector3 size)
    {
        var go = new GameObject(name);
        go.transform.SetParent(parent, false);
        var c = go.AddComponent<BoxCollider>();
        c.center = centre;
        c.size = size;
    }

    static float DockJitter(System.Random rng, float degrees)
    {
        return (float)(rng.NextDouble() * 2.0 - 1.0) * degrees;
    }
}
