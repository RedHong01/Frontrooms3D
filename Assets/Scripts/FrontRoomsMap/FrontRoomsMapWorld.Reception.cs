using System;
using System.Collections.Generic;
using FrontRooms.Map;
using UnityEngine;

/// <summary>
/// What a key opens (the reception gate, Red 2026-11-22): Stair, the stair key (M3's floor key on the KeySpot hook, which opens the
/// EXIT: "NEEDS STAIR KEY"; also any other key the map builds), or Door, the reception's door key on the SECURITY counter, which
/// opens floor 1's two reception doors (research/tutorial/10_proposal.md section 3a calls it "the door key").
/// </summary>
public enum FrontRoomsKeyKind { Stair, Door }

/// <summary>
/// The reception gate (Red 2026-11-22; research/tutorial/10_proposal.md section 3a and 20_requests.md "Reception gate" RG1-RG3, RG9;
/// MAP_GENERATION.md "Reception gate"). Floor 1's first room (the station, Station_FrontDesk_4x4) gets:
/// - its two ways out into the floor, E1 (north, toward the EXIT) and E2 (west), made map doors on one lock (FrontRoomsMapCarve.
///   SetReceptionDoors: the carve's two arches forced to Door; today's door kit dresses them, 游戏视觉's look comes with RG7). They
///   are locked by their own rule (LockedByRule true for good, so the kit keeps its LOCKED model, the deadbolt drawn once open,
///   C15), and only the door key opens them (KeyFor): without it Describe says ReceptionLockedPrompt and Use or the body rattles
///   them as any keyless locked map door (DoorLocked, DoorRattled; the game gives the Relay no noise for them); with it E turns
///   the key (the unlock shot), and the commit unlocks BOTH doors at once and leaves the key in the lock (it goes from the hand:
///   DoorKeyHeld false). Body doors (1C): USE unlocks, then walking in opens. The start door (RoomStream's, NO REENTRY) is never
///   touched: it is not the map's;
/// - the door key ("Key · door", DoorKeyZone) lying flat on the SECURITY counter's transaction top at DoorKeySpotLocal (a
///   PROVISIONAL constant: 游戏视觉 proposes the spot with the two-key design, wf_8cf0eef1-82f; the look is the kit's dressed key with
///   the stub identity of DoorKeyZone, a PLACEHOLDER, never the stair key's desk fob). Look + E takes it, except while the read is
///   pending (ReceptionReadPending: the read gate on and the evacuation plan not read yet): then Describe says
///   ReceptionReadPrompt where "E  ·  TAKE KEY" would be, and E (or a walk-over) does nothing but raise DoorKeyRefused;
/// - the read itself is the game's to measure (FrontRooms3DGame.Reception.cs: the placard's close-up open 5 s in all, Red's D1);
///   it calls MarkReceptionPlanRead.
/// Since Red's 2026-12-09 (FrontRoomsMapWorld.ReceptionDesk.cs): a station whose KeySpot is on the wall key cabinet (Station_FrontDesk_4x4
/// since then) keeps BOTH keys in the cabinet instead: the door key hangs on CabinetDoorHook (DoorKeySpot), the stair key on the KeySpot;
/// the cabinet is shut until it is unlocked at the reception's terminal, with the guard's phone in the hand. The read gate below
/// works on the hung door key as it did on the counter's (教程设计's R6, 12-09): READ THE EVACUATION PLAN until the read.
/// One door (Red 2026-12-18, "第一个房间的时候不应该有2道门"; ~/FrontRoomsMapWork/notes/floor1_start_group_plan.md section 11, stage 1;
/// the game asks it, SetReception's oneDoor): E2's edge is a Wall (FrontRoomsMapCarve.SetReceptionDoors with e2Wall), E1 is the
/// reception's one door; the door key unlocks it alone. The floor stays whole (the carve's repair joins E1o and E2o without the
/// station). The tests' two-door rows keep the older overloads.
/// The terminal unlocks (Red 2026-12-18, "第一个门呢可以不用是钥匙…让这个电脑上就能去进行一个解锁。然后在…第一个这个 exit 的时候才要用这个钥匙去
/// 打开 exit"; with the stair key in hand, Red 2026-12-19 「有钥匙才放行第一扇门，可以」; the notes' section 11 stage 2; SetReception's
/// terminalUnlock, the game's default): no door key at all; the reception's terminal (FrontRoomsMapWorld.ReceptionDesk.cs) works
/// without a cabinet, its Unlock lobby door signs in and unlocks E1 (and E2 where it stands) only with the stair key in the hand
/// (UnlockReceptionAtTerminal: ReceptionUnlockedBy with E1's door, as the door key's commit raised it); until then E1 says
/// ReceptionLockedPrompt (LOCKED  ·  UNLOCK AT TERMINAL, the cabinet's signed row). The read gate gates nothing there (no door key:
/// Red's 12-18 「去掉」 for D1). The stair key is the floor's only key, on the station's KeySpot (the SILENT ALARM plate since stage 2).
/// Off (SetReception(false, ...), the profile's receptionDoors off, or -receptionDoorsOff): E1 and E2 are today's arches and
/// nothing here exists. Floor stations below floor 1 never have it. Everything resets with ForgetStation (a new floor, ClearStation).
/// </summary>
public sealed partial class FrontRoomsMapWorld
{
    /// <summary>The door key's identity wherever a key is named (keysHeld, KeyPickupStarted, KeyTaken, DoorUnlocked, the key HUD's StubIdentity). Never a zone.</summary>
    public static readonly GridCoord DoorKeyZone = new GridCoord(int.MinValue, int.MinValue + 1);

