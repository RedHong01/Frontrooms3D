using System;
using System.Collections.Generic;
using UnityEngine;

/// <summary>
/// The title stream's computer room (line game visual, stage FAM-COMPUTER of the title families, 2026-11-13): scene 4's SP3 computer
/// room (60_build G3-a1 / G3-b, K3's ComputerRoomNew) as a room of the stream. Red, this line's chat, 2026-11-13 00:06:36 and 00:06:52
/// (verbatim in Documentation/TITLE_SEQUENCE.md, "The computer room (SP3) in the stream"): add the computer room first (the
/// recommendation), then every room: the four rooms of scene 4 the port audit offered become rooms of the title stream, on Red's
/// wish of 2026-11-04 09:13:40 (the rooms already designed become rooms of the opening infinite-stream title). It is a vignette of
/// that room, not a new design of it: scene 4's kits (P16 part 1) in Level 0's own field, on the stream's 12 x 11.5 x 2.9 m slot.
///
/// What the room is (room space: x across, faces +-5.62; z from the entrance door line, the far door line 12; y up from the floor):
///   - the ACCESS FLOOR over the whole room: G1's 3 m cells of 600 mm panels (Kit_AccessFloor_Cell_3m), the cold aisles' rows of 25 %
///     perforated air panels in front of both cabinet rows (Kit_AccessFloor_CellPerf_3m, x +-2.4..3.0, z 3..9) and one cell with a
///     panel out by the console (Kit_AccessFloor_CellOpen_3m: the 0.30 m plenum under it, pedestals, cable bundles, a power whip; its
///     panel set down beside the hole with the twin suction-cup lifter on it). The panels meet the door thresholds flush: the
///     structural slab is depressed 0.30 m under the floor (period practice for a purpose-built machine room), so the title camera's
///     eye stays 1.62 m over the floor it crosses and the handoff's body lands on it;
///   - two ROWS of 1989 system cabinets facing each other across a 6 m operator floor, their fronts on x +-3.0 (a 0.9-1.8 m service
///     aisle behind each): processor, disk and communications cabinets with their lit operator panels, a power distribution cabinet
///     at each row's entrance end, a top-loading disk pack drive closing the right row; tall (1.83), short (1.52) and low (0.95)
///     units and the charcoal doors break the rows' skyline (G3-a1's note);
///   - the TAPE STRING on the far wall left of the far door, facing the room (the title camera meets the reel windows face on for
///     the whole crawl): two vacuum-column 9-track drives with their file and machine reels at the units' anchors, a third with its
///     reels baked, the cartridge drive; the tape cart parked in front of them; the halon pair in the far corner;
///   - right of the far door: the tape library rack and the downflow unit (CRAC) with its panel; a circular chart recorder on the
///     right wall by it at 1.5 m;
///   - at the entrance: the operator's console on the left (an office desk with two character terminals, their keyboards, the
///     printout stack, the task chair; the wide-carriage console printer on its stand beside it; the second chart recorder on the
///     left wall above them at 1.5 m), the band printer as an island on the right with its forms (an open carton by its paper door,
///     a spare carton by the wall);
///   - a power-off station with the halon abort and manual release beside each door at 1.2 m (Kit_EPOStation_Halon), the entrance's
///     right of the pair, the far door's left.
/// Finishes: Level 0's own (the slot's paper walls and lay-in ceiling: scene 4's SP3 is Level 0's field), the slot's raised rails
/// put away (the game's Level 0 walls have no base), the slot's carpet put away (the access floor takes its place; an invisible
/// deck collider takes the carpet box's).
/// Lamps: the slot's twelve L03 at Level 0's colour, output and range (scene 4's computer room hangs the game's L03, one a cell),
/// in the stream's lamp logic (strike, rise, steady, failing, dead, dimmed behind a shut door, the 1.2 s fade at the start door);
/// a maintained machine room's odds (2 % dead, 6 % failing). Row 4 (FamilyShadows): the stream picks the L03 over the rows and the
/// console to cast, tight (ApplyShadowRoles, from this room's occluders). The machines' indicator lenses (Prop_CompIndicator) are
/// emissive and steady: nothing here ticks, nothing blinks (photosafety, rule A).
/// The player after the handoff is the game's CharacterController: every machine stands on its own body collider (the kits'
/// sidecars); the cartons, the set-down panel and the open hole take invisible guard boxes (as the pool's edge guards), so nobody
/// walks on a carton or drops into the plenum; the walk line (x 0, door to door) and the doors' leaf sweeps (x +-1.25, 1.2 m in
/// from each door line) stay clear.
/// The phone tier (FrontRoomsTrofferKit.PhoneTier): every kit starts at its LOD1 from the near plane (LOD0 dropped, as the door
/// break, the ALARM ZONE tell and the transitions' props on phones) and keeps its authored LOD2 and cull distances (times the
/// quality level's LOD bias); the room's own new surfaces take their _Phone twins (Prop_CompAtlas, Prop_CompIndicator,
/// Prop_PerfSteel, Prop_AccessFloor: as FrontRoomsStructuresAssets loads them for scene 4's phone tier).
/// Cut or flattened to fit the slot (scene 4's room is 12 x 9 m on a +0.30 deck): the step, the 1:12 ramp, its nosing and the deck's
/// edge trim (the floor is flush with the doors); the console's place by scene 4's arch (it stands by the entrance); one cabinet of
/// scene 4's fifteen; the rows run along the doors' axis instead of across the room (the walk line runs door to door).
/// The family (TitleFamily.Computer) is found by name so this file compiles before the stream's enum carries it (ComputerFamily).
/// Everything is render only but the kits' body colliders, the deck and the guards. ASCII only, no C# tuples.
/// </summary>
public static partial class FrontRoomsTitleVignettes
{
    // ---------------------------------------------------------------------------------------------------------- the plan
    /// <summary>The cabinet rows' fronts (x +-): the operator floor between them, the cold aisles' perforated panels in front of them
    /// (the cells' perforated row lands on x +-2.4..3.0 with the 3 m cells centred on x +-1.5).</summary>
    public const float ComputerRowFront = 3.0f;
    /// <summary>The rows' first unit edge (z) and their pitch (0.76 m units with a 10 mm joint).</summary>
    public const float ComputerRowZ0 = 3.4f, ComputerPitch = .77f;
    /// <summary>The rows from the entrance to the far end (fronts on the operator floor).</summary>
    static readonly string[] ComputerRowLeft =
    {
        "Kit_SystemCabinet_PDU", "Kit_SystemCabinet_CPU", "Kit_SystemCabinet_CPU_Charcoal", "Kit_SystemCabinet_Disk",
        "Kit_SystemCabinet_Disk", "Kit_SystemCabinet_Disk_Charcoal", "Kit_SystemCabinet_Comms",
    };
    static readonly string[] ComputerRowRight =
    {
        "Kit_SystemCabinet_PDU", "Kit_SystemCabinet_Comms", "Kit_SystemCabinet_CPU_Charcoal", "Kit_SystemCabinet_Disk_Charcoal",
        "Kit_SystemCabinet_CPU", "Kit_SystemCabinet_Disk", "Kit_SystemCabinet_DiskPack",
    };
    /// <summary>The tape string on the far wall, from the far door outward (x of the first unit's centre, then the pitch): the hero
    /// drive with its reels nearest the walk line.</summary>
    static readonly string[] ComputerTapes = { "Kit_TapeDrive_Reel", "Kit_TapeDrive_Reel", "Kit_TapeDrive_Reel_Static", "Kit_TapeDrive_Cartridge" };
    public const float ComputerTapeX0 = -2.18f;
    /// <summary>The power-off stations (x +- beside the door casings, mount height on the end walls).</summary>
    public const float ComputerEpoX = 1.52f, ComputerEpoMount = 1.2f;
    /// <summary>The far wall's right half: the tape library rack and the downflow unit (x of their centres).</summary>
    public const float ComputerRackX = 1.95f, ComputerCracX = 3.52f;
    /// <summary>The circular chart recorders' mount (1.5 m, as scene 4's) on the left wall by the console and the right wall by the
    /// downflow unit (z).</summary>
    public const float ComputerChartMount = 1.5f, ComputerChartLeftZ = 2.9f, ComputerChartRightZ = 10.55f;
    /// <summary>The console desk's centre (yaw 180: the operator sits on its entrance side, facing the room).</summary>
    public static readonly Vector3 ComputerConsole = new Vector3(-3.3f, 0f, 2.05f);
    /// <summary>The band printer island's centre (yaw 270: its front to the operator floor).</summary>
    public static readonly Vector3 ComputerPrinter = new Vector3(3.25f, 0f, 2.0f);
    /// <summary>The open cell (its panel out at the cell's (-0.6, +0.6), yaw 0): the hole at x -2.4..-1.8, z 1.8..2.4.</summary>
    public static readonly Vector2 ComputerOpenCell = new Vector2(-1.5f, 1.5f);
    /// <summary>The guards' height: over the controller's 0.3 m step, under any eye.</summary>
    public const float ComputerGuardHeight = 1.0f;
    /// <summary>The slot's L03 for this room: Level 0's colour, output and range; a maintained machine room's odds.</summary>
    public const float ComputerLampIntensity = 5.2f, ComputerLampRange = 10f, ComputerDeadChance = .02f, ComputerUnstableChance = .06f;

