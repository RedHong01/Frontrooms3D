using System;
using System.Collections.Generic;
using FrontRooms.Map;
using UnityEditor;
using UnityEngine;

// ---------- The reception gate (Red 2026-11-22; research/tutorial/10_proposal.md 3a, 20_requests.md RG1-RG3, RG8, RG9) ----------
// ReceptionGateRows (MAP_GENERATION.md "Reception gate"), on the stand-in station (H 4, k 4) at StartGroupKeys' two door rows:
// - ReceptionSpot: the door key's provisional spot lies on the Front Desk module's SECURITY counter ledge, clear of the register
//   book and the tent card, on the visitor's side, inside the station;
// - ReceptionKindsAndClock: the key kinds (Door for the door key, Stair for the floor key and a zone key) and A40's anchor (RG8,
//   FrontRooms3DGame.OnboardingClock: with the reception doors the clock starts at the unlock, 0 before it however long ago the
//   start door shut; without them at the shut), and floor 1's gate read on it (Waiting, then Fallback at 180 s);
// - ReceptionWorld t 0 (the gate on, the normal walk): E1 and E2 doors where the template had arches, no other reception door, D's
//   south edge (the start door's, RoomStream's: never the map's) unchanged; one door key on its spot; before the read the key
//   refuses (READ THE EVACUATION PLAN, E and a walk-over take nothing, DoorKeyRefused); both doors locked without it (Locked by the
//   door key, KEY AT SECURITY DESK, E rattles: DoorLocked, DoorRattled, ReceptionDoorTried; TryOpenDoor false; the wayfinding
//   closed), the stair key held changes nothing; the read (MarkReceptionPlanRead) frees the key: Look + E takes it (no
//   StationKeyTaken); with it the doors read E . UNLOCK, the EXIT stays the stair key's; E on E1 unlocks both, the key stays in
//   that lock (DoorUnlocked with the door key, then ReceptionUnlockedBy; the kit's LOCKED model kept: LockedByRule true); the
//   stair key unchanged (its take, StationKeyTaken, the EXIT); rebuilds keep it all and never bring the door key back;
// - ReceptionWorld t 1 (the key given before the read): a key-holder's door always opens (the gate is on the key, never the
//   doors), here through E2, which unlocks E1 too;
// - ReceptionGateOff (-readGateOff): the key takes at once, nothing is counted, the doors stay locked until it turns;
// - ReceptionOff: SetReception(false): today's arches, no door key, nothing raised.
// - ReceptionOneDoor (Red 2026-12-18, the first room's one door): SetReception's oneDoor makes E2's edge a Wall and E1 the one
//   reception door; the floor stays whole (the planner's loop from E2o to E1o without the station); the tools' unlock opens E1;
// - ReceptionLessonCloset (12-18, tutorial design's S3; the hiding line's MarkLesson, its station half here): with one door and the
//   set piece's gallery the map builds one closet facing the glass; SyncLessonSpots yields exactly its spot (Lesson), Allowed takes
//   it in the station, its stand cell is a built station cell.
// - ReceptionLessonSight (TW8, Red's D1 2026-12-19): in each gallery layout (west row 2, west row 3, east row 1; the first of 40
//   seeds from 20261217 at title door rows 1 and 3 whose plan has it, the profile's own station module, one door) the lesson
//   closet's HIDE spot and offer stand lie inside the warden's sight strip as FrontRooms3DGame.SetPieceSightClear computes it from
//   the 13.5 m stand through the sealed pane, the stand at least LessonStripMin in either way across it, the hidden eye LessonEyeMin,
//   and so does the walk in; the hidden eye sees the hall to its far end, through the shut doors' louvres (FrontRoomsSightLine from the
//   eye itself, the doors as they stand hidden); a player there not hiding is charged (SetPieceCharges), a hiding one never; with the
//   pane in the west wall the player at the stair key's plate sees its middle past the closet; the closet's body, swing and stand point
//   hold nothing else.
// - ReceptionTakeRaise (12-19, TW1, the tutorial line's P2 option B, per run): with the guard's phone laid on the desk, the take's own
//   raise never signs in: a plain take (no presenter) is the take's raise while a game raise is coming and while it is up, over once
//   the phone is down again; a presented take (a stub shot) is the take's while the shot runs and over when it closes with nothing
//   raised; then the player's own raise at the reader signs in at 0.5 s as before. Skipped with a note when the build has no terminal
//   or lays no phone.
// - ReceptionTallOpenings (RG7 A8; lands with contracts/CONTRACT_map_A8.diff only, research/double_doors/20_design.md Part R), on t 0,
//   t 1 and ReceptionOff: E1 and E2 are 8 ft (ReceptionDoorHeight, 2.438 m) exactly where both their cells' ceilings clear
//   ReceptionDoorMinCeiling (the opening, its head trim and an arch's header), DoorHeight otherwise; the leaf collider's top is the
//   opening's top less DoorLeafGap, and the kit reads that opening; the kit's row is the 8 ft pair iff the opening is 8 ft (A's
//   2.1 m pair otherwise); the header stands over the opening (built at the taller ceiling, at least 5 cm; a ray through the
//   doorway's middle 10 mm under the opening's top crosses over the leaf, 10 mm over it meets the header); no other door round the
//   station is 8 ft, and with the doors off none is (inert);
// - ReceptionTallGuard: the guard with a side forced Low (the planner never puts one beside E1 or E2: FrontRoomsStartGroup.
//   ZoneFitsStation / ZoneFitsCorridor keep the station, C1 and E2o Standard, so no built world can show it): Low beside
//   Standard keeps DoorHeight and the kit's 2.1 m pair, Standard and Tall take 8 ft, the threshold's edge.
// Editor script: ASCII only, no tuples.
public static partial class FrontRoomsMapInteractionTests
{
    static void ReceptionGateRows(List<GameObject> roots)
    {
        var profile = FrontRoomsLevelProfiles.Resolve();
        var template = StartGroupTemplate.From(FrontRoomsMapVerification.StandInStation(4), null, out var why);
        if (template == null) { Check(false, "reception gate: the stand-in station is refused: " + why); return; }
        ReceptionSpot();
        ReceptionKindsAndClock();
        ReceptionWorld(roots, profile, template, 0, false);
        ReceptionWorld(roots, profile, template, 1, true);
        ReceptionGateOff(roots, profile, template);
        ReceptionOff(roots, profile, template);
        ReceptionOneDoor(roots, profile, template);
        ReceptionLessonCloset(roots, profile, template);
        ReceptionLessonSight(roots, profile);
        ReceptionTerminalUnlock(roots, profile, template);
        ReceptionRaiseAndHold(roots, profile, template);
        ReceptionTakeRaise(roots, profile, template);
        ReceptionTallGuard();
    }

    // The door key's provisional spot against the shipped station module's props (Kit_StationCounter_Run120's ledge: kit support
    // "ledge", centre (0, 1.07, 0.154), 1.18 x 0.30 m, front +Z = the visitor face; Kit_RegisterBook's footprint 0.497 x 0.30 m
    // centred -0.0335; Kit_TentCard's 0.20 x 0.056 m).
    static void ReceptionSpot()
    {
        const string label = "reception gate, the door key's spot: ";
        var module = AssetDatabase.LoadAssetAtPath<FrontRoomsRoomModule>("Assets/Levels/Modules/Station_FrontDesk_4x4.asset");
        if (module == null || module.data == null || module.data.props == null) { Check(false, label + "Station_FrontDesk_4x4 is not found"); return; }
        var s = FrontRoomsMapWorld.DoorKeySpotLocal;
        bool onLedge = false, clearBook = true, clearCard = true;
        var counter = "";
        foreach (var p in module.data.props)
        {
            var turn = Quaternion.Euler(0f, p.yaw, 0f);
            var local = Quaternion.Inverse(turn) * new Vector3(s.x - p.x, 0f, s.z - p.z);
            if (p.kit == "Kit_StationCounter_Run120")
            {
                // The key's half size on the ledge, kept inside it: 0.16 m along the edge (the cube's), 0.04 m across. Since the
                // two-key spot (12-05, 51 mm in from the visitor edge) the dressed key lies in one line along the edge, narrower
                // than the cube's 0.06 (map line, 12-09; the shipped Front Desk hangs the door key in its cabinet since then, so
                // this spot serves the stand-in station and older modules).
                onLedge = Mathf.Abs(local.x) <= .59f - .16f && local.z >= .004f + .04f && local.z <= .304f - .04f && Mathf.Abs(s.y - (p.y + 1.07f)) < .005f;
                counter = "counter at (" + p.x + ", " + p.z + ") yaw " + p.yaw + ": the key at (" + local.x.ToString("0.000") + ", " + local.z.ToString("0.000") + ") in its frame";
            }
            else if (p.kit == "Kit_RegisterBook")
                clearBook = Mathf.Abs(local.x - (-.0335f)) > .2485f + .16f || Mathf.Abs(local.z) > .15f + .06f;
            else if (p.kit == "Kit_TentCard")
                clearCard = Mathf.Abs(local.x) > .10f + .16f || Mathf.Abs(local.z) > .028f + .06f;
        }
        var inRoom = s.x > 0f && s.x < module.data.width * MapGrid.CellSize && s.z > 0f && s.z < module.data.depth * MapGrid.CellSize;
        // Visitor's side: the yaw turns the key's front toward -z (south, the start door), as the counter's front.
        var front = Quaternion.Euler(0f, FrontRoomsMapWorld.DoorKeySpotYaw, 0f) * Vector3.forward;
        Check(onLedge && clearBook && clearCard && inRoom && front.z < -.99f,
            label + "DoorKeySpotLocal " + s.ToString("F3") + " (provisional) lies on the SECURITY counter's ledge " + onLedge + " (" + counter + "), clear of the register book " + clearBook
            + " and the tent card " + clearCard + ", in the room " + inRoom + ", facing the visitor's side (south) " + (front.z < -.99f));
    }

    static void ReceptionKindsAndClock()
    {
        const string label = "reception gate, key kinds and A40's anchor (RG8): ";
        var zoneKey = new GridCoord(3, -2);
        var kinds = FrontRoomsMapWorld.KeyKindOf(FrontRoomsMapWorld.DoorKeyZone) == FrontRoomsKeyKind.Door
            && FrontRoomsMapWorld.KeyKindOf(FrontRoomsMapWorld.FloorKeyZone) == FrontRoomsKeyKind.Stair && FrontRoomsMapWorld.KeyKindOf(zoneKey) == FrontRoomsKeyKind.Stair
            && FrontRoomsMapWorld.DoorKeyZone != FrontRoomsMapWorld.FloorKeyZone;
        // The start door shut at 10 s; the reception unlocked at 70 s (-1 before).
        var beforeUnlock = FrontRooms3DGame.OnboardingClock(500f, 10f, true, -1f);
        var atUnlock = FrontRooms3DGame.OnboardingClock(70f, 10f, true, 70f);
        var after = FrontRooms3DGame.OnboardingClock(250f, 10f, true, 70f);
        var noReception = FrontRooms3DGame.OnboardingClock(250f, 10f, false, -1f);
        var noShut = FrontRooms3DGame.OnboardingClock(250f, -1f, false, -1f);
        Check(kinds && beforeUnlock == 0f && atUnlock == 0f && Mathf.Abs(after - 180f) < 1e-4f && Mathf.Abs(noReception - 240f) < 1e-4f && noShut == 0f,
            label + "KeyKindOf: the door key " + FrontRoomsMapWorld.KeyKindOf(FrontRoomsMapWorld.DoorKeyZone) + ", the floor key " + FrontRoomsMapWorld.KeyKindOf(FrontRoomsMapWorld.FloorKeyZone)
            + ", a zone key " + FrontRoomsMapWorld.KeyKindOf(zoneKey) + "; the onboarding's clock with the reception doors: " + beforeUnlock + " s at 500 s before the unlock (the start door shut at 10 s), "
            + atUnlock + " s at the unlock (70 s), " + after + " s at 250 s; without them " + noReception + " s at 250 s, " + noShut + " s before the shut");
    }

