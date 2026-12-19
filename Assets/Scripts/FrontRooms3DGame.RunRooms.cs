using System.Globalization;
using FrontRooms.Map;
using UnityEngine;

// Run! rooms (L7; CR-2 and the map hooks' game side), only while the map holds Run! rooms (map.RunRoomsOn: the level
// profile's runRooms, default off, or the tools' -autopilotRunRooms). With it off nothing here is wired or ticked, and
// the game is today's.
// - Open (A40): the map plans no Run! room in a zone met before the run's first send. The game raises map.RunRoomsOpen
//   once the Relay has been sent (its first send, or its first time on the map); the map keeps it through the floors.
//   12-17 (关卡设计; Red 12-16 23:5x in the coordinator's chat, 「先做 Run! 房」): the deck deals from B1 (the planner's minFloor)
//   whatever the tier, the run's first deal never nothing, on the floor's way first (start door -> station -> EXIT, set by
//   the map at Begin: FrontRoomsRunRooms.BeginWay); one RUN · way line per floor says how it went.
// - The trip (CR-2, RELAY 6): RoomTriggered(Alarm, room, "run") is a device. Under FRONTROOMS_RELAY_V2 it reaches the
//   director as a device trigger at the device (error 0; RELAX included; on the map a re-dispatch while the budget lasts,
//   else heard and queued) and the on-map ears hear it at the device loudness (45). On v1 it is v1's device bridge (the
//   foil's): one noise of the device loudness at the device.
// - The reset (CR-2): v2, the director's Away (the Relay's WITHDRAW ends off the map); v1 has no WITHDRAW, so the zone
//   resets once the Relay has been calm (Dormant, Listen or Wander) RunResetCalmSecondsV1 since the last trip (SP).
// - CR-4: each warning burst on a Run! room is forwarded to the rig (map.RunRoomWarned) with the Relay's stage.
// - The Run! rethink (71 s.9, cards 1-6): the map deals one Run! a floor from the run's deck (map.RunRoomDealt: a room of its
//   length and twist, or nothing), marks the first room the player meets (map.RunRoomMet: plain first) and seats a receding
//   end (map.RunRoomSeated); the game only logs them.
// - Logs: RUN lines for every room planned, dealt, met, built, tripped, seated and reset (the tester's report fields).
// - The rules codex (12-17, 交互设计's FrontRoomsCodex): every trip calls FrontRoomsCodex.Learn(RunRoomRingsAlarm); only the first ever stores it.
public sealed partial class FrontRooms3DGame
{
    /// <summary>v1's stand-in for the zone reset (v2's WITHDRAW): seconds of a calm Relay since the last trip (SP).</summary>
    const float RunResetCalmSecondsV1 = 20f;
#if !FRONTROOMS_RELAY_V2
    float runCalmFor;
#endif
    float runLastTripAt = -1f;
    // 12-17: the floor planner whose RUN · way line was logged (one per floor).
    FrontRoomsRunRooms runWayLogged;

