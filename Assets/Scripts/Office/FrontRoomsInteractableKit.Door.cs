using System;
using FrontRooms.Map;
using UnityEngine;
using UnityEngine.Rendering;
using Object = UnityEngine.Object;

/// <summary>
/// The door part of the interactables kit facade (D1.6, Documentation/research/interactables/d16/10_design.md §3-§5;
/// 10_spec.md §2, §6). Owned by the visual session.
///
/// Call site (map contract M1, d16/data/contract_map_D16.diff): FrontRoomsMapWorld.BuildEdge, door branch, right after
/// the door is registered: <c>door.rig = FrontRoomsInteractableKit.DressDoor(this, door, chunk.root.transform);</c> in a
/// try/catch that logs. Null keeps the map's cube leaf visible (tools switch, a missing kit, an input missing).
///
/// Mode (A12 / A19, Red 2026-10-22): every map door is DOUBLE-ACTING. The pivot stays on the wall centre plane at the
/// map's hinge (no A2 offset, no handing mirror); S is the door root's +X face (FrontRoomsMapWorld.FaceOf, geometric).
/// No closers, no self-centring: the leaf rests where the map leaves it. Handles kept: a lever on free doors; knob,
/// deadbolt and keyed cylinder on locked doors, the keyhole at Y 1.000 on both faces. The single-acting stop door is a
/// dormant mode (Acting = Single: the stop kits, A2 rig offset, mirror) that D1.6 never selects.
///
/// What it builds (all FrontRoomsKitLibrary.Spawn(colliders: false), render-only: no collider, no light):
///   "Door frame (kit)"  under the chunk root at the hinge's local pose (the door root);
///   "Leaf rig"          (FrontRoomsDoorRig) under "Door hinge {a}-{b}", identity in DA;
///   "Leaf (kit)", "Leaf shadow" (a shadows-only box: SPEC's 0.10 m while latched, just inside the leaf's slab once open), the lock parts of both faces, signs and number plates under the rig;
///   "Lock strike"       under the frame.
/// The "Door leaf" cube keeps its collider, name and transform; only its MeshRenderer is disabled.
/// All or nothing: if anything throws, what this call built is destroyed, the cube renderer is restored, and the
/// exception goes back to the map's guard.
/// </summary>
public static partial class FrontRoomsInteractableKit
{
    public const string DoorFrameLabel = "Door frame (kit)", LeafRigLabel = "Leaf rig", LeafLabel = "Leaf (kit)", LeafShadowLabel = "Leaf shadow";

    /// <summary>
    /// Door shadow proxy fix (2026-12-05, W/structures_assets/door_shadow_proxy/notes.md): out of its frame, every "Leaf shadow"
    /// proxy's faces sit this far inside its own leaf's slab faces, so no face of the proxy can stand between a lamp and a face of
    /// its leaf (36 mm thick on every 44 mm map leaf; the slab from the leaf kit's face anchors, DoorParts.SlabHalf).
    /// </summary>
    public const float LeafShadowInset = .004f;

    /// <summary>
    /// Door shadow proxy fix: the proxy's X while its leaf is latched (FrontRoomsDoorRig.LeafShadowShutDegrees): SPEC 1.7's 0.10 m
    /// box, as before the fix, so the map lamps' caster bias (more than the 44 mm slab) lets no light through a shut door.
    /// </summary>
    public const float LeafShadowShutThickness = .10f;

    /// <summary>How map doors are hung. Double (A12/A19) for D1.6; Single is the dormant stop-frame mode.</summary>
    public static DoorActing Acting = DoorActing.Double;

    /// <summary>Tools and tests: DressDoor builds nothing and returns null (the map's cube leaf).</summary>
    public static bool DisableDoorDressForTools { get; set; }

    /// <summary>
    /// Edit mode (the map's own edit-mode suites, the Level Designer preview): doors and keys stay the map's cubes unless
    /// this is set (tools, captures, the kit's own tests). Play Mode always dresses. So the map's edit-mode tests see the
    /// map exactly as before D1.6, and the game, the autopilot and the touch playtests see the kit.
    /// </summary>
    public static bool DressInEditMode { get; set; }

    /// <summary>
    /// WebGL (a separate track, its own budgets: draw-bound at about 3,200 draws): the dressed doors and keys stay OFF in
    /// WebGL players until the WebGL track measures them (T10 in Play: +9 to +117 draws per view on desktop at lodBias 1,
    /// research/interactables/d16/20_build.md). Doors and keys stay the map's cubes there; the lock rule, the unlock shot
    /// and every gameplay read are unchanged (the rig is render-only). The WebGL track flips this to true when it wants
    /// them. Desktop, iOS and the Editor ignore it.
    /// </summary>
    public static bool DressOnWebGL = false;

    /// <summary>
    /// Handheld (FrontRoomsHandheld.Active: iPhone, iPad, the Duo): the dressed doors and keys are ON (10_design 10 keeps them
    /// dressed on mobile). A one-constant fallback for the handheld / settings line if a device measurement asks for it
    /// (verify r2 E4: +200 to +330 draws at a close LOCKED door on desktop, not yet measured on a device); false keeps the
    /// map's cubes there, as DressOnWebGL does on WebGL.
    /// </summary>
    public static bool DressOnHandheld = true;

#if UNITY_WEBGL && !UNITY_EDITOR
    static bool DressAllowed => DressOnWebGL && (Application.isPlaying || DressInEditMode);
#else
    static bool DressAllowed => (Application.isPlaying || DressInEditMode) && (DressOnHandheld || !FrontRoomsHandheld.Active);
#endif

    /// <summary>Tools and the Level Designer: force a member for a door (null = the theme rule).</summary>
    public static Func<FrontRoomsMapWorld.Door, FrontRoomsDoorMember?> DoorMemberOverride { get; set; }

    /// <summary>Contract M8: the map's own word on a door's member (Run, Exit); null = the theme rule. Nothing sets it until the map
    /// line lands M8, so until then no map door is a Run door and the F5 lite shows only through DoorMemberOverride.</summary>
    public static Func<FrontRoomsMapWorld.Door, FrontRoomsDoorMember?> DoorMemberFromMap { get; set; }

    /// <summary>Tools: force the LOCKED (true) or FREE (false) model for a door (null = the map's LockedByRule).</summary>
    public static Func<FrontRoomsMapWorld.Door, bool?> DoorLockedOverride { get; set; }

    /// <summary>
    /// The zone doors' Map stage (2026-11-06; research/double_doors/30_build.md Part M): true dresses every map door as before it,
    /// byte for byte: the member rule without the back-of-house and pool tests, and today's OF-F / OF-K rows (tools, captures, the
    /// way back). False (shipped) gives the back-of-house member on the map line's BackOfHouseDoor (Red 2026-11-05 21:26, D-2
    /// option 2), the pool member on a pool zone's doors (D-5, PD-A), and the Office rows' finish (D-4 at its default: Red's
    /// walnut G kept). WebGL players do not dress map doors (DressOnWebGL), so they never meet it.
    /// </summary>
    public static bool DoorRowsToday { get; set; }

    /// <summary>
    /// C16 (V7b) alarm doors, the map's word on the bar's press (contract W/apply/v7b_alarm_door_contract): how far the
    /// player's held push has carried an armed alarm door's bar this frame, signed by the face pushed (+ from the door
    /// root's +X side, - from -X): 0..1 over Red's 10A hold of 0.4 s, a small strain for a push the door refuses, 0 with no
    /// push. Render-only (FrontRoomsAlarmDoorLook reads it). Nothing sets it until the map line lands the contract; until
    /// then the bar plays a press at the trip instead.
    /// </summary>
    public static Func<FrontRoomsMapWorld, FrontRoomsMapWorld.Door, float> AlarmBarPressFromMap { get; set; }

    /// <summary>
    /// The kit's printed type: the floor token on key tags and door number plates (Prop_KeyTagNo, Courier Prime, hud_build
    /// DECISIONS #23 / #33) and the engraved door signs (Prop_SignEngraved, the info line's two-ply plate rules). Shipped ON
    /// since 2026-11-03: 平面视觉 · 信息设计 signed the type of the proofs in research/interactables/d16/images/
    /// d16_type_proof_*.jpg (EMPLOYEES ONLY and STAFF ONLY on pale plates, STORAGE on a dark plate, Heros Bold 17 mm, the bevel
    /// showing the core; number-plate tokens in Courier Prime Regular as the tags). Off (tools, captures) shows blank paper
    /// (atlas cell FrontRoomsKeyIdentity.BlankCell) and hangs no door sign.
    /// </summary>
    public static bool ShowKitType = ShowKitTypeShipped;

    /// <summary>The shipped values of ShowKitType and ShowTagType (tools and captures may change the statics).</summary>
    public const bool ShowKitTypeShipped = true, ShowTagTypeShipped = true;

    /// <summary>
    /// The key TAG's printed token (the floor token the HUD key glyph prints at the KP-1 hand-off: 00, B1, ...; Courier
    /// Prime Regular as the glyph, DECISIONS #23, Red-confirmed 10-22, which supersedes G12's Bold). Shipped ON since
    /// 2026-11-03: 平面视觉 · 信息设计 signed the 3D key-tag type (research/interactables/d16/images/d16x_tag_type_proof.jpg;
    /// VL489): rect and long as set; the round insert shows B10-B74 through a crop grown 1.2x about the cell centre
    /// (FrontRoomsKeyIdentity.InsertST, their option (b)), so the token sits at least 1.26 mm inside its window. Every other
    /// tag and cell takes its token as set, B10 on at 0.8x on the same baseline (DECISIONS #33). Off (tools, captures): blank
    /// paper, and the token appears only on the HUD glyph at the swap.
    /// </summary>
    public static bool ShowTagType = ShowTagTypeShipped;