    // StartGroupKeys' set-up with the reception gate as asked, begun round D: null (a FAIL row) when the plan or the station is refused.
    static FrontRoomsMapWorld ReceptionWorldAt(List<GameObject> roots, FrontRoomsLevelProfile profile, StartGroupTemplate template, int t, float period, string name,
        bool doors, bool readGate, out StartGroupLayout l, out EdgeKind e1Before, out EdgeKind e2Before, out EdgeKind dSouthBefore, out bool set, bool oneDoor = false,
        bool terminalUnlock = false, bool signIn = false, bool phoneOnDesk = false)
    {
        l = default;
        e1Before = e2Before = dSouthBefore = EdgeKind.Wall;
        set = false;
        var doorX = Mathf.FloorToInt(FrontRooms3DGame.TitleCenterX / MapGrid.CellSize);
        var world = World(roots, profile, period, name);
        world.BuildForCapture();
        world.KeyPickupNeedsE = true;
        world.NextFloor(StationPinSeed, 1, new RectInt(0, 0, 0, 0), default(GridCoord));
        var plan = FrontRoomsStartGroup.Plan(world.Cache, template, new GridCoord(doorX, 2 + 4 * t));
        if (!plan.Ready) { Check(false, name + ": no plan on the map's cache: " + plan.error); return null; }
        l = plan.layout;
        world.SetStartArea(new RectInt(l.door.x - FrontRoomsStartGroup.StripHalfCells, l.door.y - 8, FrontRoomsStartGroup.StripHalfCells * 2 + 1, 8), l.door);
        if (!world.SetStation(plan, FrontRoomsMapVerification.StandInStation(4))) { Check(false, name + ": SetStation refused the plan"); return null; }
        world.SetExitArea(plan.exit.exitCell);
        e1Before = world.Cache.Edge(l.e1In, l.e1Out);
        e2Before = world.Cache.Edge(l.e2In, l.e2Out);
        dSouthBefore = world.Cache.Edge(l.door, new GridCoord(l.door.x, l.door.y - 1));
        set = world.SetReception(doors, readGate, signIn, phoneOnDesk, oneDoor, terminalUnlock);
        world.SetExitLocked(true);
        var eye = world.Player;
        eye.position = world.CellCenter(l.door) + Vector3.up * .05f;
        world.Begin(eye, false);
        world.StreamForTools(eye.position, 0f);
        Physics.SyncTransforms();
        return world;
    }

    // The door keys lying under the map now (active objects named DoorKeyName), the last one found.
    static Transform ReceptionKey(FrontRoomsMapWorld world, out int count)
    {
        count = 0;
        Transform key = null;
        foreach (var tr in world.GetComponentsInChildren<Transform>(false))
        {
            if (tr.name != FrontRoomsMapWorld.DoorKeyName) continue;
            count++;
            key = tr;
        }
        return key;
    }

    // Reception doors other than E1 and E2 in and round the station (the start door's edge included): there must be none.
    static int OtherReceptionDoors(FrontRoomsMapWorld world, StartGroupLayout l, FrontRoomsMapWorld.Door e1, FrontRoomsMapWorld.Door e2)
    {
        var n = 0;
        var s = l.station;
        for (var y = s.y - 1; y <= s.y + s.h; y++)
        for (var x = s.x - 1; x <= s.x + s.w; x++)
            foreach (var step in Steps)
            {
                var a = new GridCoord(x, y);
                var door = world.DoorBetween(a, a + step);
                if (door != null && world.IsReceptionDoor(door) && door != e1 && door != e2) n++;
            }
        return n;
    }

    static void ReceptionTick(FrontRoomsMapWorld world)
    {
        for (var k = 0; k < Mathf.CeilToInt((FrontRoomsShotTimings.Rattle.Duration + .1f) / Dt); k++) world.TickDoorsForTools(Dt);
    }