    /// <summary>The door key's object name (tools, tests, the bots).</summary>
    public const string DoorKeyName = "Key · door";

    /// <summary>
    /// The door key's spot (TWO-KEYS option C, research/ui_key_icon/two_keys/20_design.md; carried in the game visual line's RG7
    /// package with the coordinator's OK, journal 16:05): where the door key lies in the station module, in metres from the station's south-west corner, like a
    /// module marker: on Station_FrontDesk_4x4's SECURITY counter, its transaction ledge (Kit_StationCounter_Run120 at x 9.5, z 7.5:
    /// the ledge spans x 8.91-10.09, z 7.20-7.50, top 1.07 m), west of the register book (x 9.34-9.83), 51 mm in from the oak's
    /// visitor edge. The fob, ring and key lie in one line along the edge (FrontRoomsKeyAssembly.LayFlatLine: the disc west of the
    /// root, the key east). DoorKeySpotYaw turns the root's +Z to the visitor's side (south, the start door).
    /// </summary>
    public static readonly Vector3 DoorKeySpotLocal = new Vector3(9.145f, 1.07f, 7.243f);
    public const float DoorKeySpotYaw = 180f;

    /// <summary>
    /// PLACEHOLDER strings for 叙事设计 (RG5; layout 平面视觉): the door key's prompt before the read (where "E  ·  TAKE KEY" would be),
    /// the reception doors' locked line without the door key, and the door key's tag words (no 3D tag prints them yet: RG7).
    /// </summary>
    public const string ReceptionReadPrompt = "READ THE EVACUATION PLAN";
    public const string ReceptionLockedPrompt = "LOCKED  ·  UNLOCK AT TERMINAL";
    public const string DoorKeyTagText = "LOBBY DOORS";

    bool receptionDoors, receptionReadGate, receptionReadDone, receptionUnlocked, doorKeyTaken, receptionOneDoor, receptionTerminalUnlock;
    long receptionE1Edge, receptionE2Edge;
    float doorKeyRefusedAt = float.NegativeInfinity;

    /// <summary>The read is done (MarkReceptionPlanRead): once a floor.</summary>
    public event Action ReceptionPlanReadSet;
    /// <summary>E (a touch tap, a walk-over) on the door key while the read is pending: the key's position. Nothing is taken and nothing is heard.</summary>
    public event Action<Vector3> DoorKeyRefused;
    /// <summary>A locked reception door was tried (E or the body: right after DoorLocked and DoorRattled), with the door and the lock point.</summary>
    public event Action<Door, Vector3> ReceptionDoorTried;
    /// <summary>The door key turned in a reception door (the unlock's commit, after DoorUnlocked): both doors are unlocked and the key stays in that lock.</summary>
    public event Action<Door> ReceptionUnlockedBy;