    /// <summary>
    /// The desk fob's STAIR A (FrontRoomsKeyIdentity.DeskFob, 30L S11): 平面视觉 specced this lettering themselves (10-31 01:2x:
    /// Courier Prime Regular, ink #171717, one line centred, advance = 85 % of the window; Tools/lookdev/gen_keytag_atlas.py),
    /// so it is not held behind ShowTagType (the floor-token proof); their check frames come with the combined test. False
    /// shows blank paper on the fob. Tools and captures may set the static.
    /// </summary>
    public const bool ShowFobTypeShipped = true;
    public static bool ShowFobType = ShowFobTypeShipped;

    /// <summary>The door and key hardware's chrome is satin chrome (US26D, the 1990 commercial lockset finish): the kits'
    /// Prop_Chrome (polished, smoothness 0.85) reads black in a map with no reflection source near the hardware, so every
    /// dressed door and key part swaps it for this surface at spawn (D1.6 fix 1, VL323).</summary>
    public const string HardwareChromeFrom = "Prop_Chrome", HardwareChromeTo = "Prop_ChromeSatin";

    /// <summary>Fix 2 (verify r2 look 2): the steel leaves' kick and push plates are ".050 satin stainless" (US32D, the kit
    /// source), but the kits carry the mirror Prop_Aluminium (smoothness 1), which renders black at the foot of every
    /// LOCKED door; every door part but the frame (the leaves' plates, the deadbolt's face) swaps that slot for
    /// Prop_StainlessSatin (brushed: metallic 0.45, smoothness 0.45; a metal-1 plate low on a door reflects only the
    /// carpet, -3 stops under the leaf even at smoothness 0.2). Main's Prop_Aluminium and the Steel_Alu frame keep theirs.</summary>
    public const string LeafPlateFrom = "Prop_Aluminium", LeafPlateTo = "Prop_StainlessSatin";

    /// <summary>Fix 2 (verify r2 look 1): the key is a worn satin brass (smoothness 0.45, Prop_BrassSatin), not the
    /// kits' Prop_Brass (0.6), which read near black held flat to the lens with the room's reflection behind the player.
    /// Only the key kit swaps it; door brass keeps Prop_Brass.</summary>
    public const string KeyBrassFrom = "Prop_Brass", KeyBrassTo = "Prop_BrassSatin";

    /// <summary>Door wood (Red 2026-10-30: option 4, plain-sliced walnut, 15 % lighter; research/door_wood/40_for_red.md).
    /// The wood frame kits' casing and linings carry the furniture walnut (Prop_WoodWalnut, also on chairs, cases and
    /// counters), so the frame swaps that slot at spawn for the door frame stock cut to match the leaf (Door_Frame, grain
    /// along V as the kit's UVs; Tools/lookdev/gen_door_wood.py). The oak saddle keeps Prop_WoodOak. A surface that is
    /// missing leaves the slot as it is.</summary>
    public const string WoodFrameKit = "Kit_DoorFrame_Wood", WoodFrameFrom = "Prop_WoodWalnut", WoodFrameTo = "Door_Frame";

    /// <summary>Door wood: the Office and Exit free leaves (OF-F, EX-F) are the walnut veneer leaf too (they were
    /// Kit_DoorLeaf_Veneer_Oak_DA, the furniture oak with its grain turned onto U, which repeated 2.08 times up the
    /// leaf). That kit's pivot plates and faceplate are brass; on these chrome-hardware rows they take the satin chrome.</summary>
    public const string LeafBrassFrom = "Prop_Brass";

    /// <summary>The member by the door's Standard (non-Low) sides: Office if one of them is an Office zone, else Lobby.
    /// Run and Exit come from a later map hook (contract M8, DoorMemberFor).
    /// Map stage (zone doors, 2026-11-06; the agreement with the level design line, 2026-11-05 21:57): the map's word first (M8:
    /// Run, and Stair for a door into a fire stair once the map gives it), then the map line's back-of-house predicate, then the
    /// Standard side: Office, then a pool zone (Pool), else Lobby. Precedence Run / Exit / Stair > Office / Pool > BackOfHouse >
    /// Lobby: the predicate is false wherever the Office or the pool test would answer (FrontRoomsMapWorld.BackOfHouse.cs), and a
    /// pool door keeps Pool whatever zone it opens into. Under DoorRowsToday, today's rule.
    /// RG7 (reception gate, 2026-11-22): floor 1's two reception doors are Reception by the map's own predicate
    /// (FrontRoomsMapWorld.IsReceptionDoor), asked here as BackOfHouseDoor is: the map's word through DoorMemberFromMap reaches the
    /// kit only on a map with Run! rooms (FrontRoomsMapWorld.AttachRunRooms sets the hook), and runRooms is off in
    /// FrontRoomsLevel0, so without this line the shipped game would dress them as Lobby (L0-K).</summary>
    public static FrontRoomsDoorMember DoorMemberFor(FrontRoomsMapWorld map, FrontRoomsMapWorld.Door door)
    {
        if (map == null || map.Cache == null || door == null) return FrontRoomsDoorMember.Lobby;
        var fromMap = DoorMemberFromMap != null ? DoorMemberFromMap(door) : null;
        if (fromMap.HasValue) return fromMap.Value;
        if (!DoorRowsToday && map.IsReceptionDoor(door)) return FrontRoomsDoorMember.Reception;
        if (!DoorRowsToday && map.BackOfHouseDoor(door)) return FrontRoomsDoorMember.BackOfHouse;
        var za = map.ZoneOf(door.a);
        var zb = map.ZoneOf(door.b);
        var office = (za.height != ZoneHeight.Low && za.theme == ZoneTheme.Office) || (zb.height != ZoneHeight.Low && zb.theme == ZoneTheme.Office);
        if (!office && za.height == ZoneHeight.Low && zb.height == ZoneHeight.Low) office = za.theme == ZoneTheme.Office || zb.theme == ZoneTheme.Office;
        if (office) return FrontRoomsDoorMember.Office;
        if (!DoorRowsToday)
        {
            var pool = (za.height != ZoneHeight.Low && PoolRules.IsPool(za.theme)) || (zb.height != ZoneHeight.Low && PoolRules.IsPool(zb.theme));
            if (!pool && za.height == ZoneHeight.Low && zb.height == ZoneHeight.Low) pool = PoolRules.IsPool(za.theme) || PoolRules.IsPool(zb.theme);
            if (pool) return FrontRoomsDoorMember.Pool;
        }
        return FrontRoomsDoorMember.Lobby;
    }

    /// <summary>The parts row of a member and model (10_design §3.2): data, so a variant is a row. RG7: for Reception this is
    /// the 2.1 m pair (RC-F / RC-K, A's leaf and main's frame); a door's own row, with its opening, is DoorRowFor(map, door) or
    /// DoorRowFor(rig).</summary>
    public static DoorRow DoorRowFor(FrontRoomsDoorMember member, bool locked) => DoorParts.Row(member, locked);

    /// <summary>RG7 A8: the row of a member and model in a door opening <paramref name="openingTop"/> m tall: the 8'0" pair
    /// (RC-F8 / RC-K8) for Reception in an 8'0" opening (TallReceptionOpening), else DoorRowFor(member, locked).</summary>
    public static DoorRow DoorRowFor(FrontRoomsDoorMember member, bool locked, float openingTop) => DoorParts.Row(member, locked, TallOpening(openingTop));

    /// <summary>RG7 A8: the row DressDoor hangs on a door: its member (DoorMemberOverride, the map's word, the theme rule), its model
    /// (DoorLockedOverride or LockedByRule) and its opening as the map built it (DoorOpeningTop).</summary>
    public static DoorRow DoorRowFor(FrontRoomsMapWorld map, FrontRoomsMapWorld.Door door)
    {
        if (map == null || door == null) return null;
        var member = DoorMemberOverride != null ? DoorMemberOverride(door) ?? DoorMemberFor(map, door) : DoorMemberFor(map, door);
        var locked = DoorLockedOverride != null ? DoorLockedOverride(door) ?? map.LockedByRule(door) : map.LockedByRule(door);
        return DoorRowFor(member, locked, DoorOpeningTop(door));
    }

    /// <summary>RG7 A8: the row a dressed rig hangs (its member, its model and its door's opening): what the door-break visual reads
    /// for the intact leaf and the frame (FrontRoomsDoorBreakVisual.LeafKitOf, Init), so a break base follows the 8'0" door too.</summary>
    public static DoorRow DoorRowFor(FrontRoomsDoorRig rig) =>
        rig == null ? null : DoorRowFor(rig.Member, rig.LockedModel, DoorOpeningTop(rig.Door));

    /// <summary>RG7 A8: the 8'0" kits (Kit_DoorFrame_SteelTall_DA, lining 2.438 m; Kit_DoorLeaf_ReceptionTall_DA, 0.015-2.435 m)
    /// fit this opening and no other (FrontRoomsMapWorld.ReceptionDoorHeight with the A8 carve).</summary>
    public const float ReceptionTallOpening = 2.438f;