    /// <summary>The family this room stands for in the stream: TitleFamily.Computer, found by name so this file compiles on a tree
    /// whose enum does not carry it yet (until then Office, the family whose slot and doors a look harness lends it).</summary>
    public static FrontRoomsRoomStream.TitleFamily ComputerFamily
    {
        get
        {
            FrontRoomsRoomStream.TitleFamily f;
            return Enum.TryParse("Computer", false, out f) ? f : FrontRoomsRoomStream.TitleFamily.Office;
        }
    }

    /// <summary>True when the computer room can be built in this project (its kits and the access floor's surface are present):
    /// Available(TitleFamily.Computer) returns this.</summary>
    public static bool ComputerAvailable =>
        FrontRoomsKitLibrary.Has("Kit_SystemCabinet_CPU") && FrontRoomsKitLibrary.Has("Kit_TapeDrive_Reel")
        && FrontRoomsKitLibrary.Has("Kit_AccessFloor_Cell_3m") && FrontRoomsSurfaces.TryGet("Prop_AccessFloor") != null;

    // ---------------------------------------------------------------------------------------------------------- the room
    static FrontRoomsTitleVignette Computer(Transform bank, int seed)
    {
        var v = Begin(ComputerFamily, bank, "Computer room SP3");
        var t = v.root.transform;
        // Level 0's own finish (scene 4's SP3), the access floor instead of the carpet, no raised rails.
        v.wall = null;
        v.floor = null;
        v.ceiling = null;
        v.hideShellFloor = true;
        v.hideBaseboards = true;
        v.reflectionZone = "Level0";
        // The slot's twelve L03 in the stream's lamp logic.
        v.ownLamps = false;
        v.lampColor = new Color(1f, .96f, .88f);
        v.lensColor = v.lampColor;
        v.slotIntensity = ComputerLampIntensity;
        v.slotRange = ComputerLampRange;
        v.deadChance = ComputerDeadChance;
        v.unstableChance = ComputerUnstableChance;
        var kits = new List<GameObject>(72);
        var deck = new GameObject("computer deck").transform;
        deck.SetParent(t, false);
        var machines = new GameObject("computer machines").transform;
        machines.SetParent(t, false);
        ComputerDeck(deck, seed, kits);
        ComputerRows(machines, kits);
        ComputerFarEnd(machines, seed, kits);
        ComputerEntrance(machines, kits);
        if (Phone)
            for (var i = 0; i < kits.Count; i++)
            {
                ComputerReducedTier(kits[i]);
                ComputerPhoneSurfaces(kits[i]);
            }
        // Row 4: the L03 over the machines cast, tight (the stream picks them from these: ApplyShadowRoles); the deck's cells are
        // not furniture.
        v.occluders = Occluders(t, machines);
        return v;
    }