    static void ReceptionWorld(List<GameObject> roots, FrontRoomsLevelProfile profile, StartGroupTemplate template, int t, bool keyFirst)
    {
        var label = "reception gate, t " + t + (keyFirst ? " (the door key given before the read)" : "") + ": ";
        var world = ReceptionWorldAt(roots, profile, template, t, 151f + 2f * t, "MAP INTERACTION TEST / reception t" + t, true, true,
            out var l, out var e1Before, out var e2Before, out var dBefore, out var set);
        if (world == null) return;
        var fk = FrontRoomsMapWorld.FloorKeyZone;
        var dk = FrontRoomsMapWorld.DoorKeyZone;
        var eye = world.Player;
        var order = new List<string>();
        int refused = 0, readSet = 0, tried = 0, unlockedBy = 0, locked = 0, rattled = 0, stationTakes = 0;
        var unlockZone = default(GridCoord);
        world.DoorKeyRefused += p => refused++;
        world.ReceptionPlanReadSet += () => readSet++;
        world.ReceptionDoorTried += (d, p) => tried++;
        world.ReceptionUnlockedBy += d => { unlockedBy++; order.Add("R"); };
        world.DoorUnlocked += (d, z, p) => { order.Add(world.IsReceptionDoor(d) ? "U" : "u"); unlockZone = z; };
        world.KeyPickupStarted += (z, p) => order.Add(z == dk ? "S" : z == fk ? "F" : "s");
        world.KeyTaken += z => order.Add(z == dk ? "T" : z == fk ? "G" : "t");
        world.StationKeyTaken += p => stationTakes++;
        world.DoorLocked += p => locked++;
        world.DoorRattled += (d, p) => rattled++;

        // 1. The doors: E1 and E2 where the template had arches, no other reception door, the start door's edge unchanged.
        var e1 = world.ReceptionDoor(0);
        var e2 = world.ReceptionDoor(1);
        var dSouth = new GridCoord(l.door.x, l.door.y - 1);
        var others = OtherReceptionDoors(world, l, e1, e2);
        Check(set && e1Before == EdgeKind.Arch && e2Before == EdgeKind.Arch && world.Cache.Edge(l.e1In, l.e1Out) == EdgeKind.Door && world.Cache.Edge(l.e2In, l.e2Out) == EdgeKind.Door
              && e1 != null && e2 != null && world.IsReceptionDoor(e1) && world.IsReceptionDoor(e2) && world.IsReceptionDoorLeaf(e1.leaf) && others == 0
              && world.Cache.Edge(l.door, dSouth) == dBefore && world.DoorBetween(l.door, dSouth) == null && world.ReceptionDoorsOn && world.ReceptionReadGate
              && world.ReceptionLocked && !world.ReceptionUnlocked && world.LockedByRule(e1) && world.LockedByRule(e2) && !e1.open && !e2.open,
            label + "SetReception " + set + ": E1 " + l.e1In + "-" + l.e1Out + " " + e1Before + " -> " + world.Cache.Edge(l.e1In, l.e1Out) + ", E2 " + l.e2In + "-" + l.e2Out + " " + e2Before + " -> "
            + world.Cache.Edge(l.e2In, l.e2Out) + ", both built as reception doors " + (e1 != null && e2 != null) + ", " + others + " other reception doors round the station; the start door's edge D-south "
            + dBefore + " -> " + world.Cache.Edge(l.door, dSouth) + " with no map door on it (the start door is RoomStream's, never gated); locked " + world.ReceptionLocked);
        if (e1 == null || e2 == null) return;
        ReceptionTallOpenings(world, l, label);

        // 2. The door key on its spot, once; the stair key on its KeySpot, once.
        var key = ReceptionKey(world, out var keyCount);
        world.DoorKeySpot(out var spot, out _, out var spotCell);
        var dressed = key != null && key.GetComponentInChildren<IFrontRoomsKeyRig>(true) != null;
        var keyPose = key != null && (key.position - (spot + Vector3.up * (dressed ? 0f : .06f))).magnitude < 1e-3f;
        var trigger = key != null ? key.GetComponent<Collider>() : null;
        CountKeys(world, out var zoneKeys, out var floorKeys, out var floorKey);
        Check(keyCount == 1 && keyPose && trigger != null && trigger.isTrigger && world.InStation(spotCell) && floorKeys == 1 && zoneKeys == 0 && !world.DoorKeyTakeable
              && world.ReceptionReadPending && !world.DoorKeyHeld && !world.DoorKeyTaken,
            label + keyCount + " door key (\"" + FrontRoomsMapWorld.DoorKeyName + "\") at its spot " + keyPose + " in station cell " + spotCell + ", look+E trigger " + (trigger != null && trigger.isTrigger)
            + "; " + floorKeys + " floor key, " + zoneKeys + " zone keys; takeable " + world.DoorKeyTakeable + " (the read pending " + world.ReceptionReadPending + ")");
        if (trigger == null) return;

        // 3. Before the read the door key refuses: its words, E and a walk-over take nothing; DoorKeyRefused.
        eye.position = new Vector3(spot.x, world.CellCenter(spotCell).y, spot.z) + Vector3.back * .75f + Vector3.up * .05f;
        var keyWords = world.Describe(trigger, out _);
        var keyKind = world.Kind(trigger, eye.position, out _, out _);
        var refuse = world.Use(trigger);
        ReceptionTick(world);
        world.KeyPickupNeedsE = false;
        world.RebuildChunk(MapGrid.ChunkOf(spotCell));
        var walkKey = ReceptionKey(world, out var walkCount);
        eye.position = walkKey != null ? new Vector3(walkKey.position.x, eye.position.y, walkKey.position.z) : eye.position;
        world.CollectKeysForTools();
        var walkRefused = refused;
        var keptAfterWalk = ReceptionKey(world, out var afterWalkCount) != null && afterWalkCount == 1 && !world.DoorKeyTaken;
        world.KeyPickupNeedsE = true;
        world.RebuildChunk(MapGrid.ChunkOf(spotCell));
        ReceptionTick(world);
        key = ReceptionKey(world, out keyCount);
        trigger = key != null ? key.GetComponent<Collider>() : null;
        Check(keyWords == FrontRoomsMapWorld.ReceptionReadPrompt && keyKind == FrontRoomsMapWorld.AimKind.TakeKey && refuse == FrontRoomsMapWorld.UseResult.None && walkCount == 1 && walkRefused == 2
              && keptAfterWalk && keyCount == 1 && trigger != null && !world.DoorKeyHeld && world.ReceptionReadPending,
            label + "before the read the door key reads \"" + keyWords + "\" (Kind " + keyKind + "); E answers " + refuse + ", a walk-over onto it takes nothing (kept " + keptAfterWalk
            + "); DoorKeyRefused " + walkRefused + "x; still " + keyCount + " door key on the counter after the rebuilds");
        if (trigger == null) return;

        // 4. Without the door key both doors are locked: Locked by the door key, KEY AT SECURITY DESK, E rattles them as any keyless
        //    locked door (DoorLocked, DoorRattled, ReceptionDoorTried), TryOpenDoor refuses, the wayfinding is closed. t 1: the stair
        //    key in hand changes nothing (the floor key never opens them).
        e1 = world.ReceptionDoor(0);
        e2 = world.ReceptionDoor(1);
        if (e1 == null || e2 == null) { Check(false, label + "a reception door is gone after the key's rebuilds"); return; }
        var way = new FrontRoomsWayfinding.WorldMap(world);
        var door1 = ReceptionTry(world, e1, l.e1In, out var k1, out var z1, out var h1, out var w1, out var u1);
        ReceptionTick(world);
        var door2 = ReceptionTry(world, e2, l.e2In, out var k2, out var z2, out var h2, out var w2, out var u2);
        ReceptionTick(world);
        var triesOk = locked == 2 && rattled == 2 && tried == 2;
        var tryOpen = world.TryOpenDoor(l.e1In, l.e1Out);
        var wayClosed = float.IsPositiveInfinity(way.Crossing(l.e1In, l.e1Out, out _)) && float.IsPositiveInfinity(way.Crossing(l.e2In, l.e2Out, out _));
        var stairKind = FrontRoomsMapWorld.AimKind.Locked;
        var stairZone = dk;
        var stairHave = false;
        GridCoord? stairKeyFor = null;
        var stairWay = true;
        if (keyFirst)
        {
            world.GiveKeyForTools(fk);
            eye.position = world.CellCenter(l.e1In) + Vector3.up * .05f;
            stairKind = world.Kind(e1.leaf, eye.position, out stairZone, out stairHave);
            stairKeyFor = world.KeyFor(e1, eye.position);
            stairWay = float.IsPositiveInfinity(way.Crossing(l.e1In, l.e1Out, out _));
        }
        Check(door1 && door2 && k1 == FrontRoomsMapWorld.AimKind.Locked && k2 == FrontRoomsMapWorld.AimKind.Locked && z1 == dk && z2 == dk && !h1 && !h2
              && w1 == FrontRoomsMapWorld.ReceptionLockedPrompt && w2 == FrontRoomsMapWorld.ReceptionLockedPrompt && u1 == FrontRoomsMapWorld.UseResult.Rattled && u2 == FrontRoomsMapWorld.UseResult.Rattled
              && triesOk && !tryOpen && !e1.open && !e2.open && wayClosed && stairKind == FrontRoomsMapWorld.AimKind.Locked && stairZone == dk && !stairHave && !stairKeyFor.HasValue && stairWay,
            label + "without the door key: E1 Kind " + k1 + " (the door key " + (z1 == dk) + "), \"" + w1 + "\", E " + u1 + "; E2 Kind " + k2 + ", \"" + w2 + "\", E " + u2 + "; DoorLocked " + locked
            + "x, DoorRattled " + rattled + "x, ReceptionDoorTried " + tried + "x; TryOpenDoor " + tryOpen + "; the wayfinding closed at both " + wayClosed
            + (keyFirst ? "; holding the stair key: Kind " + stairKind + ", KeyFor none " + !stairKeyFor.HasValue + ", still closed " + stairWay : ""));

        // 5. The door key in hand: by the read and Look + E (t 0), or given before the read (t 1: the gate is on the key, not the doors).
        if (!keyFirst)
        {
            var read = world.MarkReceptionPlanRead();
            var again = world.MarkReceptionPlanRead();
            var wordsAfter = world.Describe(trigger, out _);
            order.Clear();
            var take = world.Use(trigger);
            var takeOrder = string.Join("", order.ToArray());
            ReceptionKey(world, out var afterTake);
            Check(read && !again && readSet == 1 && world.ReceptionPlanRead && wordsAfter == "E" + "  \u00B7  " + "TAKE KEY" && take == FrontRoomsMapWorld.UseResult.KeyTaken && takeOrder == "ST"
                  && stationTakes == 0 && world.DoorKeyHeld && world.DoorKeyTaken && afterTake == 0 && world.HoldsKeyKind(FrontRoomsKeyKind.Door) && !world.ReceptionReadPending,
                label + "MarkReceptionPlanRead " + read + " (again " + again + ", ReceptionPlanReadSet " + readSet + "x); the key then reads \"" + wordsAfter + "\", E " + take + ", events " + takeOrder
                + " (KeyPickupStarted, KeyTaken with the door key; StationKeyTaken " + stationTakes + "x); DoorKeyHeld " + world.DoorKeyHeld + ", " + afterTake + " door keys left");
        }
        else world.GiveKeyForTools(dk);
        var kinds = new List<FrontRoomsKeyKind>();
        world.HeldKeyKinds(kinds);
        var kindsOk = keyFirst ? kinds.Count == 2 && kinds[0] == FrontRoomsKeyKind.Door && kinds[1] == FrontRoomsKeyKind.Stair : kinds.Count == 1 && kinds[0] == FrontRoomsKeyKind.Door;
        var via = keyFirst ? e2 : e1;
        var viaIn = keyFirst ? l.e2In : l.e1In;
        var viaOut = keyFirst ? l.e2Out : l.e1Out;
        eye.position = world.CellCenter(viaIn) + Vector3.up * .05f;
        var haveKind = world.Kind(via.leaf, eye.position, out var haveZone, out var haveHeld);
        var haveWords = world.Describe(via.leaf, out _);
        var haveKeyFor = world.KeyFor(via, eye.position);
        var exit = world.ExitDoor;
        var exitFrom = world.CellCenter(l.front);
        var exitKeyFor = exit != null ? world.KeyFor(exit, exitFrom) : null;
        var exitZone = default(GridCoord);
        var exitKind = exit != null ? world.Kind(exit.leaf, exitFrom, out exitZone, out _) : FrontRoomsMapWorld.AimKind.None;
        // t 0: the door key alone never opens the EXIT (the stair key's); t 1: the stair key in hand opens it.
        var exitOk = exit != null && exitZone == fk && (keyFirst ? exitKeyFor.HasValue && exitKeyFor.Value == fk && exitKind == FrontRoomsMapWorld.AimKind.LockedHaveKey
            : !exitKeyFor.HasValue && exitKind == FrontRoomsMapWorld.AimKind.Locked);
        var wayOpen = !float.IsPositiveInfinity(way.Crossing(viaIn, viaOut, out _));
        Check(haveKind == FrontRoomsMapWorld.AimKind.LockedHaveKey && haveZone == dk && haveHeld && haveWords == FrontRoomsMapWorld.UnlockPrompt && haveKeyFor.HasValue && haveKeyFor.Value == dk
              && kindsOk && exitOk && wayOpen && (keyFirst ? world.ReceptionReadPending : !world.ReceptionReadPending),
            label + "with the door key in hand" + (keyFirst ? " (and the stair key)" : "") + ": " + (keyFirst ? "E2" : "E1") + " Kind " + haveKind + " (the door key " + (haveZone == dk) + ", held " + haveHeld + "), \"" + haveWords
            + "\", KeyFor the door key " + (haveKeyFor.HasValue && haveKeyFor.Value == dk) + "; held kinds " + string.Join("+", kinds.ConvertAll(k => k.ToString()).ToArray()) + "; the EXIT stays the stair key's (KeyFor "
            + (exitKeyFor.HasValue ? (exitKeyFor.Value == fk ? "the stair key" : exitKeyFor.Value.ToString()) : "none") + ", Kind " + exitKind + "); the wayfinding open " + wayOpen
            + (keyFirst ? "; the read still pending " + world.ReceptionReadPending + " (the gate is on the key, never the doors)" : ""));

        // 6. E with the door key: both doors unlocked, the key in that lock (no owner: UnlockAtOnce; with body doors the open is the crack).
        order.Clear();
        var other = keyFirst ? e1 : e2;
        var unlock = world.Use(via.leaf);
        var unlockOrder = string.Join("", order.ToArray());
        ReceptionTick(world);
        eye.position = world.CellCenter(keyFirst ? l.e1In : l.e2In) + Vector3.up * .05f;
        var otherKind = world.Kind(other.leaf, eye.position, out _, out _);
        var otherUse = world.Use(other.leaf);
        var wayAfter = !float.IsPositiveInfinity(way.Crossing(l.e1In, l.e1Out, out _)) && !float.IsPositiveInfinity(way.Crossing(l.e2In, l.e2Out, out _));
        world.HeldKeyKinds(kinds);
        Check((unlock == FrontRoomsMapWorld.UseResult.Opened || unlock == FrontRoomsMapWorld.UseResult.KeyTurn) && unlockOrder == "UR" && unlockZone == dk && unlockedBy == 1 && world.ReceptionUnlocked
              && !world.ReceptionLocked && world.IsUnlockedForTools(e1) && world.IsUnlockedForTools(e2) && !world.DoorKeyHeld && !world.HoldsKeyKind(FrontRoomsKeyKind.Door)
              && world.LockedByRule(e1) && world.LockedByRule(e2) && otherKind != FrontRoomsMapWorld.AimKind.Locked && otherKind != FrontRoomsMapWorld.AimKind.LockedHaveKey
              && otherUse != FrontRoomsMapWorld.UseResult.Rattled && wayAfter && (keyFirst ? world.FloorKeyHeld : !world.FloorKeyHeld) && kinds.Count == (keyFirst ? 1 : 0),
            label + "E on " + (keyFirst ? "E2" : "E1") + " with the door key: " + unlock + ", events " + unlockOrder + " (DoorUnlocked with the door key " + (unlockZone == dk) + ", then ReceptionUnlockedBy); both unlocked (E1 "
            + world.IsUnlockedForTools(e1) + ", E2 " + world.IsUnlockedForTools(e2) + "), the key left in the lock (held " + world.DoorKeyHeld + ", kinds held now " + kinds.Count + "), LockedByRule kept (the kit's LOCKED model) "
            + world.LockedByRule(e1) + "; the other door Kind " + otherKind + ", E " + otherUse + "; the wayfinding open at both " + wayAfter);

        // 7. Rebuilds keep the doors and the unlock; the door key never comes back once taken (t 0), lies once more if it was not (t 1).
        world.RebuildChunk(MapGrid.ChunkOf(l.e1In));
        if (MapGrid.ChunkOf(l.e2In) != MapGrid.ChunkOf(l.e1In)) world.RebuildChunk(MapGrid.ChunkOf(l.e2In));
        if (MapGrid.ChunkOf(spotCell) != MapGrid.ChunkOf(l.e1In) && MapGrid.ChunkOf(spotCell) != MapGrid.ChunkOf(l.e2In)) world.RebuildChunk(MapGrid.ChunkOf(spotCell));
        var r1 = world.ReceptionDoor(0);
        var r2 = world.ReceptionDoor(1);
        ReceptionKey(world, out var keysAfterRebuild);
        Check(r1 != null && r2 != null && world.IsReceptionDoor(r1) && world.IsUnlockedForTools(r1) && world.IsUnlockedForTools(r2) && keysAfterRebuild == (keyFirst ? 1 : 0) && world.ReceptionUnlocked,
            label + "after rebuilding E1's, E2's and the key's chunks: both reception doors stand, unlocked " + (r1 != null && world.IsUnlockedForTools(r1)) + " / " + (r2 != null && world.IsUnlockedForTools(r2))
            + "; " + keysAfterRebuild + " door keys on the counter (" + (keyFirst ? "never taken, so it lies there once" : "taken, so never again") + ")");

        // 8. The stair key unchanged (t 0): no read gate on it, its take by E raises StationKeyTaken once, the EXIT then opens to it.
        if (keyFirst) return;
        CountKeys(world, out _, out var stairKeys, out var stair);
        var stairTrigger = stair != null ? stair.GetComponent<Collider>() : null;
        var stairWords = stairTrigger != null ? world.Describe(stairTrigger, out _) : null;
        order.Clear();
        var stairTake = stairTrigger != null ? world.Use(stairTrigger) : FrontRoomsMapWorld.UseResult.None;
        var stairOrder = string.Join("", order.ToArray());
        var exitAfter = exit != null ? world.KeyFor(exit, exitFrom) : null;
        world.HeldKeyKinds(kinds);
        Check(stairKeys == 1 && stairWords == "E" + "  \u00B7  " + "TAKE KEY" && stairTake == FrontRoomsMapWorld.UseResult.KeyTaken && stairOrder == "FG" && stationTakes == 1 && world.FloorKeyHeld
              && exitAfter.HasValue && exitAfter.Value == fk && world.ExitLocked && kinds.Count == 1 && kinds[0] == FrontRoomsKeyKind.Stair,
            label + "the stair key unchanged: " + stairKeys + " on its KeySpot reading \"" + stairWords + "\" (no read gate on it); E " + stairTake + ", events " + stairOrder + ", StationKeyTaken " + stationTakes
            + "x; the EXIT still locked " + world.ExitLocked + " and opened by the stair key " + (exitAfter.HasValue && exitAfter.Value == fk) + "; held kinds " + string.Join("+", kinds.ConvertAll(k => k.ToString()).ToArray()));
    }