    /// <summary>RG7 A8: a door's opening top as the map built it. The map's leaf cube (the collider) is the opening less
    /// ModuleUnits.DoorLeafGap tall (FrontRoomsMapWorld.BuildEdge; nothing rescales it after), so the kit reads the map's own
    /// word on every door, with or without the A8 carve and whatever the carve's guard decided: 2.1 m on main, 2.438 m on a
    /// reception door the A8 carve made 8'0". DoorHeight for a door with no leaf.</summary>
    public static float DoorOpeningTop(FrontRoomsMapWorld.Door door) =>
        door != null && door.leaf != null ? door.leaf.transform.localScale.y + ModuleUnits.DoorLeafGap : ModuleUnits.DoorHeight;

    /// <summary>RG7 A8: an opening the 8'0" kits fit (within 5 mm of ReceptionTallOpening).</summary>
    public static bool TallOpening(float openingTop) => Mathf.Abs(openingTop - ReceptionTallOpening) < .005f;

    /// <summary>RG7 A8: the door's opening is 8'0" (the kit hangs the tall pair on a Reception door there).</summary>
    public static bool TallReceptionOpening(FrontRoomsMapWorld.Door door) => TallOpening(DoorOpeningTop(door));

    /// <summary>
    /// Dress one map door (D1.6). Returns the leaf rig (the map stores it as door.rig), or null when nothing was built.
    /// </summary>
    public static FrontRoomsDoorRig DressDoor(FrontRoomsMapWorld map, FrontRoomsMapWorld.Door door, Transform chunkRoot)
    {
        if (DisableDoorDressForTools || !DressAllowed || map == null || door == null || door.hinge == null || door.leaf == null || chunkRoot == null) return null;
        // The EXIT door (C22/C23) has the map's own leaf rig, crossbar and sign, and the stairwell production dresses it
        // on ExitDoorBuilt (research/stairwell/10_directions.md 7): never a second "Leaf rig" here.
        if (map.IsExitDoor(door)) return null;
        var member = DoorMemberOverride != null ? DoorMemberOverride(door) ?? DoorMemberFor(map, door) : DoorMemberFor(map, door);
        var locked = DoorLockedOverride != null ? DoorLockedOverride(door) ?? map.LockedByRule(door) : map.LockedByRule(door);
        // RG7 A8: a Reception door takes the 8'0" pair only where the map built its opening 8'0" (the carve's guard), else A's 2.1 m pair.
        var row = DoorRowFor(member, locked, DoorOpeningTop(door));
        var acting = Acting;
        if (!DoorParts.Available(row, acting)) return null;
        // C16 (V7b): an alarm door wears the exit-alarm push bar on both faces (FrontRoomsAlarmDoorLook). door.alarm is false
        // with the level profile's alarmDoor off (and no tools mark), so with the flag off nothing below changes.
        var alarmBar = door.alarm && acting == DoorActing.Double && FrontRoomsAlarmDoorLook.KitsAvailable;
        GameObject frame = null, rigGo = null;
        var cube = door.leaf.GetComponent<MeshRenderer>();
        var hid = false;
        try
        {
            var sSign = acting == DoorActing.Double ? 1f : -door.swing;
            var frameScale = acting == DoorActing.Double ? Vector3.one : new Vector3(sSign, 1f, 1f);
            frame = DoorParts.Spawn(DoorParts.Kit(row.frame, acting), chunkRoot, door.hinge.localPosition, door.closed, frameScale, DoorFrameLabel);
            if (row.frameTo != null) DoorParts.SwapSurface(frame, row.frameFrom, row.frameTo);
            rigGo = new GameObject(LeafRigLabel);
            rigGo.transform.SetParent(door.hinge, false);
            var rig = rigGo.AddComponent<FrontRoomsDoorRig>();
            rig.Bind(map, door, acting, member, locked, frame.transform);
            DoorParts.Build(map, door, row, acting, rig, frame.transform, cube, alarmBar);
            if (alarmBar)
            {
                // Render-only, before the rig collects its LODs (the unlock shot's LOD0 force covers the bar): a failure
                // here never costs the door its dressing.
                try { FrontRoomsAlarmDoorLook.Attach(map, door, rig, frame.transform, locked); }
                catch (Exception e) { Debug.LogWarning("[FrontRooms] alarm door look failed on " + door.a + "-" + door.b + ": " + e.Message); }
            }
            rig.SetVisualPivot(DoorParts.LeafPivotZ(row, acting));
            // A door a key has opened keeps the LOCKED model with the deadbolt drawn (C15). IsUnlockedForTools is main's
            // public accessor (the contract's M7 alias was dropped in fix 1: nothing needs a second name for it).
            if (locked && map.IsUnlockedForTools(door)) rig.SetDeadboltRest(1f);
            if (door.broken) rig.DetachStrike(door.position + DoorParts.RootRight(door) * door.swing, true);
            if (cube != null && cube.enabled) { cube.enabled = false; hid = true; }
            rig.CollectLods();
            rig.Tick(0f);
            FrontRoomsDoorDressEvents.Bind(map);
            HookFloorToken();
            // Door break (production P1, research/door_break/50_rethink.md 3.9): a door the Relay damaged or broke comes
            // back as it was (its record: the stage, the motif, the throw, the floor pack). Render-only; a failure here
            // never costs the door its dressing.
            try { FrontRoomsDoorBreakVisual.RestoreOnDress(rig); }
            catch (Exception e) { Debug.LogWarning("[FrontRooms] door-break restore failed on " + door.a + "-" + door.b + ": " + e.Message); }
            return rig;
        }
        catch
        {
            if (hid && cube != null) cube.enabled = true;
            DoorParts.Kill(rigGo);
            DoorParts.Kill(frame);
            throw;
        }
    }

    /// <summary>
    /// Dress a door again (the lock rule changed under it, FrontRoomsDoorRigDriver's audit; or a tool): take down its kit
    /// frame and leaf rig, show the cube for a moment, and dress it afresh, so the model matches map.LockedByRule now.
    /// The map's door.rig is set to the new rig (or null with the cube shown). Returns the new rig.
    /// </summary>
    public static FrontRoomsDoorRig RedressDoor(FrontRoomsMapWorld map, FrontRoomsMapWorld.Door door)
    {
        if (map == null || door == null || door.hinge == null) return null;
        var old = door.rig as FrontRoomsDoorRig;
        Transform chunkRoot = null;
        if (old != null)
        {
            chunkRoot = old.Frame != null ? old.Frame.parent : null;
            if (old.Frame != null) DoorParts.Kill(old.Frame.gameObject);
            DoorParts.Kill(old.gameObject);
        }
        if (chunkRoot == null) chunkRoot = door.hinge.parent;
        var cube = door.leaf != null ? door.leaf.GetComponent<MeshRenderer>() : null;
        if (cube != null) cube.enabled = true;
        door.rig = null;
        var rig = DressDoor(map, door, chunkRoot);
        door.rig = rig;
        return rig;
    }

    static bool floorHooked;

    // Live tags and plates follow the floor token (FrontRoomsKeyIdentity.FloorTokenChanged: NextFloor builds chunks
    // before the game raises FloorChanged).
    static void HookFloorToken()
    {
        if (floorHooked) return;
        floorHooked = true;
        FrontRoomsKeyIdentity.FloorTokenChanged += OnFloorToken;
    }

    static void OnFloorToken(int floor) => RefreshPrintedTokens(floor);

    /// <summary>Re-set the printed token of every live number plate and key tag to a floor's (FloorTokenChanged; tools).</summary>
    public static void RefreshPrintedTokens(int floor)
    {
        var rigs = FrontRoomsDoorRig.All;
        for (var i = 0; i < rigs.Count; i++)
        {
            var r = rigs[i];
            if (r == null) continue;
            for (var side = 0; side < 2; side++)
            {
                var plate = r.PlateOf(side);
                if (plate == null) continue;
                var id = r.PlateIdOf(side);
                id.floor = floor;
                r.SetPlateId(side, id);
                DoorParts.SetAtlasCell(plate, DoorParts.KeyTagNoSlot, DoorParts.KeyTagNoFallback, 10, 10, TypeCell(id));
            }
        }
        var keys = FrontRoomsKeyAssembly.All;
        for (var i = 0; i < keys.Count; i++)
        {
            var k = keys[i];
            if (k == null || k.TagPart == null) continue;
            var id = k.Identity;
            id.floor = floor;
            k.SetIdentity(id);
            SetTagToken(k.TagPart.gameObject, id);
        }
    }

    static readonly System.Collections.Generic.List<FrontRoomsDoorRig> auditScratch = new System.Collections.Generic.List<FrontRoomsDoorRig>();

    /// <summary>
    /// The lock-rule audit (verify r1 E3a; FrontRoomsDoorRigDriver calls it a few times a second in Play Mode): a door
    /// whose rule changed under it (DoorsNeedKeysForTools flips mid-run: the autopilot's door phase, "Play with keys on",
    /// the touch playtest driver) is dressed again, so the LOCKED / FREE model always matches map.LockedByRule (or the
    /// tools' override). Never during a door shot (FrontRoomsDoorShot.Weight > 0). Returns how many were re-dressed.
    /// </summary>
    public static int AuditLockModels()
    {
        if (FrontRoomsDoorShot.Weight > 0f) return 0;
        auditScratch.Clear();
        var rigs = FrontRoomsDoorRig.All;
        for (var i = 0; i < rigs.Count; i++)
        {
            var r = rigs[i];
            if (r == null || r.Door == null || r.Map == null) continue;
            var want = DoorLockedOverride != null ? DoorLockedOverride(r.Door) ?? r.Map.LockedByRule(r.Door) : r.Map.LockedByRule(r.Door);
            if (want != r.LockedModel) auditScratch.Add(r);
        }
        var n = 0;
        for (var i = 0; i < auditScratch.Count; i++)
        {
            var r = auditScratch[i];
            if (r == null || r.Door == null || r.Door.rig != (IFrontRoomsDoorRig)r) continue;
            RedressDoor(r.Map, r.Door);
            n++;
        }
        auditScratch.Clear();
        return n;
    }