    /// <summary>Floor 1's reception doors stand on this floor (SetReception): E1 and E2 are map doors on one lock.</summary>
    public bool ReceptionDoorsOn => receptionDoors;
    /// <summary>The reception has one door (12-18): E2 is a wall, E1 the one way out (SetReception's oneDoor).</summary>
    public bool ReceptionOneDoor => receptionDoors && receptionOneDoor;
    /// <summary>The terminal unlocks the reception (stage 2): no door key; Unlock lobby door at the terminal, with the stair key in the hand.</summary>
    public bool ReceptionTerminalUnlock => receptionDoors && receptionTerminalUnlock;
    /// <summary>The read gate applies on this floor (the profile's receptionReadGate, not -readGateOff, not read before in this launch).</summary>
    public bool ReceptionReadGate => receptionDoors && receptionReadGate;
    /// <summary>The evacuation plan was read on this floor (MarkReceptionPlanRead). False when the gate does not apply (nothing is counted then).</summary>
    public bool ReceptionPlanRead => receptionDoors && receptionReadDone;
    /// <summary>The door key refuses: the gate applies, the plan is not read yet and the key is still on the counter or its hook.</summary>
    public bool ReceptionReadPending => receptionDoors && receptionReadGate && !receptionReadDone && !doorKeyTaken;
    /// <summary>The door key is out (on the counter, or on its hook in the open cabinet) and Look + E takes it now.</summary>
    public bool DoorKeyTakeable => receptionDoors && !doorKeyTaken && !CabinetShutNow && !ReceptionReadPending;
    /// <summary>The door key is in the player's hand (taken, not yet turned in a reception door).</summary>
    public bool DoorKeyHeld => receptionDoors && keysHeld.Contains(DoorKeyZone);
    /// <summary>The door key was taken on this floor (it stays true once the key is in the lock).</summary>
    public bool DoorKeyTaken => receptionDoors && doorKeyTaken;
    /// <summary>The reception doors are still locked (the door key has not turned in either).</summary>
    public bool ReceptionLocked => receptionDoors && !receptionUnlocked;
    /// <summary>The door key has turned in a reception door: both are unlocked for the floor.</summary>
    public bool ReceptionUnlocked => receptionDoors && receptionUnlocked;

    /// <summary>
    /// Floor 1's reception gate (call after SetStation, before Begin; the game's ReceptionRunBegin): <paramref name="doors"/> makes E1
    /// and E2 map doors on one lock with the door key on the counter; <paramref name="readGate"/> makes the key wait for the read.
    /// The chunks holding the two edges are dropped from the cache and rebuilt if built. False, with today's arches and a warning
    /// when it was asked, with no floor-1 station or no carve holding E1 and E2; false (nothing asked) for doors off.
    /// </summary>
    public bool SetReception(bool doors, bool readGate) => SetReception(doors, readGate, false, false);

    /// <summary>
    /// SetReception with the desk (Red 2026-12-09, FrontRoomsMapWorld.ReceptionDesk.cs; the game's ReceptionRunBegin): with the keys in the
    /// station's cabinet, <paramref name="signIn"/> keeps the cabinet shut until the sign-in at the terminal (the terminal stands either
    /// way), and <paramref name="loosePhone"/> lays the last guard's phone on the guard's desk behind the counter. A station whose keys are not in a cabinet
    /// ignores both. Call ReceptionCabinetHeld (before HoldStation) with the same signIn, so no key is hung before this call.
    /// </summary>
    public bool SetReception(bool doors, bool readGate, bool signIn, bool loosePhone) => SetReception(doors, readGate, signIn, loosePhone, false);

    /// <summary>
    /// SetReception with <paramref name="oneDoor"/> (Red 2026-12-18, the first room's one door; the game's ReceptionRunBegin): E2's edge
    /// a Wall, E1 the reception's one door, which the door key unlocks alone.
    /// </summary>
    public bool SetReception(bool doors, bool readGate, bool signIn, bool loosePhone, bool oneDoor) => SetReception(doors, readGate, signIn, loosePhone, oneDoor, false);