    // One locked try on a reception door from its inside cell: its kind, key, words and E. False when the door is null.
    static bool ReceptionTry(FrontRoomsMapWorld world, FrontRoomsMapWorld.Door door, GridCoord inside, out FrontRoomsMapWorld.AimKind kind, out GridCoord zone, out bool have,
        out string words, out FrontRoomsMapWorld.UseResult use)
    {
        kind = FrontRoomsMapWorld.AimKind.None;
        zone = default;
        have = false;
        words = null;
        use = FrontRoomsMapWorld.UseResult.None;
        if (door == null) return false;
        var eye = world.Player;
        eye.position = world.CellCenter(inside) + Vector3.up * .05f;
        kind = world.Kind(door.leaf, eye.position, out zone, out have);
        words = world.Describe(door.leaf, out _);
        use = world.Use(door.leaf);
        return true;
    }

    // -readGateOff (the profile's receptionReadGate off): the key takes at once and nothing is counted; the doors stay locked until it turns.
    static void ReceptionGateOff(List<GameObject> roots, FrontRoomsLevelProfile profile, StartGroupTemplate template)
    {
        const string label = "reception gate, read gate off (-readGateOff): ";
        var world = ReceptionWorldAt(roots, profile, template, 0, 161f, "MAP INTERACTION TEST / reception gate off", true, false, out var l, out _, out _, out _, out var set);
        if (world == null) return;
        var e1 = world.ReceptionDoor(0);
        var key = ReceptionKey(world, out var count);
        var trigger = key != null ? key.GetComponent<Collider>() : null;
        var words = trigger != null ? world.Describe(trigger, out _) : null;
        var beforeKind = e1 != null ? world.Kind(e1.leaf, world.CellCenter(l.e1In), out _, out _) : FrontRoomsMapWorld.AimKind.None;
        var take = trigger != null ? world.Use(trigger) : FrontRoomsMapWorld.UseResult.None;
        var afterKind = e1 != null ? world.Kind(e1.leaf, world.CellCenter(l.e1In), out _, out _) : FrontRoomsMapWorld.AimKind.None;
        Check(set && !world.ReceptionReadGate && !world.ReceptionReadPending && count == 1 && words == "E" + "  \u00B7  " + "TAKE KEY" && take == FrontRoomsMapWorld.UseResult.KeyTaken
              && !world.ReceptionPlanRead && !world.MarkReceptionPlanRead() && beforeKind == FrontRoomsMapWorld.AimKind.Locked && afterKind == FrontRoomsMapWorld.AimKind.LockedHaveKey
              && world.ReceptionLocked && world.DoorKeyHeld,
            label + "SetReception(doors, no gate) " + set + ": the gate " + world.ReceptionReadGate + ", " + count + " door key reading \"" + words + "\", E " + take + "; nothing counted (PlanRead "
            + world.ReceptionPlanRead + ", MarkReceptionPlanRead refused); E1 " + beforeKind + " before the take, " + afterKind + " after it, still locked " + world.ReceptionLocked);
    }

    // SetReception(false): today's arches, no door key, no reception door, nothing raised.
    static void ReceptionOff(List<GameObject> roots, FrontRoomsLevelProfile profile, StartGroupTemplate template)
    {
        const string label = "reception gate off (receptionDoors off, -receptionDoorsOff): ";
        var world = ReceptionWorldAt(roots, profile, template, 1, 163f, "MAP INTERACTION TEST / reception off", false, true, out var l, out var e1Before, out var e2Before, out _, out var set);
        if (world == null) return;
        var raised = 0;
        world.ReceptionUnlockedBy += d => raised++;
        world.DoorKeyRefused += p => raised++;
        ReceptionKey(world, out var count);
        var e1 = world.Cache.Edge(l.e1In, l.e1Out);
        var e2 = world.Cache.Edge(l.e2In, l.e2Out);
        Check(!set && e1 == EdgeKind.Arch && e2 == EdgeKind.Arch && e1Before == EdgeKind.Arch && e2Before == EdgeKind.Arch && count == 0 && world.DoorBetween(l.e1In, l.e1Out) == null
              && world.DoorBetween(l.e2In, l.e2Out) == null && !world.ReceptionDoorsOn && !world.ReceptionLocked && !world.ReceptionReadPending && !world.MarkReceptionPlanRead()
              && !world.UnlockReceptionForTools() && raised == 0 && world.ReceptionDoor(0) == null,
            label + "SetReception(false) " + set + ": E1 " + e1 + ", E2 " + e2 + " (today's arches), " + count + " door keys, no reception door, nothing raised (" + raised + ")");
        ReceptionTallOpenings(world, l, label);
    }

    // One door (Red 2026-12-18, "the first room should not have two doors"; the first room's stage 1).
    // Stage 2 (Red 2026-12-18 / 12-19; the notes' section 11): the terminal unlocks E1 with the stair key in the hand. The shipped module:
    // the KeySpot on Kit_KeySwitchPlate, the plate back, no shut cabinet. On the stand-in station with one door, the sign-in asked and the
    // guard's phone in the hand: no door key (DoorKeySpot false, none under the map), the read gate off though asked; E1 locked with
    // ReceptionLockedPrompt; Unlock lobby door (ReleaseReceptionForTools, the memo's own path) without the stair key refused (one
    // ReceptionReleaseRefused, signed in, still locked, the locked word), with the stair key made (one ReceptionUnlockedBy with E1's door,
    // E1 unlocked, the unlocked word, E1 no longer says the locked line). A second world: with no terminal in the build, the stair key's
    // take unlocks E1 (never a deadlock, the key still first); skipped where a terminal stands.
    static void ReceptionTerminalUnlock(List<GameObject> roots, FrontRoomsLevelProfile profile, StartGroupTemplate template)
    {
        const string label = "reception gate, the terminal unlocks (12-19, stage 2): ";
        var module = AssetDatabase.LoadAssetAtPath<FrontRoomsRoomModule>("Assets/Levels/Modules/Station_FrontDesk_4x4.asset");
        string host = null;
        bool plate = false, cabinet = false;
        if (module != null && module.data != null)
        {
            if (module.data.markers != null)
                foreach (var mk in module.data.markers)
                    if (mk.kind == ModuleMarkerKind.KeySpot) host = mk.host;
            if (module.data.props != null)
                foreach (var pr in module.data.props)
                {
                    if (pr.kit == "Kit_KeySwitchPlate") plate = true;
                    if (pr.kit == FrontRoomsMapWorld.CabinetShutKit) cabinet = true;
                }
        }
        var plateOk = host == "Kit_KeySwitchPlate" && plate && !cabinet;
        var world = ReceptionWorldAt(roots, profile, template, 0, 189f, "MAP INTERACTION TEST / reception terminal unlock", true, true, out var l, out _, out _, out _, out var set,
            true, true, true);
        if (world == null) return;
        var refusals = 0;
        var unlocks = new List<FrontRoomsMapWorld.Door>();
        world.ReceptionReleaseRefused += () => refusals++;
        world.ReceptionUnlockedBy += d => unlocks.Add(d);
        ReceptionKey(world, out var doorKeys);
        var noDoorKey = world.ReceptionTerminalUnlock && !world.DoorKeySpot(out _, out _, out _) && doorKeys == 0;
        var gateOff = !world.ReceptionReadGate;
        var door1 = world.ReceptionDoor(0);
        world.ReceptionDoorCells(0, out var inside, out _);
        ReceptionTry(world, door1, inside, out _, out _, out _, out var lockedWords, out _);
        var locked = door1 != null && lockedWords == FrontRoomsMapWorld.ReceptionLockedPrompt && world.ReceptionLocked;
        var hasTerminal = world.ReceptionTerminal != null;
        var refused = !world.ReleaseReceptionForTools(true) && refusals == 1 && world.ReceptionSignedIn && world.ReceptionLocked
            && world.LobbyDoorWord == FrontRoomsMapWorld.LobbyDoorLockedWord;
        world.GiveKeyForTools(FrontRoomsMapWorld.FloorKeyZone);
        var made = world.ReleaseReceptionForTools(true) && world.ReceptionUnlocked && unlocks.Count == 1 && door1 != null && unlocks[0] == door1
            && world.IsUnlockedForTools(door1) && world.LobbyDoorWord == FrontRoomsMapWorld.LobbyDoorUnlockedWord;
        ReceptionTry(world, door1, inside, out _, out _, out _, out var openWords, out _);
        var opens = openWords != FrontRoomsMapWorld.ReceptionLockedPrompt;
        var w2 = ReceptionWorldAt(roots, profile, template, 1, 191f, "MAP INTERACTION TEST / reception terminal unlock, no terminal", true, true, out _, out _, out _, out _, out var set2,
            true, true, true);
        var fallback = "the second world: skipped, a terminal stands in this build";
        var fallbackOk = w2 != null;
        if (w2 != null && w2.ReceptionTerminal == null)
        {
            CountKeys(w2, out _, out _, out var stair);
            var trigger = stair != null ? stair.GetComponent<Collider>() : null;
            var lockedBefore = w2.ReceptionLocked;
            var take = trigger != null ? w2.Use(trigger) : FrontRoomsMapWorld.UseResult.None;
            fallbackOk = set2 && lockedBefore && take == FrontRoomsMapWorld.UseResult.KeyTaken && w2.ReceptionUnlocked;
            fallback = "no terminal in this build: locked before " + lockedBefore + ", the stair key's take " + take + ", then unlocked " + w2.ReceptionUnlocked;
        }
        Check(plateOk && set && noDoorKey && gateOff && locked && refused && made && opens && fallbackOk,
            label + "the module's KeySpot on " + (host ?? "nothing") + ", the plate " + plate + ", no shut cabinet " + !cabinet + "; SetReception(..., terminalUnlock) " + set
            + ": no door key (" + doorKeys + " under the map) " + noDoorKey + ", the read gate off though asked " + gateOff + "; E1 says \"" + lockedWords + "\" " + locked
            + "; Unlock lobby door without the stair key refused " + refused + " (" + refusals + " refusal, signed in " + world.ReceptionSignedIn + "), with it made " + made
            + " (" + unlocks.Count + " unlock), then E1 says \"" + openWords + "\" (" + opens + "); the terminal " + (hasTerminal ? "stands" : "absent in this build") + "; " + fallback);
    }