    /// <summary>The atlas cell a tag or plate shows for an identity: its token, or blank paper while the type is held.</summary>
    public static int TypeCell(FrontRoomsKeyIdentity id) => ShowKitType ? id.Cell : FrontRoomsKeyIdentity.BlankCell;

    /// <summary>The atlas cell a key TAG shows: its token (ShowTagType), or blank paper.</summary>
    public static int TagCell(FrontRoomsKeyIdentity id) => ShowTagType ? id.Cell : FrontRoomsKeyIdentity.BlankCell;

    /// <summary>Print a key tag's token (DressKey, RefreshPrintedTokens): its cell as set (#33), the round insert's B10-B74 through
    /// the grown crop (FrontRoomsKeyIdentity.InsertST). The desk fob prints STAIR A (its band, DeskFobST) and never the floor
    /// token, so a floor change leaves it as it is.</summary>
    internal static void SetTagToken(GameObject tag, FrontRoomsKeyIdentity id)
    {
        if (id.deskFob)
        {
            DoorParts.SetAtlasST(tag, DoorParts.KeyTagNoSlot, DoorParts.KeyTagNoFallback,
                ShowFobType ? FrontRoomsKeyIdentity.DeskFobST : DoorParts.CellST(10, 10, FrontRoomsKeyIdentity.BlankCell));
            return;
        }
        DoorParts.SetAtlasST(tag, DoorParts.KeyTagNoSlot, DoorParts.KeyTagNoFallback, FrontRoomsKeyIdentity.InsertST(id.shape, TagCell(id)));
    }

    /// <summary>One parts row (10_design §3.2). Kit names are the DA names; the dormant Single mode drops "_DA".</summary>
    public sealed class DoorRow
    {
        public string code, frame, leaf;
        public bool locked;
        // Free (lever) set: rose + lever; locked (knob) set: escutcheon + cylinder shell + plug + knob, plus a deadbolt.
        public string rose, lever, escutcheon, shell, plug, knob, deadbolt, latch, strike;
        public bool boredStrike;
        // Signs: the engraved sign's atlas cell (-1 = none) and whether the number plates are hung.
        public int signCell = -1;
        public bool plates;
        // Door wood (Red 2026-10-30): the walnut veneer leaf's brass plates in satin chrome (OF-F, EX-F; LeafBrassFrom).
        public bool leafChrome;
        // Map stage (zone doors, 2026-11-06; research/double_doors/30_build.md Part M), all null / false on today's rows:
        // faceFrom -> faceTo: the leaf kit's face slot takes the row's finish (the Office's walnut and almond with the Office wear);
        // frameFrom -> frameTo: the frame kit's finish (the stair row's #5F5A50); trim: the lock parts' satin chrome taken to
        // this surface (the pool's 630: chrome plate pits in pool air); kick: HW-DA1's 10 in 630 kick plate on both faces
        // (Kit_DoorKickPlate_Map, _B on face P); louvre / ring: a landed pair kit spawned into the leaf's cut-out (the A2 louvre
        // Kit_DoorLouvre_F12, the A1 ring Kit_DoorLite_A1_FRP) in partFace; liteRound: the lite is the A1 porthole (sight test
        // and shadow hole round).
        public string faceFrom, faceTo, frameFrom, frameTo, trim, louvre, ring, partFace;
        public bool kick, liteRound;
        // RG7 (reception doors, 2026-11-22; research/double_doors/20_design.md Part R): a locked row with LEVER trim (rose + lever on
        // both faces, the mortise latch's line) and the key cylinder (shell + plug) on the reception face only (ReceptionKeySide;
        // the other face is free egress). Null on every other row.
        public string keyedShell;
    }

    static class DoorParts
    {
        // Leaf face anchors (10_design §2.2) and the escutcheon / rose offsets of today's lock kits (sidecars).
        static readonly Vector3 EscKeyhole = new Vector3(0f, .032f, .0095f), EscKnobPivot = new Vector3(0f, -.0315f, .002f), RoseSpindle = new Vector3(0f, 0f, .01f);
        static readonly Quaternion FaceS = Quaternion.Euler(0f, 90f, 0f), FaceP = Quaternion.Euler(0f, -90f, 0f), StrikeTurn = Quaternion.Euler(0f, 180f, 0f);
        // The leaf's shadows-only proxy (SPEC 1.7): Y 0.015-2.095 m and Z 0.02-0.98 m about ShadowCentre; its X is SPEC's 0.10 m
        // while the leaf is latched and its own leaf's, LeafShadowInset inside the slab faces, out of the frame (ShadowHalf; the door
        // shadow proxy fix, 2026-12-05; FrontRoomsDoorRig.SetLeafShadow switches it).
        static readonly Vector3 ShadowCentre = new Vector3(0f, 1.055f, .500f);
        const float ShadowSizeY = 2.08f, ShadowSizeZ = .96f;
        // The proxy box's Y span (ShadowCentre / ShadowSizeY; FrontRoomsDoorLite.HoledShadowBox builds the same 0.015-2.095 m box).
        const float ShadowBottom = .015f, ShadowTop = 2.095f;
        // The leaf kits' slab-face seats: the generators anchor the lock, sign and plate parts on the slab faces at +-LEAF_X, and the
        // stair leaves name their face centres. An anchor nearer the centre plane than SlabFaceMin is no face. SlabHalfFallback: the
        // D1.6 leaves' 44 mm slab (10_design 2.2), for a kit with none of these anchors (none today).
        static readonly string[] SlabFaceAnchors =
        {
            "rose_s", "rose_p", "escutcheon_s", "escutcheon_p", "cylinder_s", "cylinder_p", "tagplate_s", "tagplate_p", "sign_s", "sign_p",
            "face_s_centre", "face_p_centre",
        };
        const float SlabFaceMin = .006f, SlabHalfFallback = .022f;
        internal const string KeyTagNoSlot = "Prop_KeyTagNo", KeyTagNoFallback = "Prop_Paper", SignSlot = "Prop_SignEngraved";
        // The sign atlas's colourways (W/info_type/stair_signs/SPEC.md two-ply plate rules, atlas v2): cells 0, 1, 3 are
        // pale plates (black letters on a white cap), cell 2 a dark plate (white on black). The kit is modelled dark (cap
        // ply Prop_PlasticBlack, bevel core Prop_PlasticWhite); a pale cell swaps the two so the edges match the face.
        static bool PaleSign(int cell) => cell != 2;

        static DoorRow Free(string code, string frame, string leaf, bool brass) => new DoorRow
        {
            code = code, frame = frame, leaf = leaf, locked = false,
            rose = brass ? "Kit_Lock_Rose_Brass" : "Kit_Lock_Rose", lever = brass ? "Kit_Lock_Lever_Brass" : "Kit_Lock_Lever",
            latch = brass ? "Kit_Lock_Latchbolt_Bored_Brass_DA" : "Kit_Lock_Latchbolt_Bored_DA",
            strike = brass ? "Kit_Lock_StrikeBored_Brass_DA" : "Kit_Lock_StrikeBored_DA", boredStrike = true,
        };

        static DoorRow Locked(string code, string frame, string leaf, int signCell) => new DoorRow
        {
            code = code, frame = frame, leaf = leaf, locked = true,
            escutcheon = "Kit_Lock_Escutcheon", shell = "Kit_Lock_CylinderShell", plug = "Kit_Lock_Plug", knob = "Kit_Lock_Knob",
            deadbolt = "Kit_Lock_Deadbolt", latch = "Kit_Lock_Latchbolt_Mortise_DA", strike = "Kit_Lock_StrikeMortise_DA",
            signCell = signCell, plates = true,
        };

        static DoorRow ChromeLeaf(DoorRow row) { row.leafChrome = true; return row; }

        // RG7: the Reception rows. Free: levers both faces on the mortise latch (the leaf's anchors). Locked: the same levers, the
        // round mortise cylinder over today's plug (the door key's keyway) on the reception face, the deadbolt; no sign, no plates.
        static DoorRow ReceptionFree(string code, string frame, string leaf) => new DoorRow
        {
            code = code, frame = frame, leaf = leaf, locked = false,
            rose = "Kit_Lock_Rose", lever = "Kit_Lock_Lever", latch = "Kit_Lock_Latchbolt_Mortise_DA", strike = "Kit_Lock_StrikeMortise_DA",
        };

        static DoorRow ReceptionLocked(string code, string frame, string leaf) => new DoorRow
        {
            code = code, frame = frame, leaf = leaf, locked = true,
            rose = "Kit_Lock_Rose", lever = "Kit_Lock_Lever", keyedShell = "Kit_Lock_CylinderRound", plug = "Kit_Lock_Plug",
            deadbolt = "Kit_Lock_Deadbolt", latch = "Kit_Lock_Latchbolt_Mortise_DA", strike = "Kit_Lock_StrikeMortise_DA",
        };

        /// <summary>RG7: the face (0 S, 1 P) of a reception door that looks into the station (its inside cell), where the key
        /// cylinder goes; -1 for any other door.</summary>
        static int ReceptionKeySide(FrontRoomsMapWorld map, FrontRoomsMapWorld.Door door, Transform root)
        {
            if (map == null || door == null || root == null || !map.IsReceptionDoor(door)) return -1;
            for (var which = 0; which < 2; which++)
            {
                if (map.ReceptionDoor(which) != door || !map.ReceptionDoorCells(which, out var inside, out _)) continue;
                return root.InverseTransformPoint(map.CellCenter(inside)).x >= 0f ? 0 : 1;
            }
            return -1;
        }