    // ---------------------------------------------------------------------------------------------------------- the access floor
    /// <summary>The floor: sixteen 3 m cells (x centres +-1.5, +-4.5; z centres 1.5 .. 10.5), the cold aisles' perforated cells, the
    /// open cell and its set-down panel, an invisible deck collider in the carpet box's place and the hole's guard.</summary>
    static void ComputerDeck(Transform deck, int seed, List<GameObject> kits)
    {
        var rng = new System.Random(seed ^ 0x51ED27);
        for (var i = 0; i < 4; i++)
            for (var j = 0; j < 4; j++)
            {
                var x = -4.5f + 3f * i;
                var z = 1.5f + 3f * j;
                var at = new Vector3(x, 0f, z);
                string kit;
                float yaw;
                if (Mathf.Abs(x - ComputerOpenCell.x) < .01f && Mathf.Abs(z - ComputerOpenCell.y) < .01f)
                {
                    kit = "Kit_AccessFloor_CellOpen_3m";
                    yaw = 0f;
                }
                else if (Mathf.Abs(Mathf.Abs(x) - 1.5f) < .01f && (j == 1 || j == 2))
                {
                    // the cell's perforated row is its z -1.2 row: yaw 90 puts it on x -2.7 (left), 270 on x +2.7 (right)
                    kit = "Kit_AccessFloor_CellPerf_3m";
                    yaw = x < 0f ? 90f : 270f;
                }
                else
                {
                    // each panel is its own lot and a quarter turn of the laminate: a quarter turn of the cell varies them more
                    kit = "Kit_AccessFloor_Cell_3m";
                    yaw = 90f * rng.Next(4);
                }
                var go = FrontRoomsKitLibrary.Spawn(kit, deck, at, yaw, null, false, "computer deck cell " + i + "." + j, false);
                if (go != null) kits.Add(go);
            }
        // The cell's panel set down beside its hole, the lifter on it (scene 4's event).
        var panel = FrontRoomsKitLibrary.Spawn("Kit_FloorTileLifted_Flat", deck, new Vector3(-2.1f, 0f, 2.86f), 8f, null, false, "computer panel set down", false);
        if (panel != null) kits.Add(panel);
        // The carpet box's collider (the slot's carpet is put away), its top at the panels' faces.
        ComputerBox(deck, "computer deck collider", new Vector3(0f, -.12f, L * .5f), new Vector3(W, .24f, L + .04f));
        // The hole and the panel beside it: a guard over both (nobody steps into the plenum or onto the lifter).
        ComputerGuard(deck, "computer deck guard open cell", -2.50f, -1.70f, 1.78f, 3.27f);
    }