    /// <summary>
    /// SetReception with <paramref name="terminalUnlock"/> (Red 2026-12-18 / 12-19, the first room's stage 2; the game's ReceptionRunBegin):
    /// no door key, the reception's terminal unlocks the doors with the stair key in the hand (and with no cabinet; signIn still asks the
    /// sign-in, loosePhone still lays the guard's phone on its desk); <paramref name="readGate"/> gates nothing then.
    /// </summary>
    public bool SetReception(bool doors, bool readGate, bool signIn, bool loosePhone, bool oneDoor, bool terminalUnlock)
    {
        var carve = Cache != null ? Cache.Carve : null;
        var wasDoors = carve != null && carve.ReceptionDoors;
        ForgetReception();
        if (!doors || !hasStation || station.floorStation || carve == null)
        {
            if (wasDoors && carve.SetReceptionDoors(false)) RebuildReceptionChunks();
            if (doors) Debug.LogWarning("[FrontRoomsMap] SetReception: " + (!hasStation ? "no station" : station.floorStation ? "a floor station (floor 1 only)" : "no carve on the cache") + "; no reception doors.");
            return false;
        }
        if (!carve.SetReceptionDoors(true, oneDoor))
        {
            Debug.LogWarning("[FrontRoomsMap] SetReception: the carve forces no E1 or E2 edge; no reception doors.");
            return false;
        }
        receptionDoors = true;
        receptionTerminalUnlock = terminalUnlock;
        // The read gate gates the door key's take: with the terminal's unlock there is none (D1, Red 12-18 「去掉」).
        receptionReadGate = readGate && !terminalUnlock;
        receptionOneDoor = oneDoor;
        receptionE1Edge = EdgeId(station.e1In, station.e1Out);
        // One door: E2 is a wall, so no door there is a reception door (0 matches nothing: IsReceptionDoor tests it first).
        receptionE2Edge = oneDoor ? 0 : EdgeId(station.e2In, station.e2Out);
        RebuildReceptionChunks();
        ReceptionDeskBegin(signIn, loosePhone);
        return true;
    }

    // E1's and E2's chunks: out of the cache (the next Get applies the carve's new kinds) and rebuilt if built.
    void RebuildReceptionChunks()
    {
        var l = station;
        var coords = new List<GridCoord>();
        foreach (var cell in new[] { l.e1In, l.e1Out, l.e2In, l.e2Out })
        {
            var coord = MapGrid.ChunkOf(cell);
            if (!coords.Contains(coord)) coords.Add(coord);
        }
        foreach (var coord in coords) Cache.Drop(coord);
        foreach (var coord in coords)
            if (built.ContainsKey(coord)) RebuildChunk(coord);
        TouchPassageRevision();
    }

    // ForgetStation's part: every reception state of the floor goes (the carve dies with the cache, or SetReception sets it again).
    void ForgetReception()
    {
        ReceptionDeskForget();
        receptionDoors = receptionReadGate = receptionReadDone = receptionUnlocked = doorKeyTaken = receptionOneDoor = receptionTerminalUnlock = false;
        receptionE1Edge = receptionE2Edge = 0;
        doorKeyRefusedAt = float.NegativeInfinity;
        keysHeld.Remove(DoorKeyZone);
        keysAnnounced.Remove(DoorKeyZone);
    }

    /// <summary>
    /// The game's read is done (FrontRooms3DGame.Reception.cs; tools and tests may call it): the door key takes from now on. Raises
    /// ReceptionPlanReadSet once a floor. False when the gate does not apply or the plan was read already.
    /// </summary>
    public bool MarkReceptionPlanRead()
    {
        if (!receptionDoors || !receptionReadGate || receptionReadDone) return false;
        receptionReadDone = true;
        ReceptionPlanReadSet?.Invoke();
        return true;
    }

    /// <summary>This door is one of floor 1's two reception doors (E1 or E2) while they stand.</summary>
    public bool IsReceptionDoor(Door door) => receptionDoors && door != null && (door.edge == receptionE1Edge || (receptionE2Edge != 0 && door.edge == receptionE2Edge));