        // RG7: Kit_Lock_CylinderRound's collar: its back sits on the leaf, its origin (the keyhole) 7 mm out.
        const float ReceptionCylinderCollar = .007f;

        static DoorRow Face(DoorRow row, string from, string to) { row.faceFrom = from; row.faceTo = to; return row; }
        static DoorRow Kick(DoorRow row) { row.kick = true; return row; }
        static DoorRow Trim(DoorRow row, string to) { row.trim = to; return row; }
        static DoorRow Louvre(DoorRow row, string face) { row.louvre = LouvreKit; row.partFace = face; return row; }
        static DoorRow Porthole(DoorRow row, string face) { row.ring = RingKit; row.partFace = face; row.liteRound = true; return row; }
        static DoorRow FrameFinish(DoorRow row, string from, string to) { row.frameFrom = from; row.frameTo = to; return row; }

        // The Map stage's parts (zone doors, 2026-11-06): HW-DA1's kick plate on the map leaf, and the landed pair kits that fill
        // the new leaves' cut-outs (built for the pair's 1-3/4 in leaf: a through-scale of LEAF_X / 0.02225 seats their flanges and
        // the ring's foot 0.1 mm into the 44 mm map face; door_leaf_map_common.py).
        internal const string KickPlateKit = "Kit_DoorKickPlate_Map", KickPlateKitB = "Kit_DoorKickPlate_Map_B";
        internal const string LouvreKit = "Kit_DoorLouvre_F12", RingKit = "Kit_DoorLite_A1_FRP";
        static readonly Vector3 KickS = new Vector3(.0221f, .145f, .500f), LouvreAt = new Vector3(0f, .5334f, .400f), RingAt = new Vector3(0f, 1.397f, .324f);
        static readonly Vector3 PairKitScale = new Vector3(1f, 1f, .022f / .02225f);
        static readonly Vector4 LouvreHole = new Vector4(.273f, .527f, .3302f, .7366f);   // the A2 louvre's visible 10 x 16 in (z0, z1, y0, y1)
        static readonly Quaternion PairKitTurn = Quaternion.Euler(0f, -90f, 0f);   // the pair kit's x along the opening, its -z (the screws) on face S
        // The kit materials the rows' finishes come from (slot names of the landed kits).
        internal const string VeneerSlot = "Door_Veneer", EnamelSlot = "Door_Enamel", PaintSlot = "Painted_Metal", SteelBrownSlot = "Prop_SteelBrown";

        // [member * 2 + (locked ? 1 : 0)]: L0-F, L0-K, OF-F, OF-K, RN-F, RN-K, EX-F, EX-K (10_design §3.2; Q-EX: no crossbar, Q-RN: lever).
        // Door wood (Red 2026-10-30): OF-F and EX-F hang the walnut veneer leaf (was Kit_DoorLeaf_Veneer_Oak_DA) with chrome plates.
        // TodayRows: the D1.6 rows as landed (DoorRowsToday). Rows: the Map stage's (zone doors, 2026-11-06, 30_build.md Part M):
        //   OF-F / OF-K  D-4 at its default (Red's walnut G kept): the Office wear on the walnut and on the key door's almond
        //                (DoorWear_OfficeMap), HW-DA1's 10 in 630 kick plates on the walnut leaf; frame and satin chrome as today
        //   PL-F / PL-K  PD-A (D-5 recommended): the moulded FRP frame in the course aqua, the moulded FRP leaf with the A1 porthole
        //                in tempered glass, 630 trim and kick plates; free white, locked in the aqua (T6 turned for the white zones:
        //                the locked leaf at least 1 stop darker)
        //   BH-F / BH-K  D-2 option 2: the painted hollow-metal leaf with the A2 louvre, F1 and its kick plates in the steel frame;
        //                free in B-2a's warm grey with the service wear, locked in the key door's almond with L0-K's set and sign
        //   ST-F / ST-K  a door into a fire stair (the pool's PL_FireStair south door, by the map's word): the stairwell A
        //                language on the D1.6 kits (putty leaf, the #5F5A50 frame), locked as L0-K
        static readonly DoorRow[] TodayRows =
        {
            Free("L0-F", "Kit_DoorFrame_Wood_DA", "Kit_DoorLeaf_Veneer_DA", true),
            Locked("L0-K", "Kit_DoorFrame_Steel_DA", "Kit_DoorLeaf_Steel_DA", 0),
            ChromeLeaf(Free("OF-F", "Kit_DoorFrame_Steel_DA", "Kit_DoorLeaf_Veneer_DA", false)),
            Locked("OF-K", "Kit_DoorFrame_Steel_DA", "Kit_DoorLeaf_Steel_DA", 0),
            Free("RN-F", "Kit_DoorFrame_Steel_DA", "Kit_DoorLeaf_Ward_DA", false),
            Locked("RN-K", "Kit_DoorFrame_Steel_DA", "Kit_DoorLeaf_SteelRun_DA", 1),   // door vision set A: the Run's F5 lite
            ChromeLeaf(Free("EX-F", "Kit_DoorFrame_Steel_Alu_DA", "Kit_DoorLeaf_Veneer_DA", false)),
            Locked("EX-K", "Kit_DoorFrame_Steel_Alu_DA", "Kit_DoorLeaf_Steel_DA", -1),
        };

        static readonly DoorRow[] Rows =
        {
            TodayRows[0],
            TodayRows[1],
            Kick(Face(ChromeLeaf(Free("OF-F", "Kit_DoorFrame_Steel_DA", "Kit_DoorLeaf_Veneer_DA", false)), VeneerSlot, "Door_Veneer_OfficeMap")),
            Face(Locked("OF-K", "Kit_DoorFrame_Steel_DA", "Kit_DoorLeaf_Steel_DA", 0), EnamelSlot, "Door_Enamel_OfficeMap"),
            TodayRows[4],
            TodayRows[5],
            TodayRows[6],
            TodayRows[7],
            Kick(Trim(Porthole(Free("PL-F", "Kit_DoorFrame_FRP_DA", "Kit_DoorLeaf_FRP_DA", false), "Door_PoolGelcoat"), "Prop_Stainless630")),
            Kick(Trim(Porthole(Locked("PL-K", "Kit_DoorFrame_FRP_DA", "Kit_DoorLeaf_FRPLocked_DA", 0), "Door_PoolGelcoat_Frame"), "Prop_Stainless630")),
            Louvre(Free("BH-F", "Kit_DoorFrame_Steel_DA", "Kit_DoorLeaf_SteelLouvre_DA", false), "Door_BackOfHouse"),
            Louvre(Locked("BH-K", "Kit_DoorFrame_Steel_DA", "Kit_DoorLeaf_SteelLouvreLocked_DA", 0), EnamelSlot),
            FrameFinish(Face(Free("ST-F", "Kit_DoorFrame_Steel_DA", "Kit_DoorLeaf_Steel_PaintedMetal_DA", false), PaintSlot, "Stair_DoorSteel_Map"), SteelBrownSlot, "Stair_DoorFrame"),
            FrameFinish(Locked("ST-K", "Kit_DoorFrame_Steel_DA", "Kit_DoorLeaf_Steel_DA", -1), SteelBrownSlot, "Stair_DoorFrame"),
            // RG7 Reception, the 2.1 m door: option A (the dark-bronze DA leaf, 6 x 34 lite to a 2.010 m glass top) in main's steel DA
            // frame. With Red's A pick these are the rows; with A8 (REC) they are the fallback for a reception opening the map's guard
            // keeps at DoorHeight (a side under ReceptionDoorMinCeiling; never on today's planner), so a 2.1 m opening never gets the
            // 8'0" frame. B swaps the leaf for Kit_DoorLeaf_ReceptionSlot_DA; C uses Locked("RC-K", ..., the almond variant, -1) without plates.
            ReceptionFree("RC-F", "Kit_DoorFrame_Steel_DA", "Kit_DoorLeaf_Reception_DA"),
            ReceptionLocked("RC-K", "Kit_DoorFrame_Steel_DA", "Kit_DoorLeaf_Reception_DA"),
        };

        // RG7 A8 (REC A8 staged, pass 3; it lands only with the map's 8'0" opening, contracts/CONTRACT_map_A8.diff): the same leaf
        // language on an 8'0" door (6 x 34 lite under a 10 in top rail), in the station frames' steel DA frame raised to the 8'0"
        // opening. Hung only where the map built the door 8'0" (Row(member, locked, tall), DoorOpeningTop), never by index.
        static readonly DoorRow[] TallReceptionRows =
        {
            ReceptionFree("RC-F8", "Kit_DoorFrame_SteelTall_DA", "Kit_DoorLeaf_ReceptionTall_DA"),
            ReceptionLocked("RC-K8", "Kit_DoorFrame_SteelTall_DA", "Kit_DoorLeaf_ReceptionTall_DA"),
        };

        internal static DoorRow Row(FrontRoomsDoorMember member, bool locked)
        {
            var i = (int)member * 2 + (locked ? 1 : 0);
            if (!DoorRowsToday) return i >= 0 && i < Rows.Length ? Rows[i] : Rows[locked ? 1 : 0];
            return i >= 0 && i < TodayRows.Length ? TodayRows[i] : TodayRows[locked ? 1 : 0];
        }