    // ---------------------------------------------------------------------------------------------------------- the rows
    static void ComputerRows(Transform parent, List<GameObject> kits)
    {
        for (var s = -1; s <= 1; s += 2)
        {
            var row = s < 0 ? ComputerRowLeft : ComputerRowRight;
            for (var k = 0; k < row.Length; k++)
            {
                var info = FrontRoomsKitLibrary.GetInfo(row[k]);
                var depth = info != null ? info.Depth : .86f;
                var at = new Vector3(s * (ComputerRowFront + depth * .5f), 0f, ComputerRowZ0 + ComputerPitch * (k + .5f));
                // front +Z to the operator floor: yaw 90 on the left (+x), 270 on the right (-x)
                var go = FloorKit(parent, row[k], at, s < 0 ? 90f : 270f, "computer row " + (s < 0 ? "left " : "right ") + k);
                if (go != null) kits.Add(go);
            }
        }
    }

    // ---------------------------------------------------------------------------------------------------------- the far end
    static void ComputerFarEnd(Transform parent, int seed, List<GameObject> kits)
    {
        var rng = new System.Random(seed ^ 0x7A9E5);
        // The tape string, facing the room (yaw 180), its backs 10 mm off the far wall; the live drives' reels at their anchors.
        for (var k = 0; k < ComputerTapes.Length; k++)
        {
            var unit = ComputerBackToFar(parent, ComputerTapes[k], ComputerTapeX0 - ComputerPitch * k, "computer tape drive " + k, kits);
            if (unit != null && ComputerTapes[k] == "Kit_TapeDrive_Reel")
            {
                ComputerReel(parent, unit, "reelFile", "Kit_TapeReel_File", (float)rng.NextDouble() * 360f, "computer tape reel file " + k, kits);
                ComputerReel(parent, unit, "reelMachine", "Kit_TapeReel_Machine", (float)rng.NextDouble() * 360f, "computer tape reel machine " + k, kits);
            }
        }
        // The halon pair in the far left corner, past the string.
        ComputerBackToFar(parent, "Kit_HalonCylinder_Pair", -5.22f, "computer halon pair", kits);
        // Right of the far door: the tape library rack, the downflow unit.
        ComputerBackToFar(parent, "Kit_TapeRack", ComputerRackX, "computer tape rack", kits);
        ComputerBackToFar(parent, "Kit_CRACUnit", ComputerCracX, "computer downflow unit", kits);
        // The tape cart parked in front of the string (between the rack and the drives' service zone), a little askew.
        ComputerAdd(kits, FloorKit(parent, "Kit_TapeCart", new Vector3(-3.3f, 0f, 10.35f), 6f, "computer tape cart"));
        // The far door's power-off station, left of the pair; the chart recorder on the right wall by the downflow unit.
        ComputerAdd(kits, WallKit(parent, "Kit_EPOStation_Halon", new Vector3(-ComputerEpoX, ComputerEpoMount, L - EndFace), Vector3.back, "computer power-off station far"));
        ComputerAdd(kits, WallKit(parent, "Kit_ChartRecorder", new Vector3(SideFace, ComputerChartMount, ComputerChartRightZ), Vector3.left, "computer chart recorder right"));
    }