    /// <summary>Once per map run, after the Relay (and v2's director) exist: wire the map's Run! events; nothing with Run! rooms off.</summary>
    void WireRunRooms()
    {
        if (map == null || !map.RunRoomsOn) return;
#if !FRONTROOMS_RELAY_V2
        runCalmFor = 0f;
#endif
        runLastTripAt = -1f;
        var rules = map.RunRooms.Rules;
        Log("RUN · Run! rooms ON · call 2 (forced goal door) " + (rules.goalDoorForced ? "on" : "off") + ", call 5 (Office zones) " + (rules.office ? "on" : "off")
            + (rules.force ? ", placement FORCED (tools)" : "") + " · " + (rules.ByFloor ? "from floor " + rules.minFloor + " (B1) whatever the tier, the run's first deal " + (rules.firstDealRoom ? "never nothing" : "as dealt")
                + ", on the way first (" + rules.wayCells + " cells, then any after " + rules.wayFallbackZones + " passed over)" : "tier " + rules.minTier + "+")
            + ", after the run's first send, " + rules.minStartCells + "+ cells from the start door, not the arrival zone"
            + " · " + (map.RunRooms.DeckMode ? "one a floor from the deck" : "per zone") + ", calm " + (rules.calm ? "on" : "off") + ", Run door " + (rules.doorEntrance ? "on" : "off")
            + ", receding " + (rules.recede ? "on" : "off") + ", ramp " + (rules.ramps ? "on" : "off") + (rules.forceCard.IsNothing ? "" : ", every room " + rules.forceCard + " (tools)"));
        map.RunRoomPlanned += room => Log("RUN · planned " + RunRoomText(room) + " · floor " + floor + ", zone tier " + room.Tier);
        map.RunRoomDealt += deal => Log("RUN · deck · " + deal + " · map floor " + map.RunFloor + (map.RunDeck != null ? ", met " + map.RunDeck.Met : ""));
        map.RunRoomMet += room =>
        {
            Event("run", "met " + room.Id);
            Log("RUN · met " + RunRoomText(room) + " at " + elapsed.ToString("0.0", CultureInfo.InvariantCulture) + " s (the run flag: twists may come from now on)");
        };
        map.RunRoomSeated += room => Log("RUN · seated room " + room.Id + " at " + room.OpenCells + " cells (" + room.VariantText + ")" + (room.Seated ? ", its last seat: the goal door is real" : ""));
        map.RunRoomBuilt += OnRunRoomBuilt;
        map.RunRoomDropped += room => Event("run", "dropped " + room.Id);
        map.RoomTriggered += OnRunRoomTriggered;
        map.RoomReset += room =>
        {
            Event("run", "reset " + room.Id);
            Log("RUN · reset room " + room.Id + " at " + elapsed.ToString("0.0", CultureInfo.InvariantCulture) + " s (armed again" + (room.WaitForExit ? ", trips again once the player has left it" : "") + ")");
        };
        // A burst plays on the player's room set (its centre may lie on lamps outside the corridor, which has none of its own).
        if (warnLamps != null) warnLamps.WarnBurst += (centre, lamps) => { if (playerRoot != null) map.ForwardRunWarn(playerRoot.position, relay != null ? relay.WarnStage : 0); };
#if FRONTROOMS_RELAY_V2
        // CR-2: the zone resets when the Relay's WITHDRAW ends off the map (the director's Away).
        if (director != null) director.Away += reason =>
        {
            var n = map.ResetRunRooms();
            if (n > 0) Log("RUN · the Relay went away (" + reason + "): " + n + " Run! room" + (n == 1 ? "" : "s") + " reset");
        };
#endif
    }

    /// <summary>Each frame of map play (after the Relay's tick): Open once the first send is out; v1's reset bridge.</summary>
    void UpdateRunRooms(float dt)
    {
        if (relay == null) return;
        if (!map.RunRoomsOpen && (relay.FirstSendDone || relay.OnMap))
        {
            map.RunRoomsOpen = true;
            var r = map.RunRooms.Rules;
            Log("RUN · open at " + elapsed.ToString("0.0", CultureInfo.InvariantCulture) + " s on floor " + floor + ": the run's first send has gone out (A40); "
                + (r.ByFloor ? "from floor " + r.minFloor + " (B1) on, zones met may hold a Run! room, whatever the tier" : "zones met from now on at tier " + r.minTier + "+ may hold a Run! room"));
        }
        // 12-17: one line per floor once the map has set the floor's way (Begin): the way, the zones met before it that waited,
        // and where the floor's Run! went so far (the deck's own line says the card).
        var run = map.RunRooms;
        if (run != null && run.HasWay && runWayLogged != run)
        {
            runWayLogged = run;
            var way = run.Way;
            var text = new System.Text.StringBuilder();
            for (var i = 0; i < way.Count; i++) text.Append(i == 0 ? "" : " -> ").Append(way[i]);
            var deal = map.RunDeck != null ? map.RunDeck.DealOn(map.RunFloor) : null;
            Log("RUN · way · floor " + floor + " (map floor " + map.RunFloor + "): " + text + " (start door" + (way.Count > 2 ? ", station" : "") + ", N) · " + run.WaitedForBegin
                + " zones met while the EXIT and the station were planned waited for it · " + (deal == null ? "not dealt yet"
                    : deal.Built.IsNothing ? "dealt nothing" : "room " + deal.RoomId + " " + deal.Built + (deal.Where != null ? " (" + deal.Where + ")" : ""))
                + (run.Rules.ByFloor && run.Floor < run.Rules.minFloor ? " · this floor never deals (below B1)" : ""));
        }
#if !FRONTROOMS_RELAY_V2
        if (!map.AnyRunRoomTripped) { runCalmFor = 0f; return; }
        var s = relay.State;
        runCalmFor = s == HunterState.Dormant || s == HunterState.Listen || s == HunterState.Wander ? runCalmFor + dt : 0f;
        if (runCalmFor < RunResetCalmSecondsV1 || elapsed - runLastTripAt < RunResetCalmSecondsV1) return;
        runCalmFor = 0f;
        var n = map.ResetRunRooms();
        if (n > 0) Log("RUN · v1 reset: the Relay calm " + RunResetCalmSecondsV1.ToString("0", CultureInfo.InvariantCulture) + " s after the last trip: " + n + " Run! room" + (n == 1 ? "" : "s") + " armed again");
#endif
    }