        /// <summary>RG7 A8: Row(member, locked), with the 8'0" Reception pair in an 8'0" opening (<paramref name="tallOpening"/>).</summary>
        internal static DoorRow Row(FrontRoomsDoorMember member, bool locked, bool tallOpening) =>
            tallOpening && !DoorRowsToday && member == FrontRoomsDoorMember.Reception ? TallReceptionRows[locked ? 1 : 0] : Row(member, locked);

        // The dormant Single mode spawns today's stop kits (main's GUIDs): the same names without "_DA".
        internal static string Kit(string name, DoorActing acting) =>
            name == null || acting == DoorActing.Double || !name.EndsWith("_DA") ? name : name.Substring(0, name.Length - 3);

        internal static bool Available(DoorRow row, DoorActing acting)
        {
            foreach (var n in new[] { row.frame, row.leaf, row.rose, row.lever, row.escutcheon, row.shell, row.plug, row.knob, row.deadbolt, row.latch, row.strike, row.keyedShell })
                if (n != null && !FrontRoomsKitLibrary.Has(Kit(n, acting))) return false;
            return true;
        }

        internal static Vector3 RootRight(FrontRoomsMapWorld.Door door) =>
            (door.hinge != null && door.hinge.parent != null ? door.hinge.parent.rotation : Quaternion.identity) * door.closed * Vector3.right;

        internal static GameObject Spawn(string kit, Transform parent, Vector3 pos, Quaternion rot, Vector3 scale, string label)
        {
            var go = FrontRoomsKitLibrary.Spawn(kit, parent, pos, rot, scale, false, label, true);
            if (go == null) throw new InvalidOperationException("door kit missing: " + kit);
            // Render-only, whatever the FBX carries.
            foreach (var c in go.GetComponentsInChildren<Collider>(true)) Kill(c);
            Remap(go, label != DoorFrameLabel, false);
            if (kit.StartsWith(WoodFrameKit, StringComparison.Ordinal)) SwapSurface(go, WoodFrameFrom, WoodFrameTo);
            return go;
        }

        /// <summary>Every slot named <paramref name="from"/> on every renderer of a part (all LODs) takes the project surface
        /// <paramref name="to"/> (door wood); a missing surface leaves the slots as they are.</summary>
        internal static void SwapSurface(GameObject go, string from, string to)
        {
            var m = go != null ? FrontRoomsSurfaces.TryGet(to) : null;
            if (m == null) return;
            foreach (var r in go.GetComponentsInChildren<Renderer>(true))
            {
                var mats = r.sharedMaterials;
                var changed = false;
                for (var i = 0; i < mats.Length; i++)
                    if (mats[i] != null && mats[i].name == from) { mats[i] = m; changed = true; }
                if (changed) r.sharedMaterials = mats;
            }
        }

        static Material satin, satinBrass, stainless;
        static bool satinLooked;

        /// <summary>Swap the kits' polished Prop_Chrome for the satin hardware chrome on every renderer of a part (all LODs).</summary>
        internal static void SatinHardware(GameObject go) => Remap(go, false, false);

        /// <summary>
        /// The kit surface swaps at spawn (all LODs): Prop_Chrome to Prop_ChromeSatin on every part; on every door part but
        /// the frame also Prop_Aluminium (the kick / push plates, the deadbolt face) to Prop_StainlessSatin; on the key kit
        /// Prop_Brass to Prop_BrassSatin. A surface that is missing leaves the slot as it is.
        /// </summary>
        internal static void Remap(GameObject go, bool leaf, bool key)
        {
            if (go == null) return;
            if (!satinLooked)
            {
                satinLooked = true;
                satin = FrontRoomsSurfaces.TryGet(HardwareChromeTo);
                satinBrass = FrontRoomsSurfaces.TryGet(KeyBrassTo);
                stainless = FrontRoomsSurfaces.TryGet(LeafPlateTo);
                if (stainless == null) stainless = satin;
            }
            if (satin == null && satinBrass == null && stainless == null) return;
            foreach (var r in go.GetComponentsInChildren<Renderer>(true))
            {
                var mats = r.sharedMaterials;
                var changed = false;
                for (var i = 0; i < mats.Length; i++)
                {
                    if (mats[i] == null) continue;
                    var n = mats[i].name;
                    var to = n == HardwareChromeFrom ? satin : leaf && n == LeafPlateFrom ? stainless : key && n == KeyBrassFrom ? satinBrass : null;
                    if (to != null) { mats[i] = to; changed = true; }
                }
                if (changed) r.sharedMaterials = mats;
            }
        }

        static Vector3 Anchor(FrontRoomsKitLibrary.Info info, string name, Vector3 fallback) =>
            info != null && info.TryAnchor(name, out var p) ? p : fallback;

        /// <summary>The leaf kit's visual pivot Z (its sidecar's pivot_axis anchor; 0 for kits authored about the map's hinge).</summary>
        internal static float LeafPivotZ(DoorRow row, DoorActing acting)
        {
            var info = FrontRoomsKitLibrary.GetInfo(Kit(row.leaf, acting));
            return info != null && info.TryAnchor("pivot_axis", out var p) ? p.z : 0f;
        }

        // Swap two slots' materials on every renderer of a part (the sign's pale colourway).
        static void SwapSlots(GameObject go, string a, string b)
        {
            var ma = FrontRoomsSurfaces.TryGet(a);
            var mb = FrontRoomsSurfaces.TryGet(b);
            if (ma == null || mb == null) return;
            foreach (var r in go.GetComponentsInChildren<Renderer>(true))
            {
                var mats = r.sharedMaterials;
                var changed = false;
                for (var i = 0; i < mats.Length; i++)
                {
                    if (mats[i] == null) continue;
                    if (mats[i].name == a) { mats[i] = mb; changed = true; }
                    else if (mats[i].name == b) { mats[i] = ma; changed = true; }
                }
                if (changed) r.sharedMaterials = mats;
            }
        }