    // Stage 3 (12-19, OP3 and OP4): the raise at the reader signs in (0.5 s within 1.5 m, on the guard's side); Unlock lobby door made
    // during the floor check waits, and goes through as the check ends, or at the 30 s cap (a second world).
    static void ReceptionRaiseAndHold(List<GameObject> roots, FrontRoomsLevelProfile profile, StartGroupTemplate template)
    {
        const string label = "reception gate, the raise and the hold (12-19, stage 3): ";
        var world = ReceptionWorldAt(roots, profile, template, 0, 231f, "MAP INTERACTION TEST / reception raise and hold", true, true, out _, out _, out _, out _, out var set,
            true, true, true);
        if (world == null) return;
        var signs = 0;
        var raises = 0;
        var helds = 0;
        var unlocks = 0;
        var ends = new List<bool>();
        world.ReceptionSignedInSet += () => signs++;
        world.ReceptionRaiseSignedIn += () => raises++;
        world.ReceptionReleaseHeldSet += () => helds++;
        world.ReceptionHoldEnded += b => ends.Add(b);
        world.ReceptionUnlockedBy += d => unlocks++;
        var raiseOk = false;
        var raise = "no terminal in this build (signed in by the tools)";
        if (world.ReceptionTerminalPoint(out var screen, out var turn))
        {
            var ahead = turn * Vector3.forward;
            ahead.y = 0f;
            ahead = ahead.sqrMagnitude > 1e-4f ? ahead.normalized : Vector3.forward;
            var stand = new Vector3(screen.x, screen.y + .2f, screen.z) + ahead * .75f;
            var far = new Vector3(screen.x, screen.y + .2f, screen.z) + ahead * 2.5f;
            world.SetReceptionRaiseGate(true);
            var term = world.ReceptionTerminal;
            var set20 = world.TerminalSetNow == FrontRoomsMapWorld.TerminalSetNoHandset && (term == null || term.ContentKey == FrontRoomsMapWorld.TerminalSetNoHandset);
            var needs = world.ReceptionNeedsRaise;
            var reaches = world.RaiseReaches(stand);
            var farOut = !world.RaiseReaches(far);
            var lowered = !world.TickRaiseSignIn(false, stand, 1f) && !world.ReceptionSignedIn;
            var farNo = !world.TickRaiseSignIn(true, far, 1f) && !world.ReceptionSignedIn;
            var shortNo = !world.TickRaiseSignIn(true, stand, .3f) && !world.ReceptionSignedIn && world.RaiseSignInProgress > .5f;
            var made = world.TickRaiseSignIn(true, stand, .3f) && world.ReceptionSignedIn && world.ReceptionRaisedSignIn && raises == 1 && signs == 1;
            var once = !world.TickRaiseSignIn(true, stand, 1f) && raises == 1 && !world.ReceptionNeedsRaise;
            term = world.ReceptionTerminal;
            var set21 = world.TerminalSetNow == FrontRoomsMapWorld.TerminalSetUnlock && (term == null || term.ContentKey == FrontRoomsMapWorld.TerminalSetUnlock);
            raiseOk = needs && reaches && farOut && lowered && farNo && shortNo && made && once && set20 && set21;
            raise = "needs it " + needs + ", the reader's stand (0.75 m) reaches " + reaches + ", 2.5 m out does not " + farOut + "; lowered 1 s nothing " + lowered
                + ", raised 1 s at 2.5 m nothing " + farNo + ", raised 0.3 s not yet " + shortNo + ", 0.3 s more signs in " + made
                + " (" + raises + " raise, " + signs + " sign-in), once " + once + "; the terminal's set 20 while it waits " + set20 + ", set 21 with the sign-in " + set21;
        }
        else
        {
            world.SignInForTools();
            raiseOk = world.ReceptionSignedIn;
        }
        world.GiveKeyForTools(FrontRoomsMapWorld.FloorKeyZone);
        world.SetReceptionFloorCheck(true, 0f);
        var held = world.ReleaseReceptionForTools(true) && world.ReceptionReleaseHeld && world.ReceptionLocked && unlocks == 0 && helds == 1;
        var heldWord = world.LobbyDoorWord;
        held = held && heldWord == FrontRoomsMapWorld.LobbyDoorHeldWord;
        world.SetReceptionFloorCheck(true, 10f);
        var waits = world.ReceptionReleaseHeld && world.ReceptionLocked && unlocks == 0;
        world.SetReceptionFloorCheck(false, .02f);
        var released = !world.ReceptionReleaseHeld && world.ReceptionUnlocked && unlocks == 1 && ends.Count == 1 && !ends[0]
            && world.LobbyDoorWord == FrontRoomsMapWorld.LobbyDoorUnlockedWord;
        var capOk = false;
        var cap = "no second world";
        var w2 = ReceptionWorldAt(roots, profile, template, 1, 233f, "MAP INTERACTION TEST / reception hold cap", true, true, out _, out _, out _, out _, out var set2,
            true, true, true);
        if (w2 != null)
        {
            var ends2 = new List<bool>();
            w2.ReceptionHoldEnded += b => ends2.Add(b);
            w2.GiveKeyForTools(FrontRoomsMapWorld.FloorKeyZone);
            w2.SetReceptionFloorCheck(true, 0f);
            var held2 = w2.ReleaseReceptionForTools(true) && w2.ReceptionReleaseHeld;
            w2.SetReceptionFloorCheck(true, FrontRoomsMapWorld.ReleaseHoldCap - .5f);
            var before = w2.ReceptionReleaseHeld && w2.ReceptionLocked;
            w2.SetReceptionFloorCheck(true, 1f);
            var after = !w2.ReceptionReleaseHeld && w2.ReceptionUnlocked && ends2.Count == 1 && ends2[0];
            capOk = set2 && held2 && before && after;
            cap = "held " + held2 + ", still held " + (FrontRoomsMapWorld.ReleaseHoldCap - .5f).ToString("0.0") + " s in " + before + ", released by the cap " + after;
        }
        Check(set && raiseOk && held && waits && released && capOk,
            label + "the raise: " + raise + "; the hold: Unlock lobby door with the stair key during the floor check held " + held + " (E1 locked, the page says \"" + heldWord
            + "\", " + helds + " hold), still held 10 s on " + waits + ", released as the check ended " + released + " (" + unlocks + " unlock); the cap: " + cap);
    }

    // TW1 (12-19, the tutorial line's P2 option B, per run): the take's own raise never signs in; the player's own raise after it does.
    static void ReceptionTakeRaise(List<GameObject> roots, FrontRoomsLevelProfile profile, StartGroupTemplate template)
    {
        const string label = "reception gate, the take's own raise (12-19, TW1): ";
        var world = ReceptionWorldAt(roots, profile, template, 0, 235f, "MAP INTERACTION TEST / reception take raise", true, true, out _, out _, out _, out _, out var set,
            true, true, true, true);
        if (world == null) return;
        if (!world.ReceptionTerminalPoint(out var screen, out var turn) || !world.LoosePhoneWaiting)
        {
            Check(true, label + "skipped: " + (world.LoosePhoneWaiting ? "no terminal in this build" : "no guard's phone was laid in this build"));
            return;
        }
        var raises = 0;
        world.ReceptionRaiseSignedIn += () => raises++;
        var stand = ReaderStand(screen, turn);
        world.SetReceptionRaiseGate(true);
        // Before the take the phone lies on the desk: nothing to sign in with.
        var before = !world.ReceptionNeedsRaise && !world.ReceptionTakeRaise && !world.TickRaiseSignIn(true, stand, 1f) && !world.ReceptionSignedIn;
        // A plain take (MIT sets no presenter): the take's raise, kept while the game's raise is still to come.
        var took = world.TakeLoosePhone() && world.ReceptionTakeRaise && world.ReceptionNeedsRaise;
        world.TickTakeRaise(false, true);
        var coming = world.ReceptionTakeRaise;
        // Raised by the take: held up at the reader for 1 s it signs nothing in.
        world.TickTakeRaise(true, false);
        var ignored = world.ReceptionTakeRaise && !world.TickRaiseSignIn(true, stand, 1f) && !world.ReceptionSignedIn && world.RaiseSignInProgress == 0f;
        // Down again: from now a raise is the player's own, and 0.5 s at the reader signs in.
        world.TickTakeRaise(false, false);
        var down = !world.ReceptionTakeRaise;
        var notYet = !world.TickRaiseSignIn(true, stand, .3f) && !world.ReceptionSignedIn;
        var own = world.TickRaiseSignIn(true, stand, .3f) && world.ReceptionSignedIn && world.ReceptionRaisedSignIn && raises == 1;
        var plainOk = set && before && took && coming && ignored && down && notYet && own;
        var plain = "before the take nothing to sign in with " + before + "; the plain take is the take's raise " + took + ", a game raise to come keeps it " + coming
            + "; raised by the take, 1 s at the reader signs nothing in " + ignored + "; down again it is over " + down + ", then the player's own raise signs in at 0.5 s ("
            + notYet + ", " + own + ", " + raises + " raise)";
        // A presented take (a stub shot): the take's while the shot runs; over when it closes with nothing raised (a sprint in the flight).
        var shotOk = true;
        var shot = "no second world";
        var w2 = ReceptionWorldAt(roots, profile, template, 1, 237f, "MAP INTERACTION TEST / reception take shot", true, true, out _, out _, out _, out _, out var set2,
            true, true, true, true);
        if (w2 != null && w2.ReceptionTerminalPoint(out var screen2, out var turn2) && w2.LoosePhoneWaiting)
        {
            Action stubClosed = null;
            w2.LoosePhonePresenter = (h, closed) => { stubClosed = closed; return true; };
            w2.SetReceptionRaiseGate(true);
            var stand2 = ReaderStand(screen2, turn2);
            var fresh = !w2.ReceptionTakeRaise;
            var took2 = w2.TakeLoosePhone() && w2.ReceptionTakeRaise;
            if (stubClosed == null)
            {
                // The phone has no model in this build: the presenter is never asked, so nothing more is coming and it ends at once.
                w2.TickTakeRaise(false, false);
                shotOk = set2 && fresh && took2 && !w2.ReceptionTakeRaise;
                shot = "the phone has no model in this build (no shot): the take's raise ends at once with nothing to come " + shotOk;
            }
            else
            {
                w2.TickTakeRaise(false, false);
                var runs = w2.ReceptionTakeRaise && !w2.TickRaiseSignIn(true, stand2, 1f);
                stubClosed();
                w2.TickTakeRaise(false, false);
                var over = !w2.ReceptionTakeRaise;
                var signs2 = w2.TickRaiseSignIn(true, stand2, .5f) && w2.ReceptionSignedIn;
                shotOk = set2 && fresh && took2 && runs && over && signs2;
                shot = "a new run starts clean " + fresh + "; a presented take is the take's while its shot runs " + runs + ", over when it closes with nothing raised " + over
                    + ", then the player's raise signs in " + signs2;
            }
        }
        Check(plainOk && shotOk, label + plain + "; " + shot);
    }