    /// <summary>A floor unit with its back 10 mm off the far wall, facing the room (yaw 180), at x.</summary>
    static GameObject ComputerBackToFar(Transform parent, string kit, float x, string label, List<GameObject> kits)
    {
        var info = FrontRoomsKitLibrary.GetInfo(kit);
        var back = info != null ? info.Min.z : -.4f;
        var go = FloorKit(parent, kit, new Vector3(x, 0f, L - EndFace - .01f + back), 180f, label);
        ComputerAdd(kits, go);
        return go;
    }

    /// <summary>A reel at a tape drive's sidecar anchor (the reel kit's origin is the anchor, the unit's yaw), turned about its own
    /// axis to rest at its own angle.</summary>
    static void ComputerReel(Transform parent, GameObject unit, string anchor, string reel, float roll, string label, List<GameObject> kits)
    {
        var info = FrontRoomsKitLibrary.GetInfo("Kit_TapeDrive_Reel");
        Vector3 local;
        if (info == null || !info.TryAnchor(anchor, out local)) return;
        var at = parent.InverseTransformPoint(unit.transform.TransformPoint(local));
        var rotation = unit.transform.localRotation * Quaternion.Euler(0f, 0f, roll);
        ComputerAdd(kits, FrontRoomsKitLibrary.Spawn(reel, parent, at, rotation, null, false, label, false));
    }

    // ---------------------------------------------------------------------------------------------------------- the entrance
    static void ComputerEntrance(Transform parent, List<GameObject> kits)
    {
        // The console: the desk with the operator's side to the entrance, two terminals and their keyboards, the printout stack,
        // the chair pushed back and turned a little; the console printer on its stand beside it.
        var desk = ComputerConsole;
        ComputerAdd(kits, FloorKit(parent, "Kit_OfficeDesk", desk, 180f, "computer console desk"));
        const float Top = .74f;
        // the keyboard at the terminal's own anchor, 25 mm further toward the operator (scene 4's console: 0.325 m in front)
        var termInfo = FrontRoomsKitLibrary.GetInfo("Kit_DataTerminal");
        Vector3 keys;
        if (termInfo == null || !termInfo.TryAnchor("keyboard", out keys)) keys = new Vector3(0f, 0f, .3f);
        keys += new Vector3(0f, 0f, .025f);
        var turn = Quaternion.Euler(0f, 180f, 0f);
        var terminals = new[] { new Vector3(desk.x - .45f, Top, desk.z + .11f), new Vector3(desk.x + .15f, Top, desk.z + .11f) };
        for (var k = 0; k < terminals.Length; k++)
        {
            ComputerAdd(kits, FloorKit(parent, "Kit_DataTerminal", terminals[k], 180f, "computer console terminal " + k));
            ComputerAdd(kits, FrontRoomsKitLibrary.Spawn("Kit_Keyboard", parent, terminals[k] + turn * keys, 180f, null, false, "computer console keyboard " + k, false));
        }
        ComputerAdd(kits, FrontRoomsKitLibrary.Spawn("Kit_FanfoldBox_Stack", parent, new Vector3(desk.x + .54f, Top, desk.z + .07f), 172f, null, false, "computer console printout", false));
        ComputerAdd(kits, FloorKit(parent, "Kit_TaskChair", new Vector3(desk.x - .15f, 0f, desk.z - .80f), 18f, "computer console chair"));
        ComputerAdd(kits, FloorKit(parent, "Kit_DotMatrixPrinter_OnStand", new Vector3(desk.x - 1.52f, 0f, desk.z), 180f, "computer console printer"));
        // The left wall's chart recorder by the console, at 1.5 m.
        ComputerAdd(kits, WallKit(parent, "Kit_ChartRecorder", new Vector3(-SideFace, ComputerChartMount, ComputerChartLeftZ), Vector3.right, "computer chart recorder left"));
        // The band printer as an island, its front (lid window, panel, paper door) to the operator floor; its forms carton by its
        // paper door, a spare carton by the right wall; guards over the cartons (no collider of their own, under a step's height).
        var p = ComputerPrinter;
        ComputerAdd(kits, FloorKit(parent, "Kit_LinePrinter", p, 270f, "computer band printer"));
        ComputerAdd(kits, FrontRoomsKitLibrary.Spawn("Kit_FanfoldBox", parent, new Vector3(p.x, 0f, p.z + .95f), 283f, null, false, "computer band printer forms", false));
        ComputerGuard(parent, "computer guard forms", p.x - .30f, p.x + .30f, p.z + .66f, p.z + 1.24f);
        ComputerAdd(kits, FrontRoomsKitLibrary.Spawn("Kit_FanfoldBox", parent, new Vector3(4.95f, 0f, .80f), 352f, null, false, "computer spare forms", false));
        ComputerGuard(parent, "computer guard spare forms", 4.66f, 5.24f, .52f, 1.08f);
        // The entrance's power-off station, right of the pair.
        ComputerAdd(kits, WallKit(parent, "Kit_EPOStation_Halon", new Vector3(ComputerEpoX, ComputerEpoMount, EndFace), Vector3.forward, "computer power-off station entrance"));
    }