        internal static void Build(FrontRoomsMapWorld map, FrontRoomsMapWorld.Door door, DoorRow row, DoorActing acting, FrontRoomsDoorRig rig, Transform frame, MeshRenderer cube, bool alarmBar)
        {
            var t = rig.transform;
            var leafKit = Kit(row.leaf, acting);
            // RG7: a reception leaf's lite kit keeps its screws on the secure (Level 0) face. The kit (screws on S) has a face-P
            // hand built beside it (the same name with "P" before "_DA"); the map turns face S into the station by its hinge
            // parity on some seeds, and then the P hand takes its place.
            if (row.code != null && row.code.StartsWith("RC", StringComparison.Ordinal) && ReceptionKeySide(map, door, t) == 0
                && leafKit.EndsWith("_DA", StringComparison.Ordinal) && FrontRoomsKitLibrary.Has(leafKit.Substring(0, leafKit.Length - 3) + "P_DA"))
                leafKit = leafKit.Substring(0, leafKit.Length - 3) + "P_DA";
            var leafGo = Spawn(leafKit, t, Vector3.zero, Quaternion.identity, Vector3.one, LeafLabel);
            if (row.leafChrome) SwapSurface(leafGo, LeafBrassFrom, HardwareChromeTo);
            if (row.faceTo != null) SwapSurface(leafGo, row.faceFrom, row.faceTo);
            if (row.trim != null) SwapSurface(leafGo, HardwareChromeTo, row.trim);
            MirrorLeafWear(leafGo);
            var leafInfo = FrontRoomsKitLibrary.GetInfo(leafKit);
            ShadowProxy(rig, cube, leafInfo, row);
            // Door vision (research/door_vision/30_design.md 2.3, 4.2): the leaf's lite (LIVE / DARK, the player-side sight
            // rule) and the peek's Available on the EXAMINE target the kit's sidecar block attached at spawn.
            if (leafInfo != null && leafInfo.HasLite)
            {
                var lite = row.liteRound
                    ? FrontRoomsDoorLite.AttachMap(leafGo, door, t, leafInfo.LiteRect, map, FrontRoomsDoorLite.Shape.Round)
                    : FrontRoomsDoorLite.AttachMap(leafGo, door, t, leafInfo.LiteRect, map);
                var peek = leafGo.GetComponent<FrontRoomsInspectable>();
                if (peek != null && lite != null) peek.Available = lite.PeekAvailableFunc;
            }
            BuildZoneParts(t, row);

            // Face hardware, S (+X, side 0) then P (-X, side 1). Mirror rule: P parts take scale (-1, 1, 1) so a lever still
            // points at the hinge; the plug is never mirrored (G2 §4.1) and its angle is negated on P (§4.7).
            for (var side = 0; side < 2; side++)
            {
                var s = side == 0 ? "_s" : "_p";
                var rot = side == 0 ? FaceS : FaceP;
                var mirror = side == 0 ? Vector3.one : new Vector3(-1f, 1f, 1f);
                var sign = side == 0 ? 1f : -1f;
                var faceLabel = side == 0 ? " s" : " p";
                if (row.locked && row.keyedShell == null)
                {
                    var esc = Anchor(leafInfo, "escutcheon" + s, new Vector3(sign * .022f, .968f, .920f));
                    Trimmed(Spawn(row.escutcheon, t, esc, rot, mirror, "Lock escutcheon" + faceLabel), row);
                    var keyhole = esc + rot * Vector3.Scale(mirror, EscKeyhole);
                    Trimmed(Spawn(row.shell, t, keyhole, rot, mirror, "Lock cylinder" + faceLabel), row);
                    var plug = Spawn(row.plug, t, keyhole, rot, Vector3.one, "Lock plug" + faceLabel);
                    Trimmed(plug, row);
                    rig.SetPlugPart(side, plug.transform, sign);
                    var knob = Spawn(row.knob, t, esc + rot * Vector3.Scale(mirror, EscKnobPivot), rot, mirror, "Lock knob" + faceLabel);
                    Trimmed(knob, row);
                    rig.SetHandle(side, knob.transform, sign);
                }
                else if (!alarmBar)
                {
                    // C16 alarm doors (alarmBar): the exit-alarm push bar is the handle on both faces, so no lever and rose.
                    // A leaf with no rose anchor (a locked-type steel leaf on a free row: ST-F) takes the lever at its latch's
                    // height, as a lever trim's spindle and its latch stand level; every landed free row's leaf has the anchor.
                    var roseY = leafInfo != null && !leafInfo.TryAnchor("rose" + s, out _) && leafInfo.TryAnchor("latchbolt", out var lb) ? lb.y : 1.000f;
                    var rose = Anchor(leafInfo, "rose" + s, new Vector3(sign * .022f, roseY, .920f));
                    Trimmed(Spawn(row.rose, t, rose, rot, mirror, "Lock rose" + faceLabel), row);
                    var lever = Spawn(row.lever, t, rose + rot * Vector3.Scale(mirror, RoseSpindle), rot, mirror, "Lock lever" + faceLabel);
                    Trimmed(lever, row);
                    rig.SetHandle(side, lever.transform, sign);
                    // RG7: the key cylinder on the reception face only (both faces on a door that is not a reception door).
                    if (row.keyedShell != null)
                    {
                        var keySide = ReceptionKeySide(map, door, t);
                        if (keySide < 0 || keySide == side)
                        {
                            var keyhole = Anchor(leafInfo, "cylinder" + s, new Vector3(sign * .022f, 1.000f, .920f)) + rot * new Vector3(0f, 0f, ReceptionCylinderCollar);
                            Trimmed(Spawn(row.keyedShell, t, keyhole, rot, Vector3.one, "Lock cylinder" + faceLabel), row);
                            var plug = Spawn(row.plug, t, keyhole, rot, Vector3.one, "Lock plug" + faceLabel);
                            Trimmed(plug, row);
                            rig.SetPlugPart(side, plug.transform, sign);
                        }
                    }
                }
                // The engraved sign is type: hung only once the graphic-visual line has OKed it (ShowKitType).
                if (ShowKitType && row.signCell >= 0 && FrontRoomsKitLibrary.Has("Kit_DoorSign"))
                {
                    var sign0 = Spawn("Kit_DoorSign", t, Anchor(leafInfo, "sign" + s, new Vector3(sign * .022f, 1.524f, .500f)), rot, Vector3.one, "Door sign" + faceLabel);
                    SetAtlasCell(sign0, SignSlot, null, 2, 2, row.signCell);
                    if (PaleSign(row.signCell)) SwapSlots(sign0, "Prop_PlasticBlack", "Prop_PlasticWhite");
                }
                if (row.plates)
                {
                    // Both faces print the same token (the floor's, DECISIONS #33); the tint is the key that opens the
                    // door from that face (the zone rule's stand-in until M6).
                    var id = FaceIdentity(map, door, side);
                    var plateKit = id.tint == FrontRoomsKeyIdentity.Tint.Blue ? "Kit_DoorNumberPlate_Blue" : id.tint == FrontRoomsKeyIdentity.Tint.White ? "Kit_DoorNumberPlate_White" : "Kit_DoorNumberPlate";
                    if (FrontRoomsKitLibrary.Has(plateKit))
                    {
                        var plate = Spawn(plateKit, t, Anchor(leafInfo, "tagplate" + s, new Vector3(sign * .022f, 1.000f, .790f)), rot, Vector3.one, "Door plate" + faceLabel);
                        SetAtlasCell(plate, KeyTagNoSlot, KeyTagNoFallback, 10, 10, TypeCell(id));
                        rig.SetPlate(side, plate, id);
                    }
                }
            }

            // Bolts on the latch edge (authored along +Z, thrown / extended) and the strike on the frame.
            Transform deadbolt = null;
            if (row.deadbolt != null) deadbolt = Trimmed(Spawn(row.deadbolt, t, Anchor(leafInfo, "deadbolt", new Vector3(0f, 1.000f, .995f)), Quaternion.identity, Vector3.one, "Lock deadbolt"), row).transform;
            var latchAt = Anchor(leafInfo, "latchbolt", new Vector3(0f, row.locked ? .9365f : 1.000f, .995f));
            var latch = Trimmed(Spawn(Kit(row.latch, acting), t, latchAt, Quaternion.identity, Vector3.one, "Lock latch"), row).transform;
            rig.SetBolts(latch, deadbolt);
            var frameInfo = FrontRoomsKitLibrary.GetInfo(Kit(row.frame, acting));
            var strikeAt = Anchor(frameInfo, row.boredStrike ? "strike_bored" : "strike", new Vector3(0f, row.boredStrike ? 1.000f : .968f, .998f));
            // A bored strike takes its one latchbolt, so it stands level with the latch the leaf carries. Every free leaf but one has its
            // latchbolt at the frames' strike_bored height (1.000); ST-F's locked-type steel leaf (Kit_DoorLeaf_Steel_PaintedMetal_DA) has
            // its mortise latchbolt anchor at 0.9365 and takes its lever there (see the rose above), so its bored strike stood 63.5 mm
            // over its latch (the door-break follow-ups' finding). Leaf and frame share the hinge's floor as zero, unscaled in y.
            if (row.boredStrike) strikeAt.y = latchAt.y;
            var strike = Trimmed(Spawn(Kit(row.strike, acting), frame, strikeAt, StrikeTurn, Vector3.one, "Lock strike"), row).transform;
            rig.SetStrike(strike);
        }

        /// <summary>A lock part in its row's trim (the pool's 630 for the satin chrome); today's rows return it untouched.</summary>
        static GameObject Trimmed(GameObject part, DoorRow row)
        {
            if (row.trim != null) SwapSurface(part, HardwareChromeTo, row.trim);
            return part;
        }

        /// <summary>
        /// The Map stage's parts on the leaf rig (zone doors, 2026-11-06; 30_build.md Part M), render-only and riding the rig (and a
        /// break's pose) like the lock parts: HW-DA1's 10 in 630 kick plate on both faces (OF-F, PL-F, PL-K: the plate's back 0.1 mm
        /// off the face at the leaf's kick anchors; face P the _B plate so the two faces never repeat), and the landed pair kit
        /// that fills the leaf's cut-out: the A2 louvre (BH-F, BH-K) or the A1 porthole's moulded ring (PL-F, PL-K), in the row's
        /// finish, never culled (the leaf's LOD2 keeps its cut-out at every distance: the part must cover it).
        /// </summary>
        static void BuildZoneParts(Transform t, DoorRow row)
        {
            if (row.kick && FrontRoomsKitLibrary.Has(KickPlateKit))
            {
                Spawn(KickPlateKit, t, KickS, FaceS, Vector3.one, "Kick plate s");
                if (FrontRoomsKitLibrary.Has(KickPlateKitB)) Spawn(KickPlateKitB, t, new Vector3(-KickS.x, KickS.y, KickS.z), FaceP, Vector3.one, "Kick plate p");
            }
            var part = row.louvre ?? row.ring;
            if (part == null || !FrontRoomsKitLibrary.Has(part)) return;
            var go = Spawn(part, t, row.louvre != null ? LouvreAt : RingAt, PairKitTurn, PairKitScale, row.louvre != null ? "Leaf louvre" : "Leaf porthole ring");
            if (row.partFace != null)
            {
                var from = row.louvre != null ? PaintSlot : "Door_PoolGelcoat";
                if (row.partFace != from) SwapSurface(go, from, row.partFace);
            }
            NeverCull(go);
        }

        /// <summary>A part's LODGroup keeps its last level at any distance (no cull: it covers a cut-out the leaf always has).</summary>
        static void NeverCull(GameObject go)
        {
            var g = go != null ? go.GetComponent<LODGroup>() : null;
            if (g == null) return;
            var lods = g.GetLODs();
            if (lods.Length == 0 || lods[lods.Length - 1].screenRelativeTransitionHeight <= 0f) return;
            lods[lods.Length - 1].screenRelativeTransitionHeight = 0f;
            g.SetLODs(lods);
        }

        static readonly System.Collections.Generic.HashSet<Texture> mirroredWear = new System.Collections.Generic.HashSet<Texture>();
        static readonly int LeafWearMapId = Shader.PropertyToID("_FR_LeafWearMap");

        /// <summary>
        /// The map members' leaf-wear masks (DoorWear_*Map, Tools/lookdev/gen_door_wear_map.py) sample u = +Z on face S and -Z on
        /// face P (the kit leaves' metre UVs): their sampler mirrors u, so both faces of a double-acting leaf read the latch edge
        /// at u 1. Set once per mask texture (the surface importer gives every surface texture Repeat; only these masks are
        /// mirrored, and only the map members' faces carry them). Today's rows carry no leaf-wear mask: nothing changes for them.
        /// </summary>
        internal static void MirrorLeafWear(GameObject go)
        {
            if (go == null) return;
            foreach (var r in go.GetComponentsInChildren<Renderer>(true))
            {
                var mats = r.sharedMaterials;
                for (var i = 0; i < mats.Length; i++)
                {
                    var m = mats[i];
                    if (m == null || !m.HasProperty(LeafWearMapId) || !m.IsKeywordEnabled("_FR_LEAFWEAR")) continue;
                    var tex = m.GetTexture(LeafWearMapId);
                    if (tex == null || mirroredWear.Contains(tex) || !tex.name.StartsWith("DoorWear_", StringComparison.Ordinal) || !tex.name.EndsWith("Map", StringComparison.Ordinal)) continue;
                    tex.wrapModeU = TextureWrapMode.Mirror;
                    mirroredWear.Add(tex);
                }
            }
        }