    // The reader's stand for the raise rows: 0.75 m out from the terminal's screen, on its face's side, at about a standing eye.
    static Vector3 ReaderStand(Vector3 screen, Quaternion turn)
    {
        var ahead = turn * Vector3.forward;
        ahead.y = 0f;
        ahead = ahead.sqrMagnitude > 1e-4f ? ahead.normalized : Vector3.forward;
        return new Vector3(screen.x, screen.y + .2f, screen.z) + ahead * .75f;
    }

    static void ReceptionOneDoor(List<GameObject> roots, FrontRoomsLevelProfile profile, StartGroupTemplate template)
    {
        const string label = "reception gate, one door (12-18): ";
        var world = ReceptionWorldAt(roots, profile, template, 0, 177f, "MAP INTERACTION TEST / reception one door", true, false, out var l, out var e1Before, out var e2Before, out _, out var set, true);
        if (world == null) return;
        var e1 = world.Cache.Edge(l.e1In, l.e1Out);
        var e2 = world.Cache.Edge(l.e2In, l.e2Out);
        var door1 = world.ReceptionDoor(0);
        var door2 = world.ReceptionDoor(1);
        var cells2 = world.ReceptionDoorCells(1, out _, out _);
        var loop = FrontRoomsStartGroup.Loop(world.Cache, new StartGroupCarve(), l, 400);
        var oneDoor = world.ReceptionOneDoor && world.Cache.Carve != null && world.Cache.Carve.ReceptionE2Wall;
        var unlocked = world.UnlockReceptionForTools() && world.ReceptionUnlocked && door1 != null && world.IsUnlockedForTools(door1);
        Check(set && oneDoor && e1 == EdgeKind.Door && e2 == EdgeKind.Wall && door1 != null && door2 == null && !cells2 && world.IsReceptionDoor(door1) && loop >= 0 && unlocked,
            label + "SetReception(..., oneDoor) " + set + ": E1 " + e1Before + " -> " + e1 + ", E2 " + e2Before + " -> " + e2 + " (one door " + oneDoor + "); ReceptionDoor(0) "
            + (door1 != null) + ", ReceptionDoor(1) " + (door2 != null) + ", E2's cells " + cells2 + "; the walk from E2o to E1o without the station " + loop
            + " cells (the floor whole); the tools' unlock opens E1 " + unlocked);
    }

    // The first room's lesson closet (12-18): up to four door rows are tried for a station with the set piece's gallery; with none the
    // row fails as untested.
    static void ReceptionLessonCloset(List<GameObject> roots, FrontRoomsLevelProfile profile, StartGroupTemplate template)
    {
        const string label = "reception gate, the lesson closet (12-18, the hiding line's station half): ";
        var tried = "";
        for (var t = 0; t < 4; t++)
        {
            var world = ReceptionWorldAt(roots, profile, template, t, 179f + 2f * t, "MAP INTERACTION TEST / reception lesson closet t" + t, true, false, out var l, out _, out _, out _, out var set, true);
            if (world == null) return;
            if (!l.HasGallery) { tried += "t" + t + " no gallery; "; continue; }
            var closet = world.LessonCloset;
            var spots = new List<FrontRoomsHideSpot>();
            var id = 1000;
            FrontRoomsHideSpots.SyncLessonSpots(world, spots, ref id);
            var mine = spots.FindAll(sp => sp.Lesson && sp.Closet == closet);
            var spot = mine.Count == 1 ? mine[0] : null;
            var why = "";
            var allowed = spot != null && FrontRoomsHideSpots.Allowed(world, spot, out why);
            var standBuilt = spot != null && world.IsBuilt(spot.StandCell);
            var inStation = spot != null && world.InStation(spot.StandCell);
            Check(set && closet != null && spot != null && allowed && standBuilt && inStation,
                label + tried + "t" + t + " (gallery " + (l.gallerySide < 0 ? "west" : "east") + " row " + l.galleryRow + "): the closet "
                + (closet != null ? world.transform.InverseTransformPoint(closet.transform.position).ToString("F2") : "MISSING") + ", SyncLessonSpots " + spots.Count + " spot(s), the closet's "
                + mine.Count + "; Allowed " + allowed + (allowed ? "" : " (" + why + ")") + ", its stand cell " + (spot != null ? spot.StandCell.ToString() : "-") + " built " + standBuilt
                + ", in the station " + inStation);
            return;
        }
        Check(false, label + "no door row gave the station a gallery (" + tried + "): untested");
    }

    // TW8 (Red's D1, 2026-12-19, all as recommended; research/tutorial/10_proposal.md 3d, 20_requests.md TW8): in every layout the lesson
    // closet stands inside the warden's sight strip, so a player at it is charged unless hidden. The pane is sealed as the game seals it
    // (FrontRooms3DGame.SealSetPieceWindow, SetPiece.cs: the pane's and the latch's colliders off, a see-through box of the glass plus
    // 0.1 m, 0.08 m thick, its centre 1.175 m up). The strip's edges are found with SetPieceSightClear itself, in 2 cm steps across the
    // gallery's line from the point: an eye still seen 3 m out means no wall round the cut (FAIL, untested). The 1.4 m offer's seen
    // share is printed, not asked: the offer disc (2.8 m) is wider than the strip (1.7-2.6 m at the closets).
    // The hidden eye needs less: it is never charged, and the counter's end stands 0.4 m beside it in the west row 2.
    const float LessonStripMin = .5f, LessonEyeMin = .3f;
    static readonly string[] LessonLayouts = { "west row 2", "west row 3", "east row 1" };
    static readonly Collider[] lessonHits = new Collider[32];

    static void ReceptionLessonSight(List<GameObject> roots, FrontRoomsLevelProfile profile)
    {
        const string label = "reception gate, the lesson closet in the warden's strip (TW8, D1): ";
        var module = profile.StationData();
        var tw = "no station module";
        var template = module != null ? StartGroupTemplate.From(module, FrontRoomsMapWorld.KitFootprint, out tw) : null;
        if (template == null) { Check(false, label + "no station template: " + tw); return; }
        var modules = profile.ModuleData();
        var doorX = Mathf.FloorToInt(FrontRooms3DGame.TitleCenterX / MapGrid.CellSize);
        var done = new bool[LessonLayouts.Length];
        var plans = 0;
        var unplaced = "";
        for (var s = 0; s < 40 && Array.IndexOf(done, false) >= 0; s++)
            foreach (var row in new[] { 1, 3 })
            {
                var seed = 20261217 + s;
                // FrontRoomsSetPieceTests' title door rows (DoorCell).
                var door = new GridCoord(doorX, Mathf.FloorToInt((FrontRoomsRoomStream.RoomLength * (row + .5f) + MapGrid.CellSize * .5f) / MapGrid.CellSize));
                var probe = FrontRoomsStartGroup.Plan(FrontRoomsExitPlanner.CacheFor(profile.generation, modules, seed, 1), template, door);
                plans++;
                if (!probe.Ready || probe.gallery == null) continue;
                var name = LessonLayoutName(probe.layout);
                if (!FrontRoomsMapWorld.LessonClosetPlace(probe.layout.gallerySide, probe.layout.galleryRow, true, out _, out _))
                {
                    unplaced += "seed " + seed + " " + name + "; ";
                    continue;
                }
                var k = Array.IndexOf(LessonLayouts, name);
                if (k < 0 || done[k]) continue;
                done[k] = LessonSightAt(roots, profile, module, template, seed, door, name, 901f + 6f * k, label);
            }
        if (unplaced.Length > 0) Check(false, label + "galleries LessonClosetPlace has no place for: " + unplaced);
        for (var k = 0; k < LessonLayouts.Length; k++)
            if (!done[k]) Check(false, label + LessonLayouts[k] + ": none of " + plans + " plans (40 seeds from 20261217, title door rows 1 and 3) had it: untested");
    }

    static string LessonLayoutName(StartGroupLayout l) => (l.gallerySide < 0 ? "west" : "east") + " row " + l.galleryRow;