    // ---------------------------------------------------------------------------------------------------------- helpers
    static void ComputerAdd(List<GameObject> kits, GameObject go)
    {
        if (go != null) kits.Add(go);
    }

    /// <summary>An invisible box collider (room space centre and size).</summary>
    static void ComputerBox(Transform parent, string name, Vector3 centre, Vector3 size)
    {
        var go = new GameObject(name);
        go.transform.SetParent(parent, false);
        go.transform.localPosition = centre;
        go.AddComponent<BoxCollider>().size = size;
    }

    /// <summary>An invisible guard standing on the floor over a plan rectangle, ComputerGuardHeight tall.</summary>
    static void ComputerGuard(Transform parent, string name, float x0, float x1, float z0, float z1)
    {
        ComputerBox(parent, name, new Vector3((x0 + x1) * .5f, ComputerGuardHeight * .5f, (z0 + z1) * .5f), new Vector3(x1 - x0, ComputerGuardHeight, z1 - z0));
    }

    static readonly Dictionary<Material, Material> computerPhoneTwins = new Dictionary<Material, Material>();

    /// <summary>The phone tier: every slot of the kit that has a _Phone twin in Resources/Surfaces takes it (the structures surfaces'
    /// half-size maps); the others keep theirs.</summary>
    static void ComputerPhoneSurfaces(GameObject kit)
    {
        if (kit == null) return;
        var renderers = kit.GetComponentsInChildren<Renderer>(true);
        for (var i = 0; i < renderers.Length; i++)
        {
            var r = renderers[i];
            var mats = r.sharedMaterials;
            var changed = false;
            for (var k = 0; k < mats.Length; k++)
            {
                var m = mats[k];
                if (m == null) continue;
                Material twin;
                if (!computerPhoneTwins.TryGetValue(m, out twin))
                {
                    twin = m.name.EndsWith("_Phone", StringComparison.Ordinal) ? null : FrontRoomsSurfaces.TryGet(m.name + "_Phone");
                    computerPhoneTwins[m] = twin;
                }
                if (twin == null) continue;
                mats[k] = twin;
                changed = true;
            }
            if (changed) r.sharedMaterials = mats;
        }
    }

    /// <summary>The phone tier: the kit's LOD1 takes LOD0's place from the near plane (down to LOD1's own switch), LOD0's renderers go
    /// off; its LOD2 and cull keep their authored distances.</summary>
    static void ComputerReducedTier(GameObject kit)
    {
        var group = kit != null ? kit.GetComponent<LODGroup>() : null;
        if (group == null) return;
        var lods = group.GetLODs();
        if (lods.Length < 2) return;
        var dropped = lods[0].renderers;
        var keep = new LOD[lods.Length - 1];
        for (var i = 1; i < lods.Length; i++) keep[i - 1] = lods[i];
        group.SetLODs(keep);
        if (dropped == null) return;
        for (var i = 0; i < dropped.Length; i++)
            if (dropped[i] != null) dropped[i].enabled = false;
    }
}