        // A shadows-only cube in the leaf's slab (SPEC §1.7): no collider at all (the map's own cube mesh, no primitive).
        // Door vision (30_design 1.4): a lited leaf's proxy is the same box with a hole over the visible glass (one shared
        // mesh per form, about 32 triangles), so a shadowed lamp behind the door throws a lit rectangle through the lite.
        // Map stage (zone doors, 2026-11-06): the porthole's proxy has a round hole (a 32-gon over the clear 16 in), and a louvre
        // leaf's proxy a second hole over the louvre (light passes its blades, never a view), so the shadows match the leaf.
        // Door shadow proxy fix (2026-12-05; the door motion pass's diagnosis, Red's question 13:3x): out of its frame the box is
        // LeafShadowInset inside its own leaf's slab faces (ShadowHalf: 36 mm on every 44 mm map leaf), not 0.10 m round it. 28 mm
        // proud, its top, ends and hole reveals stood out of the leaf's faces as ledges and shaded the opening leaf (a dark wedge
        // from the hinge-side top, a saw-tooth edge): URP's caster bias moves each face along its own normal, so no bias takes a
        // ledge away. Inside the slab no proxy face can come between a lamp and a face of its leaf. While the leaf is latched the
        // box keeps SPEC's 0.10 m (LeafShadowShutThickness; the frame hides its ledges there): against the map lamps' caster bias
        // (5.5-6.7 cm at a 1024 slice) the shut leaf's own 44 mm slab let light through onto the far side's saddle, jambs and
        // hardware (the one own look, notes.md part b). The rig switches the X (FrontRoomsDoorRig.SetLeafShadow). Y and Z, the
        // holes, the A8 stretch, the material and receiveShadows are as before; the holed meshes stay one per form at
        // FrontRoomsDoorLite.HoledShadowThickness and the transform scales their X (the holes run along X, so they stay exact).
        static void ShadowProxy(FrontRoomsDoorRig rig, MeshRenderer cube, FrontRoomsKitLibrary.Info leafInfo, DoorRow row)
        {
            var filter = cube != null ? cube.GetComponent<MeshFilter>() : null;
            if (filter == null || filter.sharedMesh == null) return;
            var go = new GameObject(LeafShadowLabel);
            go.transform.SetParent(rig.transform, false);
            var holed = leafInfo != null && leafInfo.HasLite;
            // RG7 A8: a lited leaf taller than the proxy box (the 8'0" reception leaf tops at 2.435 m): the holed box (0.015-2.095 m)
            // is stretched in Y to the leaf's top and its hole given in the unstretched frame, so the hole lands on the lite
            // (1.308-2.172 m) and the 10 in top rail casts; unstretched, the rail threw no shadow and a band over the lite's top did.
            // Every other lited leaf tops at 2.095 m (stretch 1): its proxy is exactly as before.
            var stretch = holed && row.louvre == null && !row.liteRound && leafInfo.Max.y > ShadowTop + .01f
                ? (leafInfo.Max.y - ShadowBottom) / (ShadowTop - ShadowBottom) : 1f;
            var lite = holed ? leafInfo.LiteRect : Vector4.zero;
            if (stretch != 1f)
            {
                lite.z = ShadowBottom + (lite.z - ShadowBottom) / stretch;
                lite.w = ShadowBottom + (lite.w - ShadowBottom) / stretch;
            }
            // X: open (inside the slab) and shut (SPEC's box); the holed meshes are built HoledShadowThickness thick.
            var half = ShadowHalf(leafInfo);
            var openX = holed ? 2f * half / FrontRoomsDoorLite.HoledShadowThickness : 2f * half;
            var shutX = holed ? LeafShadowShutThickness / FrontRoomsDoorLite.HoledShadowThickness : LeafShadowShutThickness;
            go.transform.localPosition = holed ? new Vector3(0f, ShadowBottom * (1f - stretch), 0f) : ShadowCentre;
            go.transform.localScale = holed ? new Vector3(shutX, stretch, 1f) : new Vector3(shutX, ShadowSizeY, ShadowSizeZ);
            go.AddComponent<MeshFilter>().sharedMesh = !holed ? filter.sharedMesh
                : row.liteRound ? FrontRoomsDoorLite.HoledShadowBoxRound(lite)
                : row.louvre != null ? FrontRoomsDoorLite.HoledShadowBox(lite, LouvreHole)
                : FrontRoomsDoorLite.HoledShadowBox(lite);
            var r = go.AddComponent<MeshRenderer>();
            r.sharedMaterial = cube.sharedMaterial;
            r.shadowCastingMode = ShadowCastingMode.ShadowsOnly;
            r.receiveShadows = false;
            rig.SetLeafShadow(go.transform, openX, shutX);
        }

        /// <summary>The half-thickness (X) of a leaf's shadow proxy: its slab's (SlabHalf) less LeafShadowInset, so every face of the
        /// proxy lies inside its leaf (0.018 m on every map leaf today).</summary>
        internal static float ShadowHalf(FrontRoomsKitLibrary.Info leafInfo) => SlabHalf(leafInfo) - LeafShadowInset;

        /// <summary>A leaf kit's slab half-thickness from its sidecar: the least |X| of its slab-face anchors (SlabFaceAnchors), else
        /// SlabHalfFallback. Never the kit's bounds: they take in what stands proud of the slab (the veneer leaf's lite bead at +-0.028,
        /// the steel lite frames at +-0.0245, the leaves' own plates at +-0.0233).</summary>
        internal static float SlabHalf(FrontRoomsKitLibrary.Info leafInfo)
        {
            var half = float.MaxValue;
            if (leafInfo != null)
                for (var i = 0; i < SlabFaceAnchors.Length; i++)
                    if (leafInfo.TryAnchor(SlabFaceAnchors[i], out var p) && Mathf.Abs(p.x) >= SlabFaceMin) half = Mathf.Min(half, Mathf.Abs(p.x));
            return half < float.MaxValue ? half : SlabHalfFallback;
        }

        // The key identity a face's plate shows: the zone on that face's side (the key rule's stand-in until M6).
        static FrontRoomsKeyIdentity FaceIdentity(FrontRoomsMapWorld map, FrontRoomsMapWorld.Door door, int side)
        {
            var probe = door.position + RootRight(door) * (side == 0 ? 1f : -1f) * (MapGrid.CellSize * .5f);
            var cell = map.CellOf(probe);
            // The key that opens a locked door from that face (the map's KeyZoneAt: the zone's key, or on a floor-key floor
            // the floor key, FloorKeyZone, so the plates agree with the one key of A13 / M3).
            var zone = map.Cache != null ? map.KeyZoneAt(cell) : cell;
            return FrontRoomsKeyIdentity.Stub(zone);
        }

        static MaterialPropertyBlock block;

        /// <summary>Show atlas cell n on every renderer submesh of a part whose material is the slot (or its fallback).</summary>
        internal static void SetAtlasCell(GameObject part, string slot, string fallback, int cols, int rows, int n) => SetAtlasCell(part, slot, fallback, cols, rows, n, false);

        /// <summary>
        /// whole = true: every UV of the part samples the middle of cell n (scale 0), for parts whose quads sit on several
        /// cells at once (the key rack's and cabinet's hook labels) when they must all show one cell (the blank).
        /// </summary>
        internal static void SetAtlasCell(GameObject part, string slot, string fallback, int cols, int rows, int n, bool whole)
        {
            if (part == null) return;
            n = Mathf.Clamp(n, 0, cols * rows - 1);
            var st = whole
                ? new Vector4(0f, 0f, ((n % cols) + .5f) / cols, 1f - ((n / cols) + .5f) / rows)
                : CellST(cols, rows, n);
            SetAtlasST(part, slot, fallback, st);
        }

        /// <summary>The _BaseMap_ST that shows cell n on a quad shipped on cell 0: a pure offset.</summary>
        internal static Vector4 CellST(int cols, int rows, int n) => new Vector4(1f, 1f, (n % cols) / (float)cols, -(n / cols) / (float)rows);

        /// <summary>Set _BaseMap_ST on every renderer submesh of a part whose material is the slot (or its fallback): SetAtlasCell,
        /// and the desk fob's STAIR A band (FrontRoomsKeyIdentity.DeskFobST), which is not a whole cell.</summary>
        internal static void SetAtlasST(GameObject part, string slot, string fallback, Vector4 st)
        {
            if (part == null) return;
            if (block == null) block = new MaterialPropertyBlock();
            foreach (var r in part.GetComponentsInChildren<MeshRenderer>(true))
            {
                var mats = r.sharedMaterials;
                for (var i = 0; i < mats.Length; i++)
                {
                    if (mats[i] == null) continue;
                    var name = mats[i].name;
                    if (name != slot && name != fallback) continue;
                    r.GetPropertyBlock(block, i);
                    block.SetVector("_BaseMap_ST", st);
                    r.SetPropertyBlock(block, i);
                }
            }
        }

        internal static void Kill(Object o)
        {
            if (o == null) return;
            if (Application.isPlaying) Object.Destroy(o); else Object.DestroyImmediate(o);
        }
    }
}