    // One layout's world: true once its row is written (pass or fail), false when the world's own plan has another layout (look on).
    static bool LessonSightAt(List<GameObject> roots, FrontRoomsLevelProfile profile, RoomModuleData module, StartGroupTemplate template, int seed, GridCoord door,
        string want, float period, string label)
    {
        var world = World(roots, profile, period, "MAP INTERACTION TEST / lesson closet sight " + want);
        world.BuildForCapture();
        world.KeyPickupNeedsE = true;
        world.NextFloor(seed, 1, new RectInt(0, 0, 0, 0), default(GridCoord));
        var plan = FrontRoomsStartGroup.Plan(world.Cache, template, door);
        if (!plan.Ready || plan.gallery == null || LessonLayoutName(plan.layout) != want) return false;
        var l = plan.layout;
        var tag = label + want + " (seed " + seed + ", D " + l.door + ", " + plan.gallery + "): ";
        world.SetStartArea(new RectInt(l.door.x - FrontRoomsStartGroup.StripHalfCells, l.door.y - 8, FrontRoomsStartGroup.StripHalfCells * 2 + 1, 8), l.door);
        if (!world.SetStation(plan, module)) { Check(false, tag + "SetStation refused the plan"); return true; }
        world.SetExitArea(plan.exit.exitCell);
        // As the game asks it on floor 1: the doors, no read gate, one door, the terminal's unlock (stage 2).
        var set = world.SetReception(true, false, false, false, true, true);
        world.SetExitLocked(true);
        var eye = world.Player;
        eye.position = world.CellCenter(l.door) + Vector3.up * .05f;
        world.Begin(eye, false);
        world.StreamForTools(eye.position, 0f);
        if (world.Station != null) world.Station.CompleteProps();
        Physics.SyncTransforms();
        var closet = world.LessonCloset;
        var spots = new List<FrontRoomsHideSpot>();
        var id = 3000;
        FrontRoomsHideSpots.SyncLessonSpots(world, spots, ref id);
        var spot = closet != null ? spots.Find(sp => sp.Lesson && sp.Closet == closet) : null;
        if (!set || spot == null) { Check(false, tag + "SetReception " + set + ", the closet " + (closet != null) + ", its lesson spot " + (spot != null)); return true; }
        // The warden's stand and the pane's centre, where SetPiece.cs's SetPieceLine and SetPiecePaneCentre put them.
        const float cs = MapGrid.CellSize;
        var glassX = (l.gallerySide < 0 ? l.station.x : l.station.x + l.station.w) * cs;
        var lineZ = (l.station.y + l.galleryRow + .5f) * cs;
        var feet = world.transform.TransformPoint(new Vector3(glassX + l.gallerySide * FrontRooms3DGame.SetPieceStandMetres, 0f, lineZ));
        var window = world.NearestIntactWindowForTools(world.transform.TransformPoint(new Vector3(glassX, 1.175f, lineZ)));
        if (window == null || window.root == null || window.edge != MapGrid.EdgeId(l.GalleryWindowIn, l.Gallery(0)))
        {
            Check(false, tag + "the gallery's pane is not built: untested");
            return true;
        }
        if (window.pane != null) foreach (var c in window.pane.GetComponentsInChildren<Collider>(true)) c.enabled = false;
        if (window.latch != null) window.latch.enabled = false;
        var sealObject = new GameObject("Set piece seal (lesson sight test)");
        sealObject.transform.SetParent(window.root, false);
        var seal = sealObject.AddComponent<BoxCollider>();
        seal.center = new Vector3(0f, 1.175f, 0f);
        seal.size = new Vector3(1.37f + .1f, 1.62f + .1f, .08f);
        Physics.SyncTransforms();
        FrontRoomsSightLine.SetSeeThrough(seal, true);
        try
        {
            var along = world.transform.TransformDirection(new Vector3(-l.gallerySide, 0f, 0f));
            var across = Vector3.Cross(Vector3.up, along).normalized;
            // A standing camera: the eye over feet raised by the controller's 0.03 m skin (HideStandFeet).
            var standUp = ModuleUnits.PlayerEye + .03f;
            var hideEye = spot.HidePoint + Vector3.up * spot.EyeHeight;
            var standEye = spot.StandPoint + Vector3.up * standUp;
            var hideSeen = FrontRooms3DGame.SetPieceSightClear(feet, hideEye);
            var standSeen = FrontRooms3DGame.SetPieceSightClear(feet, standEye);
            var hideMargin = LessonStripMargin(feet, hideEye, across, out var hideEdge);
            var standMargin = LessonStripMargin(feet, standEye, across, out var standEdge);
            // The camera's picture offsets and bob: the stand's margin over 1.45-1.85 m.
            var bandMargin = float.MaxValue;
            for (var h = 1.45f; h <= 1.851f; h += .1f) bandMargin = Mathf.Min(bandMargin, LessonStripMargin(feet, spot.StandPoint + Vector3.up * h, across, out _));
            // The walk in: from the stand point toward the hidden feet, to 0.35 m from the planned front, the body's radius either side.
            var walkIn = true;
            var wayIn = spot.HidePoint - spot.StandPoint;
            wayIn *= (FrontRoomsHideSpots.ClosetStandOut - .35f) / Mathf.Max(.1f, -Vector3.Dot(wayIn, spot.Out));
            for (var t = 0f; t <= 1.001f && walkIn; t += .1f)
                for (var side = -1; side <= 1 && walkIn; side++)
                    walkIn = FrontRooms3DGame.SetPieceSightClear(feet, spot.StandPoint + wayIn * t + across * (side * ModuleUnits.PlayerRadius) + Vector3.up * standUp);
            // The 1.4 m offer (HideReach, flat, from the feet): in front of the opening (0.2 m past the hidden feet), the controller fitting.
            var reach = FrontRooms3DGame.HideReach;
            int offer = 0, offerSeen = 0;
            for (var dx = -reach; dx <= reach + 1e-3f; dx += .1f)
                for (var dz = -reach; dz <= reach + 1e-3f; dz += .1f)
                {
                    if (dx * dx + dz * dz > reach * reach + 1e-4f) continue;
                    var f = spot.StandPoint + new Vector3(dx, 0f, dz);
                    var off = f - spot.HidePoint;
                    off.y = 0f;
                    if (Vector3.Dot(off, spot.Out) <= .2f || !FrontRoomsHideSpots.ControllerClear(f, .03f, null)) continue;
                    offer++;
                    if (FrontRooms3DGame.SetPieceSightClear(feet, f + Vector3.up * standUp)) offerSeen++;
                }
            // Clear of all but itself: its body (the aim box less 2 cm), the half in front that its door opens over (0.35 m out) and the stand.
            var others = new List<string>();
            LessonOverlaps(spot.AimBox.center, spot.AimBox.extents - Vector3.one * .02f, Quaternion.identity, closet.transform, others);
            LessonOverlaps(closet.transform.TransformPoint(new Vector3(closet.OpeningCentreX, 1.02f, .16f)), new Vector3(.21f, .9f, .22f), closet.transform.rotation, closet.transform, others);
            // The hider sees the hall to its far end, where the phone rings: the gallery's line 1 m short of the far wall.
            var farEnd = world.transform.TransformPoint(new Vector3(glassX + l.gallerySide * (l.galleryLength * cs - 1f), 0f, lineZ));
            var farSeen = FrontRooms3DGame.SetPieceSightClear(farEnd, hideEye);
            // SetPieceSightClear stops short of the eye, so the doors are never on its line: the whole line, the doors shut as while hidden.
            closet.SetOpen(0f, 0f);
            Physics.SyncTransforms();
            var louvres = FrontRoomsSightLine.Clear(farEnd + Vector3.up * ModuleUnits.RelayEye, hideEye);
            closet.SetOpen(FrontRoomsHideCloset.DefaultOpen, 0f);
            Physics.SyncTransforms();
            // From the stair key's plate (its taker stands 0.8 m west of it), where the beat is armed: the pane's middle, as SetPiecePaneInView asks.
            var taker = world.transform.TransformPoint(new Vector3(l.station.x * cs + 9.4f, standUp, l.station.y * cs + 10.4f));
            var paneMiddle = world.transform.TransformPoint(new Vector3(glassX, 1.175f, lineZ));
            var paneSeen = !Physics.Linecast(taker, paneMiddle + (taker - paneMiddle).normalized * .3f, ~0, QueryTriggerInteraction.Ignore);
            var standClear = FrontRoomsHideSpots.ControllerClear(spot.StandPoint, .03f, null) && world.InStation(world.CellOf(spot.StandPoint));
            var charged = FrontRooms3DGame.SetPieceCharges(false, standSeen) && FrontRooms3DGame.SetPieceCharges(false, hideSeen);
            var hiderSafe = !FrontRooms3DGame.SetPieceCharges(true, standSeen) && !FrontRooms3DGame.SetPieceCharges(true, hideSeen);
            var local = world.transform.InverseTransformPoint(closet.transform.position) - new Vector3(l.station.x * cs, 0f, l.station.y * cs);
            var facing = world.transform.InverseTransformDirection(spot.Out);
            Check(hideSeen && farSeen && louvres && (paneSeen || l.gallerySide > 0) && standSeen && hideEdge && standEdge && hideMargin >= LessonEyeMin && standMargin >= LessonStripMin && bandMargin >= LessonStripMin
                    && walkIn && charged && hiderSafe && others.Count == 0 && standClear,
                tag + "the closet at station " + local.ToString("F2") + " facing " + facing.ToString("F0") + "; from the 13.5 m stand SetPieceSightClear sees the HIDE spot "
                + hideSeen + " (" + hideMargin.ToString("0.00") + " m inside" + (hideEdge ? "" : ", NO EDGE within 3 m") + ") and the offer stand " + standSeen + " ("
                + standMargin.ToString("0.00") + " m at the camera, " + bandMargin.ToString("0.00") + " m over 1.45-1.85 m" + (standEdge ? "" : ", NO EDGE within 3 m")
                + "), the walk in " + walkIn + ", the hall's far end from the hidden eye " + farSeen + ", through the shut doors' louvres " + louvres + "; the pane's middle from the stair key's plate " + paneSeen + "; not hiding there charged " + charged + ", hiding never " + hiderSafe + "; the 1.4 m offer seen on " + offerSeen + " of "
                + offer + " feet (" + (offer > 0 ? (100f * offerSeen / offer).ToString("0") : "0") + " %); nothing but the closet in its body or swing "
                + (others.Count == 0 ? "True" : "False (" + string.Join(", ", others.ToArray()) + ")") + ", the stand's controller fits in the station " + standClear);
        }
        finally
        {
            FrontRoomsSightLine.SetSeeThrough(seal, false);
            FrontRoomsSightLine.Prune();
        }
        return true;
    }

    // How far across the gallery's line the eye may move either way and still be seen (SetPieceSightClear, 2 cm steps), the smaller;
    // edge false when it is still seen 3 m out (no wall round the cut).
    static float LessonStripMargin(Vector3 feet, Vector3 eye, Vector3 across, out bool edge)
    {
        edge = true;
        if (!FrontRooms3DGame.SetPieceSightClear(feet, eye)) return 0f;
        var best = float.MaxValue;
        for (var s = -1; s <= 1; s += 2)
        {
            var d = .02f;
            while (d <= 3f && FrontRooms3DGame.SetPieceSightClear(feet, eye + across * (s * d))) d += .02f;
            if (d > 3f) edge = false;
            best = Mathf.Min(best, d - .02f);
        }
        return best;
    }

    // The colliders in a box that are not the closet's own, by name.
    static void LessonOverlaps(Vector3 centre, Vector3 half, Quaternion turn, Transform own, List<string> into)
    {
        var n = Physics.OverlapBoxNonAlloc(centre, half, lessonHits, turn, ~0, QueryTriggerInteraction.Ignore);
        for (var i = 0; i < n; i++)
            if (lessonHits[i] != null && !lessonHits[i].transform.IsChildOf(own) && !into.Contains(lessonHits[i].name)) into.Add(lessonHits[i].name);
    }