    /// <summary>This collider is a reception door's leaf.</summary>
    public bool IsReceptionDoorLeaf(Collider c) => receptionDoors && c != null && doorByCollider.TryGetValue(c, out var door) && IsReceptionDoor(door);

    /// <summary>The reception door standing now: 0 = E1 (north, toward the EXIT), 1 = E2 (west); null while its chunk is not built or with no reception doors.</summary>
    public Door ReceptionDoor(int which)
    {
        if (!receptionDoors) return null;
        return which == 0 ? DoorBetween(station.e1In, station.e1Out) : DoorBetween(station.e2In, station.e2Out);
    }

    /// <summary>A reception door's two cells: <paramref name="inside"/> the station's, <paramref name="outside"/> the floor's (0 = E1, 1 = E2). False with no reception doors, and for E2 with one door (a wall there).</summary>
    public bool ReceptionDoorCells(int which, out GridCoord inside, out GridCoord outside)
    {
        inside = which == 0 ? station.e1In : station.e2In;
        outside = which == 0 ? station.e1Out : station.e2Out;
        return receptionDoors && (which == 0 || !receptionOneDoor);
    }

    /// <summary>
    /// Where the door key lies (DoorKeySpotLocal in the station, world space): the counter's surface point, its turn (yaw
    /// DoorKeySpotYaw: forward toward the visitor's side) and its cell. False with no reception doors, and with the terminal's
    /// unlock (there is no door key).
    /// </summary>
    public bool DoorKeySpot(out Vector3 position, out Quaternion rotation, out GridCoord cell)
    {
        position = Vector3.zero;
        rotation = Quaternion.identity;
        cell = default;
        if (!receptionDoors || !hasStation || receptionTerminalUnlock) return false;
        // Red 2026-12-09: with the keys in the cabinet the door key hangs on its hook there (the host's turn, +Z the room).
        if (KeysInCabinet) return CabinetHook(CabinetDoorHook, out position, out rotation, out cell);
        var local = new Vector3(station.station.x * MapGrid.CellSize + DoorKeySpotLocal.x, DoorKeySpotLocal.y, station.station.y * MapGrid.CellSize + DoorKeySpotLocal.z);
        position = transform.TransformPoint(local);
        rotation = transform.rotation * Quaternion.Euler(0f, DoorKeySpotYaw, 0f);
        cell = CellAt(local);
        return true;
    }

    /// <summary>The key's kind (FrontRoomsKeyKind): Door for the door key, Stair for every other key (the floor key, and a zone key where one is built).</summary>
    public static FrontRoomsKeyKind KeyKindOf(GridCoord zone) => zone == DoorKeyZone ? FrontRoomsKeyKind.Door : FrontRoomsKeyKind.Stair;

    /// <summary>The player holds a key of this kind now.</summary>
    public bool HoldsKeyKind(FrontRoomsKeyKind kind)
    {
        foreach (var zone in keysHeld)
            if (KeyKindOf(zone) == kind) return true;
        return false;
    }

    /// <summary>The kinds of the keys in the player's hand now, each once (Door first): cleared, then filled. Returns the count.</summary>
    public int HeldKeyKinds(List<FrontRoomsKeyKind> into)
    {
        into.Clear();
        if (HoldsKeyKind(FrontRoomsKeyKind.Door)) into.Add(FrontRoomsKeyKind.Door);
        if (HoldsKeyKind(FrontRoomsKeyKind.Stair)) into.Add(FrontRoomsKeyKind.Stair);
        return into.Count;
    }

    /// <summary>
    /// The wayfinding's lock test (FrontRoomsWayfinding.WorldMap.LockedAgainst) without a Vector3: the player holds the key that opens
    /// this door from <paramref name="from"/>: the door key for a reception door, else HoldsKeyAt's (the zone's key, or M3's floor key).
    /// </summary>
    public bool HoldsKeyFor(Door door, GridCoord from) => IsReceptionDoor(door) ? keysHeld.Contains(DoorKeyZone) : HoldsKeyAt(from);