    void OnRunRoomBuilt(FrontRoomsRunRoom room)
    {
        Event("run", "built " + room.Id);
        // The tester's fields: the finish (CR-3), the lamps the map built in it (CR-4: none), the goal door (M8, CR-6).
        var lamps = 0;
        foreach (var c in room.Cells) if (map.LampLevel(c) != FrontRoomsMapWorld.NoLamp) lamps++;
        var door = map.DoorBetween(room.GoalCell, room.Beyond);
        Log("RUN · built " + RunRoomText(room) + " · " + room.State + " · map lamps in it " + lamps + " · goal door " + (door == null ? "NOT BUILT"
            : "member " + (map.DoorMemberFor(door)?.ToString() ?? "theme") + ", locked by rule " + map.LockedByRule(door) + (door.rig != null ? ", dressed" : ", cube"))
            + " · Run finish on its cells, " + (room.EntranceDoor ? "entrance Run door " + RunDoorText(map.DoorBetween(room.Outside, room.Cells[0])) : "arch " + FrontRoomsRunRooms.ArchWidth.ToString("0.0", CultureInfo.InvariantCulture) + " m centred"));
    }

    // Card 5: the entrance Run door as built (its member, the lock rule, dressed or a cube), as the goal door's text says it.
    string RunDoorText(FrontRoomsMapWorld.Door door)
    {
        return door == null ? "NOT BUILT" : "member " + (map.DoorMemberFor(door)?.ToString() ?? "theme") + ", locked by rule " + map.LockedByRule(door) + (door.rig != null ? ", dressed" : ", cube");
    }

    void OnRunRoomTriggered(ModuleTrigger trigger, FrontRoomsRunRoom room, string tag)
    {
        var p = map.RunDevicePoint(room);
        runLastTripAt = elapsed;
#if !FRONTROOMS_RELAY_V2
        runCalmFor = 0f;
#endif
        Event("run", "tripped " + room.Id);
        // The rules codex (交互设计's FrontRoomsCodex, 12-17): a Run! room rings the alarm. Every ring asks; only the first ever stores it.
        if (FrontRoomsCodex.Learn(FrontRoomsRule.RunRoomRingsAlarm)) Log("RUN · codex: " + FrontRoomsRule.RunRoomRingsAlarm + " learned at this ring (the first ever)");
        Log("RUN · tripped " + RunRoomText(room) + " · " + trigger + " \"" + tag + "\" at " + elapsed.ToString("0.0", CultureInfo.InvariantCulture) + " s (trip " + room.Trips + ", from the "
            + (room.TrippedFromGoal ? "goal" : "entrance") + " end, arming " + (room.TrippedFromGoal ? room.GoalTrip : room.EntranceTrip).ToString("0.0", CultureInfo.InvariantCulture) + " m in), device "
            + Flat(p) + " · the Relay " + (relay != null ? relay.State.ToString() : "none"));
#if FRONTROOMS_RELAY_V2
        // RELAY 6 (ModuleTrigger.Alarm -> DeviceTrigger): a device call to the device, sharing the trigger budget; the on-map ears hear it.
        RelayNoise(RelayNoiseKind.Device, p);
        director?.DeviceTrigger(p, FrontRoomsRunRooms.Tag);
#elif UNITY_EDITOR
        // v1 (the foil's bridge): one noise of the device loudness at the device.
        AutopilotNoise(AutoCauseOther, p, hunterTuning.deviceLoudness);
#else
        relay?.Noise(p, hunterTuning.deviceLoudness);
#endif
    }

    static string RunRoomText(FrontRoomsRunRoom room) =>
        "Run! room " + room.Id + " (" + room.VariantText + (room.Card != default(RunCard) && room.Card.cells != room.LengthCells ? ", dealt " + room.Card : "") + ", zone " + room.Zone + " " + room.Theme
        + ", cells " + room.Cells[0] + " -> " + room.GoalCell + ", " + (room.EntranceDoor ? "Run door" : "arch") + " from " + room.Outside
        + ", goal door to " + room.Beyond + " " + room.BeyondHeight + ", yaw " + room.Yaw.ToString("0", CultureInfo.InvariantCulture) + ")";
}