    // RG7 A8 (lands with CONTRACT_map_A8): E1 and E2 as built: the opening by the guard (both cells' ceilings against
    // ReceptionDoorMinCeiling), the leaf collider's top and the kit's reading of it, the kit's row, the header over the opening (by
    // the edge's build height and by two rays through the doorway's middle, 10 mm under and over the opening's top), and no other
    // door round the station 8 ft. With the reception doors off (ReceptionOff) only the last: nothing 8 ft.
    static void ReceptionTallOpenings(FrontRoomsMapWorld world, StartGroupLayout l, string label)
    {
        var text = new List<string>();
        var ok = true;
        var on = world.ReceptionDoorsOn;
        for (var which = 0; which < 2 && on; which++)
        {
            var door = world.ReceptionDoor(which);
            world.ReceptionDoorCells(which, out var inside, out var outside);
            var name = which == 0 ? "E1" : "E2";
            if (door == null || door.leaf == null) { ok = false; text.Add(name + " not built"); continue; }
            var ceilIn = MapGrid.CeilingHeight(world.Cache.ZoneOf(inside).height);
            var ceilOut = MapGrid.CeilingHeight(world.Cache.ZoneOf(outside).height);
            var top = world.DoorOpeningTopOf(door);
            var tall = world.IsTallReceptionOpening(door);
            var wantTall = Mathf.Min(ceilIn, ceilOut) >= FrontRoomsMapWorld.ReceptionDoorMinCeiling;
            var openingOk = tall == wantTall && Mathf.Abs(top - (wantTall ? FrontRoomsMapWorld.ReceptionDoorHeight : ModuleUnits.DoorHeight)) < 1e-4f
                && Mathf.Abs(top - FrontRoomsMapWorld.ReceptionOpeningTop(ceilIn, ceilOut)) < 1e-4f;
            // The leaf collider: the opening less DoorLeafGap, and the kit reads the same opening off it.
            var leaf = door.leaf.transform;
            var leafTop = leaf.localPosition.y + leaf.localScale.y * .5f;
            var kitReads = FrontRoomsInteractableKit.DoorOpeningTop(door);
            var leafOk = Mathf.Abs(leafTop - (top - ModuleUnits.DoorLeafGap)) < 1e-4f && Mathf.Abs(kitReads - top) < 1e-4f;
            // The kit's row for this door, as DressDoor picks it in the shipped game: the 8 ft pair iff the opening is 8 ft, A's 2.1 m
            // pair otherwise. Since 12-17 the shipped game sets the map's member hook (runRooms is on in FrontRoomsLevel0), which
            // gives a reception door Reception as the theme rule does; an earlier row's Run! world may have left its hook set, so it
            // is held off for this one read (the theme rule's answer).
            var hook = FrontRoomsInteractableKit.DoorMemberFromMap;
            FrontRoomsInteractableKit.DoorRow row;
            try
            {
                FrontRoomsInteractableKit.DoorMemberFromMap = null;
                row = FrontRoomsInteractableKit.DoorRowFor(world, door);
            }
            finally { FrontRoomsInteractableKit.DoorMemberFromMap = hook; }
            var kitTall = row != null && row.frame == "Kit_DoorFrame_SteelTall_DA" && row.leaf == "Kit_DoorLeaf_ReceptionTall_DA";
            var kitShort = row != null && row.frame == "Kit_DoorFrame_Steel_DA" && row.leaf == "Kit_DoorLeaf_Reception_DA";
            var kitOk = tall ? kitTall : kitShort;
            // The header: no reserved cell touches E1 or E2 (the start area lies south of D, X four cells north of C1), so the edge is
            // built at the taller cell's ceiling, from the opening's top up (BuildEdge drops a header under 5 cm).
            var header = Mathf.Max(ceilIn, ceilOut) - top;
            var mid = world.CrossingPoint(inside, outside);
            var across = world.CellCenter(outside) - world.CellCenter(inside);
            across.y = 0f;
            across.Normalize();
            var from = mid - across * .15f;
            var under = Physics.Raycast(from + Vector3.up * (top - .01f), across, out var underHit, .3f, ~0, QueryTriggerInteraction.Ignore);
            var over = Physics.Raycast(from + Vector3.up * (top + .01f), across, out var overHit, .3f, ~0, QueryTriggerInteraction.Ignore);
            var headerOk = header >= .05f && !under && over;
            ok &= openingOk && leafOk && kitOk && headerOk;
            text.Add(name + " " + inside + "|" + outside + " ceilings " + ceilIn.ToString("0.0") + " / " + ceilOut.ToString("0.0") + " m: opening " + top.ToString("0.000")
                + " (8 ft " + tall + ", by the guard " + wantTall + "), leaf collider top " + leafTop.ToString("0.000") + " (the kit reads " + kitReads.ToString("0.000")
                + "), kit " + (row != null ? row.code + " " + row.frame + " + " + row.leaf : "none") + ", header " + header.ToString("0.000") + " m (10 mm under the top a ray "
                + (under ? "hit " + underHit.collider.name : "crossed") + ", 10 mm over it " + (over ? "hit " + overHit.collider.name : "crossed") + ")");
        }
        // No other door round the station is 8 ft (none at all with the doors off).
        var others = 0;
        var s = l.station;
        for (var y = s.y - 2; y <= s.y + s.h + 1; y++)
        for (var x = s.x - 2; x <= s.x + s.w + 1; x++)
            foreach (var step in Steps)
            {
                var a = new GridCoord(x, y);
                var near = world.DoorBetween(a, a + step);
                if (near == null || world.DoorOpeningTopOf(near) <= ModuleUnits.DoorHeight + .01f) continue;
                if (on && (near == world.ReceptionDoor(0) || near == world.ReceptionDoor(1))) continue;
                others++;
            }
        ok &= others == 0;
        Check(ok, label + "8 ft openings (RG7 A8; the guard: both ceilings at least " + FrontRoomsMapWorld.ReceptionDoorMinCeiling.ToString("0.000") + " m): "
            + (on ? string.Join("; ", text.ToArray()) : "the reception doors off, nothing 8 ft (inert)") + "; other 8 ft doors round the station " + others);
    }

    // RG7 A8: the guard itself with a side forced Low. The planner never puts a Low cell beside E1 or E2, so no built world shows the
    // fallback; the map's own pure ReceptionOpeningTop does: Low beside Standard keeps DoorHeight (and the kit A's 2.1 m pair, whose
    // header and head trim clear the Low ceiling), Standard / Standard and Standard / Tall take 8 ft, and the edge falls on
    // ReceptionDoorMinCeiling = ReceptionDoorHeight + DoorTrimFace + ArchHeaderMin.
    static void ReceptionTallGuard()
    {
        const string label = "reception gate, the 8 ft guard (RG7 A8) with a side forced Low: ";
        float low = MapGrid.CeilingHeight(ZoneHeight.Low), standard = MapGrid.CeilingHeight(ZoneHeight.Standard), tall = MapGrid.CeilingHeight(ZoneHeight.Tall);
        var min = FrontRoomsMapWorld.ReceptionDoorMinCeiling;
        var tallTop = FrontRoomsMapWorld.ReceptionDoorHeight;
        var lowOut = FrontRoomsMapWorld.ReceptionOpeningTop(standard, low);
        var lowIn = FrontRoomsMapWorld.ReceptionOpeningTop(low, standard);
        var both = FrontRoomsMapWorld.ReceptionOpeningTop(standard, standard);
        var hall = FrontRoomsMapWorld.ReceptionOpeningTop(standard, tall);
        var under = FrontRoomsMapWorld.ReceptionOpeningTop(standard, min - .001f);
        var at = FrontRoomsMapWorld.ReceptionOpeningTop(standard, min);
        var thresholdOk = Mathf.Abs(min - (tallTop + FrontRoomsMapWorld.DoorTrimFace + ModuleUnits.ArchHeaderMin)) < 1e-4f && low < min && standard >= min && tall >= min;
        var fallback = Mathf.Abs(lowOut - ModuleUnits.DoorHeight) < 1e-4f && Mathf.Abs(lowIn - ModuleUnits.DoorHeight) < 1e-4f && Mathf.Abs(under - ModuleUnits.DoorHeight) < 1e-4f;
        var tallOk = Mathf.Abs(both - tallTop) < 1e-4f && Mathf.Abs(hall - tallTop) < 1e-4f && Mathf.Abs(at - tallTop) < 1e-4f;
        // What the fallback builds by a Low side: the header from the opening's top to the Standard wall top, the head trim under the
        // Low ceiling by at least an arch's header; and the kit's row for each opening.
        var header = standard - lowOut;
        var trimClear = low - (lowOut + FrontRoomsMapWorld.DoorTrimFace);
        var shortRow = FrontRoomsInteractableKit.DoorRowFor(FrontRoomsDoorMember.Reception, true, lowOut);
        var tallRow = FrontRoomsInteractableKit.DoorRowFor(FrontRoomsDoorMember.Reception, true, both);
        var kitOk = shortRow != null && shortRow.frame == "Kit_DoorFrame_Steel_DA" && shortRow.leaf == "Kit_DoorLeaf_Reception_DA"
            && tallRow != null && tallRow.frame == "Kit_DoorFrame_SteelTall_DA" && tallRow.leaf == "Kit_DoorLeaf_ReceptionTall_DA";
        // Unguarded, the 8 ft opening's head trim would stand this far into a Low ceiling.
        var unguarded = tallTop + FrontRoomsMapWorld.DoorTrimFace - low;
        Check(thresholdOk && fallback && tallOk && header >= .05f && trimClear >= ModuleUnits.ArchHeaderMin - 1e-4f && kitOk,
            label + "threshold " + min.ToString("0.000") + " m (8 ft " + tallTop.ToString("0.000") + " + head trim " + FrontRoomsMapWorld.DoorTrimFace.ToString("0.000")
            + " + an arch's header " + ModuleUnits.ArchHeaderMin.ToString("0.000") + "); Standard|Low " + lowOut.ToString("0.000") + ", Low|Standard " + lowIn.ToString("0.000")
            + ", Standard|Standard " + both.ToString("0.000") + ", Standard|Tall " + hall.ToString("0.000") + ", 1 mm under the threshold " + under.ToString("0.000") + ", at it "
            + at.ToString("0.000") + "; by a Low side the header is " + header.ToString("0.000") + " m and the head trim " + trimClear.ToString("0.000")
            + " m under the Low ceiling (unguarded the 8 ft head trim would stand " + unguarded.ToString("0.000") + " m into it); the kit: "
            + (shortRow != null ? shortRow.code + " " + shortRow.frame + " + " + shortRow.leaf : "none") + " at " + lowOut.ToString("0.000") + " m, "
            + (tallRow != null ? tallRow.code + " " + tallRow.frame + " + " + tallRow.leaf : "none") + " at " + both.ToString("0.000") + " m");
    }
}