    // E on the door key while the read is pending (Use; CollectKeys' walk-over): no take, DoorKeyRefused (one a Rattle.Duration).
    void RefuseDoorKey(Vector3 at)
    {
        if (doorClock - doorKeyRefusedAt < FrontRoomsShotTimings.Rattle.Duration) return;
        doorKeyRefusedAt = doorClock;
        DoorKeyRefused?.Invoke(at);
    }

    // BuildInto: the door key on the counter, in the chunk holding its cell, until taken (a rebuild never brings it back after).
    void SpawnDoorKeyIn(BuiltChunk chunk, GridCoord coord)
    {
        if (!receptionDoors || doorKeyTaken || keysHeld.Contains(DoorKeyZone) || !DoorKeySpot(out var at, out var turn, out var cell) || MapGrid.ChunkOf(cell) != coord) return;
        // Red 2026-12-09: in the cabinet the door key hangs on its hook once the cabinet is open (as the stair key: SpawnFloorKey).
        if (KeysInCabinet)
        {
            if (CabinetShutNow) return;
            var hung = NewKey(chunk, DoorKeyZone, DoorKeyName, out var dressedHung, true);
            hung.transform.SetPositionAndRotation(dressedHung ? at : at + Vector3.up * .06f, turn);
            chunk.keys.Add((hung, DoorKeyZone, false));
            return;
        }
        // PLACEHOLDER look: NewKey's key (the kit's dressed key with DoorKeyZone's stub identity lying flat, its root on the surface
        // point; else the glowing cube 6 cm up), never hung, never spinning. 游戏视觉's two-key design replaces it (wf_8cf0eef1-82f).
        var key = NewKey(chunk, DoorKeyZone, DoorKeyName, out var dressed, false);
        key.transform.SetPositionAndRotation(dressed ? at : at + Vector3.up * .06f, turn);
        chunk.keys.Add((key, DoorKeyZone, false));
    }

    // CommitUnlock's part for a reception door: both doors unlocked for the floor, the key left in the lock (out of the hand).
    // True when this commit unlocked the reception (the caller raises ReceptionUnlockedBy after DoorUnlocked).
    bool UnlockReception(Door door)
    {
        if (!IsReceptionDoor(door) || receptionUnlocked) return false;
        receptionUnlocked = true;
        unlockedDoors.Add(receptionE1Edge);
        if (receptionE2Edge != 0) unlockedDoors.Add(receptionE2Edge);
        keysHeld.Remove(DoorKeyZone);
        TouchPassageRevision();
        return true;
    }

    void RaiseReceptionUnlocked(Door door) => ReceptionUnlockedBy?.Invoke(door);

    // The terminal's unlock (ReceptionDesk.cs's Unlock lobby door, with the stair key in the hand): E1 (and E2 where it stands) unlocked for
    // the floor as the door key's commit leaves them, no key in any lock; ReceptionUnlockedBy with E1's door (null while its chunk is not
    // built), so A40's clock, the events and the bots read the same moment. False unless the terminal unlocks and the doors are locked.
    bool UnlockReceptionAtTerminal()
    {
        if (!receptionDoors || !receptionTerminalUnlock || receptionUnlocked) return false;
        receptionUnlocked = true;
        unlockedDoors.Add(receptionE1Edge);
        if (receptionE2Edge != 0) unlockedDoors.Add(receptionE2Edge);
        TouchPassageRevision();
        ReceptionUnlockedBy?.Invoke(ReceptionDoor(0));
        return true;
    }

    /// <summary>
    /// Tools only (the autopilot's fail-safe after a FAIL row, so a run never stalls in the reception): both reception doors unlocked
    /// as a commit would leave them, the door key (if held) in the lock, ReceptionUnlockedBy raised with E1's door (null when it is
    /// not built). False when there is nothing to unlock.
    /// </summary>
    public bool UnlockReceptionForTools()
    {
        if (!receptionDoors || receptionUnlocked) return false;
        receptionUnlocked = true;
        doorKeyTaken = true;
        unlockedDoors.Add(receptionE1Edge);
        if (receptionE2Edge != 0) unlockedDoors.Add(receptionE2Edge);
        keysHeld.Remove(DoorKeyZone);
        TouchPassageRevision();
        ReceptionUnlockedBy?.Invoke(ReceptionDoor(0));
        return true;
    }
}
