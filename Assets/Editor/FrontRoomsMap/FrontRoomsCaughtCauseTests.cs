using System;
using System.Collections.Generic;
using System.Text.RegularExpressions;
using FrontRooms.Map;
using UnityEditor;
using UnityEngine;

/// <summary>
/// EditMode tests for TR5, the caught card's alarm log (research/tutorial/20_requests.md TR5): FrontRoomsCaughtCause, the policy's
/// loudest kind since Attention last rested (FrontRoomsRelayDirectorPolicy.LoudestSinceRest), the device id carried on the call
/// (FrontRoomsRelayCall.DeviceId) and the director's visits, driven against a fake hunter (no scene, no map), and the game's own
/// side on a game component that never woke (by reflection: no run, no card, no sound, no save). They run with or without
/// FRONTROOMS_RELAY_V2. The hunter's own catch (CaughtHow: the lock-on's touch or sight, a thrown door) is a one-line filing over
/// FrontRoomsCaughtCause.HowOfLockOn, checked here through that function.
/// Covered: every disturbance kind, device id and call cause maps to its line (the row's words, and the placeholders for the kinds
/// and devices the row does not name), every line has a unique machine token, and the lines through T are the English ones'; the
/// biggest gain since the meter last rested (not the last one; a tie goes to the later; a clamp counts what was added; the meter
/// rests at Disarm, at an Away and when its decay brings it back to rest, not at a PENDING drop); a device call keeps its id when
/// it starts pending, waits in the queued slot (on the map, behind floor 1's held first call, after a PENDING drop) and is placed;
/// the director's visit: an Attention call names its loudest kind, the held station take its device, a walk re-dispatch is the same
/// visit now for its device, a handoff begins a new visit with its device, an Away and Disarm end it (no visit: no raw cause either); sweep,
/// gate and summon give ROUTINE PATROL; how: sight, contact, door thrown; unknown gives no line (no visit, an unknown device,
/// nothing heard, a retry into the same maze), the catch freezes the record; the events detail "why=TOKEN how=TOKEN"; the game
/// files the catch once (FileCaughtCause, NEXT by RetryIsNewBuilding: the profile's Map Seed, the autopilot's seed) and writes the
/// outcome row, then the caught row (EventCatch).
/// Headless: -executeMethod FrontRoomsCaughtCauseTests.RunBatch -quit (throws on FAIL).
/// </summary>
public static class FrontRoomsCaughtCauseTests
{
    // A quarter second is exact in binary, so the clocks below land on whole seconds.
    const float Dt = .25f;
    static readonly Vector3 Feet = new Vector3(10f, 0f, 5f);
    static readonly Vector3 Eye = new Vector3(10f, 1.6f, 5f);
    static readonly Vector3 Forward = new Vector3(0f, 0f, 1f);
    static readonly Vector3 Target = new Vector3(40f, 0f, 40f);
    static readonly Vector3 DevicePoint = new Vector3(30f, 0f, 12f);

    /// <summary>What the director drives, recorded, with V3b's half: the test sets State and what RedispatchKind answers on the map.</summary>
    sealed class FakeHunter : IFrontRoomsRelayHunter, IFrontRoomsRelayHunterV3b
    {
        public HunterState State { get; set; } = HunterState.Dormant;
        public bool Armed => State != HunterState.Dormant;
        public bool OnMap => FrontRoomsMapHunter.IsOnMap(State);
        public int WarnStage { get; set; }
        public bool PlayerPerceivesRelay { get; set; }
        public Vector3 Position { get; set; }
        public Vector3 SweepTarget { get; set; }
        public FrontRoomsRelayRedispatchKind Kind = FrontRoomsRelayRedispatchKind.Walk;
        public int Placements, Handoffs, Redirects, Sweeps;
        public FrontRoomsRelayCall LastCall;
        public event Action<FrontRoomsRelayAwayReason> WentAway;
        // Never raised here: no give-up beat in these rows.
        public event Action<Vector3> GaveUp { add { } remove { } }

        public void Arm()
        {
            if (State == HunterState.Dormant) State = HunterState.Away;
        }

        public void Disarm() => State = HunterState.Dormant;

        public bool Dispatch(FrontRoomsRelayCall call, FrontRoomsRelayPlacement placement, Vector3 playerFeet, Vector3 playerEye, Vector3 playerForward)
        {
            if (State != HunterState.Away) return false;
            Placements++;
            LastCall = call;
            State = HunterState.Arrive;
            return true;
        }

        public void Fade(bool hardEnd)
        {
        }

        public void CapChase(float loseSeconds)
        {
        }

        public void SendAway(FrontRoomsRelayAwayReason reason)
        {
            if (State == HunterState.Dormant || State == HunterState.Away) return;
            State = HunterState.Away;
            WentAway?.Invoke(reason);
        }

        public FrontRoomsRelayRedispatchKind RedispatchKind(Vector3 point, Vector3 playerFeet, Vector3 playerEye) =>
            OnMap ? Kind : FrontRoomsRelayRedispatchKind.Queue;

        public bool Handoff(FrontRoomsRelayCall call, Vector3 playerFeet, Vector3 playerEye, Vector3 playerForward)
        {
            if (!OnMap) return false;
            Handoffs++;
            LastCall = call;
            State = HunterState.Arrive;
            return true;
        }

        public bool Redirect(FrontRoomsRelayCall call)
        {
            if (!OnMap) return false;
            Redirects++;
            State = HunterState.Hunt;
            return true;
        }

        public bool Sweep(FrontRoomsRelayCall call, bool relaxed, Vector3 playerFeet, Vector3 playerEye, Vector3 playerForward, Vector3 playerHeading)
        {
            if (State != HunterState.Away) return false;
            Sweeps++;
            LastCall = call;
            SweepTarget = playerFeet + playerHeading * 25f;
            State = HunterState.Arrive;
            return true;
        }
    }

    static int checks;

    [MenuItem("FrontRooms/Map/Test caught card cause (TR5)")]
    public static void Run() => Execute();

    public static void RunBatch() => Execute();

    static void Execute()
    {
        checks = 0;

        Check("every disturbance kind maps to its line: the row's RUNNING HEARD, DOOR SLAMMED, DOOR FORCED, LOW-BATTERY TONE, CHARGER HEARD; placeholders for walk, ease, unlock, pry, other and rattle; none left out", () =>
        {
            var kinds = new[]
            {
                FrontRoomsRelayDisturbanceKind.Walk, FrontRoomsRelayDisturbanceKind.Sprint, FrontRoomsRelayDisturbanceKind.EaseDoor,
                FrontRoomsRelayDisturbanceKind.Unlock, FrontRoomsRelayDisturbanceKind.Barge, FrontRoomsRelayDisturbanceKind.Slam,
                FrontRoomsRelayDisturbanceKind.Pry, FrontRoomsRelayDisturbanceKind.Other, FrontRoomsRelayDisturbanceKind.Rattle,
                FrontRoomsRelayDisturbanceKind.PhoneDock, FrontRoomsRelayDisturbanceKind.PhoneBeep
            };
            var lines = new[]
            {
                "ALARM: FOOTSTEPS HEARD", "ALARM: RUNNING HEARD", "ALARM: DOOR OPENED", "ALARM: DOOR UNLOCKED", "ALARM: DOOR FORCED",
                "ALARM: DOOR SLAMMED", "ALARM: WINDOW PRIED", "ALARM: NOISE HEARD", "ALARM: LOCKED DOOR TRIED", "ALARM: CHARGER HEARD",
                "ALARM: LOW-BATTERY TONE"
            };
            var ok = Enum.GetValues(typeof(FrontRoomsRelayDisturbanceKind)).Length == kinds.Length;
            for (var i = 0; i < kinds.Length; i++)
                ok &= FrontRoomsCaughtCause.WhyLine(FrontRoomsCaughtCause.WhyOfKind(kinds[i])) == lines[i];
            foreach (FrontRoomsRelayDisturbanceKind kind in Enum.GetValues(typeof(FrontRoomsRelayDisturbanceKind)))
                ok &= FrontRoomsCaughtCause.WhyOfKind(kind) != FrontRoomsCaughtWhy.Unknown;
            return ok;
        });

        Check("every device maps to its line: glass GLASS BROKEN, the station take STAIR KEY REMOVED; a Run! room, an alarm door and a foiled window their placeholders; an unknown or missing id none", () =>
        {
            var alarmDoor = FrontRoomsAlarmDoors.DeviceId(new GridCoord(7, 1), new GridCoord(8, 1));
            var foiled = FrontRoomsFoil.DeviceId(new GridCoord(3, 5), new GridCoord(3, 4));
            var ids = new[] { "glass", "station", FrontRoomsRunRooms.Tag, alarmDoor, foiled, FrontRoomsAlarmDoors.Tag, FrontRoomsFoil.Tag };
            var lines = new[]
            {
                "ALARM: GLASS BROKEN", "ALARM: STAIR KEY REMOVED", "ALARM: ROOM ALARM TRIPPED", "ALARM: DOOR ALARM TRIPPED",
                "ALARM: WINDOW ALARM TRIPPED", "ALARM: DOOR ALARM TRIPPED", "ALARM: WINDOW ALARM TRIPPED"
            };
            var ok = FrontRoomsCaughtCause.GlassDeviceId == "glass" && FrontRoomsCaughtCause.StationDeviceId == "station"
                && alarmDoor.StartsWith("alarmdoor:", StringComparison.Ordinal) && foiled.StartsWith("foil:", StringComparison.Ordinal);
            for (var i = 0; i < ids.Length; i++)
                ok &= FrontRoomsCaughtCause.WhyLine(FrontRoomsCaughtCause.WhyOfDevice(ids[i])) == lines[i];
            var unknown = new[] { null, "", "lamp", "glass:2", "stations", "foilx", "runner", "alarmdoors" };
            foreach (var id in unknown)
                ok &= FrontRoomsCaughtCause.WhyOfDevice(id) == FrontRoomsCaughtWhy.Unknown && FrontRoomsCaughtCause.WhyLine(FrontRoomsCaughtCause.WhyOfDevice(id)) == null;
            return ok;
        });

        Check("every call cause maps: Attention by its loudest kind (none without one), Device and Handoff by the device id (none without one), Sweep, Gate and Summon a ROUTINE PATROL whatever they carry", () =>
        {
            var slam = (FrontRoomsRelayDisturbanceKind?)FrontRoomsRelayDisturbanceKind.Slam;
            var ok = FrontRoomsCaughtCause.WhyOf(FrontRoomsRelayCallCause.Attention, slam, "glass") == FrontRoomsCaughtWhy.DoorSlammed
                && FrontRoomsCaughtCause.WhyOf(FrontRoomsRelayCallCause.Attention, null, "glass") == FrontRoomsCaughtWhy.Unknown
                && FrontRoomsCaughtCause.WhyOf(FrontRoomsRelayCallCause.Device, slam, "glass") == FrontRoomsCaughtWhy.GlassBroken
                && FrontRoomsCaughtCause.WhyOf(FrontRoomsRelayCallCause.Device, slam, null) == FrontRoomsCaughtWhy.Unknown
                && FrontRoomsCaughtCause.WhyOf(FrontRoomsRelayCallCause.Handoff, null, "station") == FrontRoomsCaughtWhy.StairKeyRemoved
                && FrontRoomsCaughtCause.WhyOf(FrontRoomsRelayCallCause.Handoff, null, null) == FrontRoomsCaughtWhy.Unknown;
            var patrols = new[] { FrontRoomsRelayCallCause.Sweep, FrontRoomsRelayCallCause.Gate, FrontRoomsRelayCallCause.Summon };
            foreach (var cause in patrols)
                ok &= FrontRoomsCaughtCause.WhyOf(cause, null, null) == FrontRoomsCaughtWhy.RoutinePatrol
                    && FrontRoomsCaughtCause.WhyOf(cause, slam, "glass") == FrontRoomsCaughtWhy.RoutinePatrol;
            ok &= FrontRoomsCaughtCause.WhyLine(FrontRoomsCaughtWhy.RoutinePatrol) == "ALARM: ROUTINE PATROL";
            // An appended cause with no line would fail here.
            foreach (FrontRoomsRelayCallCause cause in Enum.GetValues(typeof(FrontRoomsRelayCallCause)))
                ok &= FrontRoomsCaughtCause.WhyOf(cause, slam, "glass") != FrontRoomsCaughtWhy.Unknown;
            return ok;
        });

        Check("every WHY and HOW has its line (ALARM: / LOCATED:) and a unique lower-case machine token; Unknown has no line and the token unknown; the lines through T are the English ones'; NEXT is LEVEL 0 with the middle dot", () =>
        {
            var tokens = new HashSet<string>();
            var token = new Regex("^[a-z_]+$");
            var ok = true;
            foreach (FrontRoomsCaughtWhy why in Enum.GetValues(typeof(FrontRoomsCaughtWhy)))
            {
                var line = FrontRoomsCaughtCause.WhyLine(why);
                var t = FrontRoomsCaughtCause.WhyToken(why);
                ok &= token.IsMatch(t) && FrontRoomsCaughtCause.WhyLineLocal(why) == FrontRoomsLanguage.T(line);
                if (why == FrontRoomsCaughtWhy.Unknown) ok &= line == null && t == "unknown";
                else ok &= line != null && line.StartsWith("ALARM: ", StringComparison.Ordinal) && t != "unknown" && tokens.Add(t);
            }
            tokens.Clear();
            foreach (FrontRoomsCaughtHow how in Enum.GetValues(typeof(FrontRoomsCaughtHow)))
            {
                var line = FrontRoomsCaughtCause.HowLine(how);
                var t = FrontRoomsCaughtCause.HowToken(how);
                ok &= token.IsMatch(t) && FrontRoomsCaughtCause.HowLineLocal(how) == FrontRoomsLanguage.T(line);
                if (how == FrontRoomsCaughtHow.Unknown) ok &= line == null && t == "unknown";
                else ok &= line != null && line.StartsWith("LOCATED: ", StringComparison.Ordinal) && t != "unknown" && tokens.Add(t);
            }
            return ok && FrontRoomsCaughtCause.NextLine == "NEXT: LEVEL 0 \u00B7 NEW BUILDING" && FrontRoomsCaughtCause.NextLine.IndexOf('\u00B7') == 14;
        });

        Check("how: the lock-on by sight is BY SIGHT, by touch BY CONTACT, a thrown leaf DOOR THROWN; the record files each as given", () =>
        {
            var ok = FrontRoomsCaughtCause.HowOfLockOn(false) == FrontRoomsCaughtHow.Sight && FrontRoomsCaughtCause.HowOfLockOn(true) == FrontRoomsCaughtHow.Contact
                && FrontRoomsCaughtCause.HowLine(FrontRoomsCaughtHow.Sight) == "LOCATED: BY SIGHT"
                && FrontRoomsCaughtCause.HowLine(FrontRoomsCaughtHow.Contact) == "LOCATED: BY CONTACT"
                && FrontRoomsCaughtCause.HowLine(FrontRoomsCaughtHow.DoorThrown) == "LOCATED: DOOR THROWN"
                && FrontRoomsCaughtCause.HowLine(FrontRoomsCaughtHow.Unknown) == null;
            var hows = new[] { FrontRoomsCaughtHow.Sight, FrontRoomsCaughtHow.Contact, FrontRoomsCaughtHow.DoorThrown };
            foreach (var how in hows)
            {
                var r = new FrontRoomsCaughtCause();
                r.Catch(how, false);
                ok &= r.Caught && r.How == how && r.HowText == FrontRoomsLanguage.T(FrontRoomsCaughtCause.HowLine(how)) && r.Lines().Length == 1;
            }
            return ok;
        });

        Check("the biggest gain since the meter last rested names an Attention call, not the last: Slam 24 over Sprint 18 though a sprint step made the call; a tie goes to the later; the clamp counts what was added", () =>
        {
            var p = BuildUpPolicy(null);
            var start = p.LoudestSinceRest == null;
            p.Disturb(FrontRoomsRelayDisturbanceKind.Slam, DevicePoint);
            for (var i = 0; i < 5; i++) p.Disturb(FrontRoomsRelayDisturbanceKind.Sprint, DevicePoint);
            var sprintAhead = p.LoudestSinceRest == FrontRoomsRelayDisturbanceKind.Sprint && Near(p.GainSinceRest(FrontRoomsRelayDisturbanceKind.Sprint), 15f);
            p.Disturb(FrontRoomsRelayDisturbanceKind.Slam, DevicePoint);
            var slamAhead = p.LoudestSinceRest == FrontRoomsRelayDisturbanceKind.Slam && Near(p.Attention, 59f) && !p.HasPendingCall;
            p.Disturb(FrontRoomsRelayDisturbanceKind.Sprint, DevicePoint);
            var call = p.PendingCall;
            var named = p.Phase == FrontRoomsRelayDirectorPhase.Pending && call != null && call.Cause == FrontRoomsRelayCallCause.Attention
                && call.Loudest == FrontRoomsRelayDisturbanceKind.Slam && call.DeviceId == null
                && FrontRoomsCaughtCause.WhyOf(call.Cause, call.Loudest, call.DeviceId) == FrontRoomsCaughtWhy.DoorSlammed;

            var tie = BuildUpPolicy(null);
            tie.Disturb(FrontRoomsRelayDisturbanceKind.Barge, DevicePoint);
            tie.Disturb(FrontRoomsRelayDisturbanceKind.Pry, DevicePoint);
            var later = tie.LoudestSinceRest == FrontRoomsRelayDisturbanceKind.Pry;
            tie.Disturb(FrontRoomsRelayDisturbanceKind.Barge, DevicePoint);
            var more = tie.LoudestSinceRest == FrontRoomsRelayDisturbanceKind.Barge;

            var capped = BuildUpPolicy(new FrontRoomsRelayDirectorRules { maxAttention = 25f });
            capped.Disturb(FrontRoomsRelayDisturbanceKind.Slam, DevicePoint);
            capped.Disturb(FrontRoomsRelayDisturbanceKind.Sprint, DevicePoint);
            var clamp = Near(capped.GainSinceRest(FrontRoomsRelayDisturbanceKind.Slam), 5f) && Near(capped.GainSinceRest(FrontRoomsRelayDisturbanceKind.Sprint), 0f)
                && capped.LoudestSinceRest == FrontRoomsRelayDisturbanceKind.Slam;
            return start && sprintAhead && slamAhead && named && later && more && clamp;
        });

        Check("the meter rests when its decay brings it back to rest (what was heard before no longer counts), at an Away and at Disarm; a PENDING drop is no rest", () =>
        {
            var p = BuildUpPolicy(null);
            for (var i = 0; i < 10; i++) p.Disturb(FrontRoomsRelayDisturbanceKind.Sprint, DevicePoint);
            var heard = p.LoudestSinceRest == FrontRoomsRelayDisturbanceKind.Sprint && Near(p.Attention, 50f);
            // 3 s with no gain, then 3 a second: 50 is back at 20 after 13 s; 14 s leaves 16.25.
            TickPolicy(p, 14f);
            var rested = Near(p.Attention, 16.25f) && p.LoudestSinceRest == null && Near(p.GainSinceRest(FrontRoomsRelayDisturbanceKind.Sprint), 0f);
            p.Disturb(FrontRoomsRelayDisturbanceKind.Slam, DevicePoint);
            var fresh = p.LoudestSinceRest == FrontRoomsRelayDisturbanceKind.Slam;

            var d = BuildUpPolicy(null);
            for (var i = 0; i < 4; i++) d.Disturb(FrontRoomsRelayDisturbanceKind.Slam, DevicePoint);
            var pending = d.Phase == FrontRoomsRelayDirectorPhase.Pending && d.PendingCall.Loudest == FrontRoomsRelayDisturbanceKind.Slam;
            // PENDING's 10 s pass with no placement: the call drops, Attention to threshold - 20; the meter has not rested.
            TickPolicy(d, 10.25f);
            var dropped = d.Phase == FrontRoomsRelayDirectorPhase.BuildUp && Near(d.Attention, 40f) && d.LoudestSinceRest == FrontRoomsRelayDisturbanceKind.Slam
                && Near(d.GainSinceRest(FrontRoomsRelayDisturbanceKind.Slam), 48f);
            for (var i = 0; i < 7; i++) d.Disturb(FrontRoomsRelayDisturbanceKind.Sprint, DevicePoint);
            var again = d.Phase == FrontRoomsRelayDirectorPhase.Pending && d.PendingCall.Loudest == FrontRoomsRelayDisturbanceKind.Slam;
            d.ResolvePending(true);
            d.SetOnMap(true);
            d.NotifyAway(FrontRoomsRelayAwayReason.Test);
            var away = d.Phase == FrontRoomsRelayDirectorPhase.Relax && d.LoudestSinceRest == null && Near(d.GainSinceRest(FrontRoomsRelayDisturbanceKind.Slam), 0f);

            var x = BuildUpPolicy(null);
            x.Disturb(FrontRoomsRelayDisturbanceKind.Barge, DevicePoint);
            var barged = x.LoudestSinceRest == FrontRoomsRelayDisturbanceKind.Barge;
            x.Disarm();
            var disarmed = barged && x.LoudestSinceRest == null && Near(x.GainSinceRest(FrontRoomsRelayDisturbanceKind.Barge), 0f);
            return heard && rested && fresh && pending && dropped && again && away && disarmed;
        });

        Check("a device call keeps its id: pending at once, queued on the map and sent at the Away, behind floor 1's held first call, and after a PENDING drop through ReleaseQueued; the placement's call keeps it", () =>
        {
            var p = new FrontRoomsRelayDirectorPolicy();
            p.Arm();
            var direct = p.DeviceTrigger(DevicePoint, "glass") && p.PendingCall.DeviceId == "glass" && p.PendingCall.Cause == FrontRoomsRelayCallCause.Device;
            string placedId = null;
            p.Called += c => placedId = c.DeviceId;
            p.ResolvePending(true, Target, 0);
            var placed = placedId == "glass";
            p.SetOnMap(true);
            var queued = !p.DeviceTrigger(Target, "station") && p.HasQueuedDevice && p.QueuedDeviceId == "station";
            p.NotifyAway(FrontRoomsRelayAwayReason.Test);
            var sent = p.Phase == FrontRoomsRelayDirectorPhase.Pending && p.PendingCall.DeviceId == "station" && p.PendingCall.Queued;

            var held = new FrontRoomsRelayDirectorPolicy();
            held.Arm();
            held.HoldFirstCall(true);
            held.DeviceTrigger(DevicePoint, "station");
            held.HoldFirstCall(false);
            var released = held.Phase == FrontRoomsRelayDirectorPhase.Pending && held.PendingCall.DeviceId == "station" && held.PendingCall.Queued;

            var foiled = FrontRoomsFoil.DeviceId(new GridCoord(2, 2), new GridCoord(2, 3));
            var drop = new FrontRoomsRelayDirectorPolicy();
            drop.Arm();
            drop.DeviceTrigger(DevicePoint, foiled);
            TickPolicy(drop, 11f);
            var requeued = drop.Phase == FrontRoomsRelayDirectorPhase.BuildUp && drop.HasQueuedDevice && drop.QueuedDeviceId == foiled;
            var resent = drop.ReleaseQueued() && drop.PendingCall.DeviceId == foiled && drop.PendingCall.Queued
                && FrontRoomsCaughtCause.WhyOf(drop.PendingCall.Cause, drop.PendingCall.Loudest, drop.PendingCall.DeviceId) == FrontRoomsCaughtWhy.WindowAlarm;
            return direct && placed && queued && sent && released && requeued && resent;
        });

        Check("the director's visit from an Attention call: its placement files the cause and the loudest kind (DOOR SLAMMED though sprint steps made the call); the Away ends it, the raw call with it", () =>
        {
            var h = new FakeHunter();
            var d = new FrontRoomsRelayDirector(h);
            d.Arm(false, false);
            Tick(d, 61f);
            var none = !d.CaughtCause.OnVisit && d.CaughtCause.VisitWhy == FrontRoomsCaughtWhy.Unknown && d.CaughtCause.VisitCause == null;
            for (var i = 0; i < 2; i++) d.Disturb(FrontRoomsRelayDisturbanceKind.Slam, DevicePoint, false);
            for (var i = 0; i < 6; i++) d.Disturb(FrontRoomsRelayDisturbanceKind.Sprint, DevicePoint, false);
            var calling = d.Phase == FrontRoomsRelayDirectorPhase.Pending;
            Tick(d, Dt);
            var c = d.CaughtCause;
            var visit = h.Placements == 1 && c.OnVisit && c.Visits == 1 && c.VisitCause == FrontRoomsRelayCallCause.Attention
                && c.VisitLoudest == FrontRoomsRelayDisturbanceKind.Slam && c.VisitDeviceId == null && c.VisitWhy == FrontRoomsCaughtWhy.DoorSlammed;
            h.SendAway(FrontRoomsRelayAwayReason.Test);
            var ended = !c.OnVisit && c.VisitWhy == FrontRoomsCaughtWhy.Unknown && c.Visits == 1
                && c.VisitCause == null && c.VisitLoudest == null && c.VisitDeviceId == null;
            return none && calling && visit && ended;
        });

        Check("the director: floor 1's held station take keeps its id to the placement (STAIR KEY REMOVED); with nothing queued the gate's call is a ROUTINE PATROL; both through FirstSend", () =>
        {
            var h = new FakeHunter();
            var d = new FrontRoomsRelayDirector(h);
            d.Arm(true);
            Tick(d, 5f);
            d.DeviceTrigger(DevicePoint, "station");
            var waiting = d.FirstCallHeld && d.Policy.QueuedDeviceId == "station" && h.Placements == 0;
            Tick(d, 56f);
            var released = d.ReleaseFirstCall(Target);
            Tick(d, Dt);
            var c = d.CaughtCause;
            var station = released && h.Placements == 1 && d.LastPlacement == FrontRoomsRelayPlacement.FirstSend && h.LastCall.DeviceId == "station"
                && h.LastCall.Queued && c.VisitCause == FrontRoomsRelayCallCause.Device && c.VisitWhy == FrontRoomsCaughtWhy.StairKeyRemoved;

            var g = new FakeHunter();
            var e = new FrontRoomsRelayDirector(g);
            e.Arm(true);
            Tick(e, 61f);
            var gateReleased = e.ReleaseFirstCall(Target);
            Tick(e, Dt);
            var gate = gateReleased && g.Placements == 1 && e.LastPlacement == FrontRoomsRelayPlacement.FirstSend
                && e.CaughtCause.VisitCause == FrontRoomsRelayCallCause.Gate && e.CaughtCause.VisitWhy == FrontRoomsCaughtWhy.RoutinePatrol;
            return waiting && station && gate;
        });

        Check("the director: the dry spell's sweep and a tools Summon are a ROUTINE PATROL; Disarm (the floor left) ends the visit", () =>
        {
            var h = new FakeHunter();
            var d = new FrontRoomsRelayDirector(h);
            d.Arm(false, false);
            var guard = 0;
            while (h.Sweeps == 0 && guard++ < 1600) Tick(d, Dt);
            var sweep = h.Sweeps == 1 && d.CaughtCause.OnVisit && d.CaughtCause.VisitCause == FrontRoomsRelayCallCause.Sweep
                && d.CaughtCause.VisitWhy == FrontRoomsCaughtWhy.RoutinePatrol;
            d.Disarm();
            var disarmed = !d.CaughtCause.OnVisit && d.CaughtCause.VisitWhy == FrontRoomsCaughtWhy.Unknown;

            var s = new FakeHunter();
            var e = new FrontRoomsRelayDirector(s);
            e.Arm(false, false);
            var summoned = e.Summon(Target);
            Tick(e, Dt);
            var summon = summoned && s.Placements == 1 && e.CaughtCause.VisitCause == FrontRoomsRelayCallCause.Summon
                && e.CaughtCause.VisitWhy == FrontRoomsCaughtWhy.RoutinePatrol;
            return sweep && disarmed && summon;
        });

        Check("the director: a walk re-dispatch is the same visit, now for its device (a summon walked to broken glass reads GLASS BROKEN); a handoff (backstage, then a new Arrive placement) begins a new visit with its device", () =>
        {
            var w = new FakeHunter { Kind = FrontRoomsRelayRedispatchKind.Walk };
            var d = OnMapAfterSummon(w);
            var walked = d.DeviceTrigger(DevicePoint, "glass");
            var c = d.CaughtCause;
            var walk = walked && w.Redirects == 1 && d.Redispatches == 1 && d.LastCall.Cause == FrontRoomsRelayCallCause.Device && d.LastCall.DeviceId == "glass"
                && c.Visits == 1 && c.OnVisit && c.VisitCause == FrontRoomsRelayCallCause.Device && c.VisitDeviceId == "glass"
                && c.VisitLoudest == null && c.VisitWhy == FrontRoomsCaughtWhy.GlassBroken;
            c.Catch(FrontRoomsCaughtHow.Sight, true);
            walk = walk && c.Why == FrontRoomsCaughtWhy.GlassBroken && c.EventDetail == "why=glass_broken how=sight";
            // No visit filed: a redirect names nothing (never a cause for a visit that was not filed).
            var none = new FrontRoomsCaughtCause();
            none.Redirect(d.LastCall);
            walk = walk && !none.OnVisit && none.VisitCause == null && none.VisitDeviceId == null;

            var o = new FakeHunter { Kind = FrontRoomsRelayRedispatchKind.Handoff };
            var e = OnMapAfterSummon(o);
            var handed = e.DeviceTrigger(DevicePoint, "glass");
            var k = e.CaughtCause;
            var handoff = handed && o.Handoffs == 1 && o.LastCall.DeviceId == "glass" && e.Handoffs == 1 && k.Visits == 2
                && k.VisitCause == FrontRoomsRelayCallCause.Handoff && k.VisitDeviceId == "glass" && k.VisitWhy == FrontRoomsCaughtWhy.GlassBroken;
            k.Catch(FrontRoomsCaughtHow.Contact, true);
            var caught = k.Why == FrontRoomsCaughtWhy.GlassBroken && k.EventDetail == "why=glass_broken how=contact";
            return walk && handoff && caught;
        });

        Check("unknown gives no line: no catch yet, no visit filed (v1, tools: no raw cause either, never an Attention call that did not happen), an unknown device, an Attention call with nothing heard, a retry into the same maze; the known lines keep their order (why, how, next)", () =>
        {
            var r = new FrontRoomsCaughtCause();
            var before = !r.Caught && r.WhyText == null && r.HowText == null && r.NextText == null && r.Lines().Length == 0
                && r.EventDetail == "why=unknown how=unknown";
            r.Catch(FrontRoomsCaughtHow.Unknown, false);
            var blank = r.Caught && r.WhyText == null && r.HowText == null && r.NextText == null && r.Lines().Length == 0
                && r.EventDetail == "why=unknown how=unknown";

            var v1 = new FrontRoomsCaughtCause();
            v1.Catch(FrontRoomsCaughtHow.Sight, true);
            var v1Lines = v1.Lines();
            var noWhy = v1.WhyText == null && v1Lines.Length == 2 && v1Lines[0] == FrontRoomsLanguage.T("LOCATED: BY SIGHT")
                && v1Lines[1] == FrontRoomsLanguage.T(FrontRoomsCaughtCause.NextLine)
                && v1.Why == FrontRoomsCaughtWhy.Unknown && !v1.OnVisit && v1.Visits == 0
                && v1.VisitCause == null && v1.VisitLoudest == null && v1.VisitDeviceId == null && v1.EventDetail == "why=unknown how=sight";

            var lamp = new FrontRoomsCaughtCause();
            lamp.BeginVisit(new FrontRoomsRelayCall(DevicePoint, 0, FrontRoomsRelayCallCause.Device, true, false, 20f, null, "lamp"));
            lamp.Catch(FrontRoomsCaughtHow.Sight, false);
            var unknownDevice = lamp.OnVisit && lamp.Why == FrontRoomsCaughtWhy.Unknown && lamp.WhyText == null && lamp.NextText == null && lamp.Lines().Length == 1;

            var quiet = new FrontRoomsCaughtCause();
            quiet.BeginVisit(new FrontRoomsRelayCall(DevicePoint, 0, FrontRoomsRelayCallCause.Attention, false, false, 60f));
            quiet.Catch(FrontRoomsCaughtHow.Contact, true);
            var nothingHeard = quiet.Why == FrontRoomsCaughtWhy.Unknown && quiet.Lines().Length == 2;

            var all = new FrontRoomsCaughtCause();
            all.BeginVisit(new FrontRoomsRelayCall(DevicePoint, 1, FrontRoomsRelayCallCause.Attention, false, false, 61f, FrontRoomsRelayDisturbanceKind.Sprint, null));
            all.Catch(FrontRoomsCaughtHow.Contact, true);
            var lines = all.Lines();
            var ordered = lines.Length == 3 && lines[0] == FrontRoomsLanguage.T("ALARM: RUNNING HEARD") && lines[1] == FrontRoomsLanguage.T("LOCATED: BY CONTACT")
                && lines[2] == FrontRoomsLanguage.T(FrontRoomsCaughtCause.NextLine) && all.WhyText == lines[0] && all.HowText == lines[1] && all.NextText == lines[2];
            return before && blank && noWhy && unknownDevice && nothingHeard && ordered;
        });

        Check("the catch freezes the record (once a run): a later visit, an Away or a second catch changes nothing", () =>
        {
            var r = new FrontRoomsCaughtCause();
            r.BeginVisit(new FrontRoomsRelayCall(DevicePoint, 0, FrontRoomsRelayCallCause.Device, true, false, 20f, null, "glass"));
            r.Catch(FrontRoomsCaughtHow.Sight, true);
            r.BeginVisit(new FrontRoomsRelayCall(Target, 0, FrontRoomsRelayCallCause.Sweep, false, false, 20f));
            r.EndVisit();
            r.Catch(FrontRoomsCaughtHow.DoorThrown, false);
            return r.Why == FrontRoomsCaughtWhy.GlassBroken && r.How == FrontRoomsCaughtHow.Sight && r.NextNewBuilding && r.Visits == 1 && r.OnVisit
                && r.VisitCause == FrontRoomsRelayCallCause.Device && r.VisitDeviceId == "glass";
        });

        Check("the events detail: why=TOKEN how=TOKEN, machine tokens never the words (no quote, comma or capital), one for each WHY and HOW", () =>
        {
            var row = new Regex("^why=[a-z_]+ how=[a-z_]+$");
            var ok = true;
            foreach (FrontRoomsCaughtWhy why in Enum.GetValues(typeof(FrontRoomsCaughtWhy)))
                foreach (FrontRoomsCaughtHow how in Enum.GetValues(typeof(FrontRoomsCaughtHow)))
                    ok &= row.IsMatch("why=" + FrontRoomsCaughtCause.WhyToken(why) + " how=" + FrontRoomsCaughtCause.HowToken(how));
            var slam = new FrontRoomsCaughtCause();
            slam.BeginVisit(new FrontRoomsRelayCall(DevicePoint, 1, FrontRoomsRelayCallCause.Attention, false, false, 64f, FrontRoomsRelayDisturbanceKind.Slam, null));
            slam.Catch(FrontRoomsCaughtHow.Sight, true);
            var patrol = new FrontRoomsCaughtCause();
            patrol.BeginVisit(new FrontRoomsRelayCall(Target, 0, FrontRoomsRelayCallCause.Sweep, false, false, 20f));
            patrol.Catch(FrontRoomsCaughtHow.DoorThrown, false);
            var key = new FrontRoomsCaughtCause();
            key.BeginVisit(new FrontRoomsRelayCall(DevicePoint, 0, FrontRoomsRelayCallCause.Device, true, true, 20f, null, "station"));
            key.Catch(FrontRoomsCaughtHow.Contact, true);
            return ok && slam.EventDetail == "why=door_slammed how=sight" && patrol.EventDetail == "why=routine_patrol how=door_thrown"
                && key.EventDetail == "why=stair_key_removed how=contact" && row.IsMatch(slam.EventDetail);
        });

        Check("the game's side, on a game that never woke: NEXT only when a retry draws a new maze (Map Seed unset, no fixed autopilot seed); the catch filed once (the visit's why; no hunter, no how); the outcome row, then the caught row, none for an unfiled catch or no record", () =>
        {
            var flags = System.Reflection.BindingFlags.NonPublic | System.Reflection.BindingFlags.Instance;
            var type = typeof(FrontRooms3DGame);
            var sessionField = type.GetField("eventsSession", System.Reflection.BindingFlags.NonPublic | System.Reflection.BindingFlags.Static);
            var session = (int)sessionField.GetValue(null);
            // Inactive before its component: no Awake, so no run, no card, no sound, and no OnDestroy (no save) when it goes.
            var root = new GameObject("CAUGHT CAUSE TEST / game") { hideFlags = HideFlags.HideAndDontSave };
            root.SetActive(false);
            var profile = ScriptableObject.CreateInstance<FrontRoomsLevelProfile>();
            profile.hideFlags = HideFlags.HideAndDontSave;
            List<string> events = null;
            try
            {
                var game = root.AddComponent<FrontRooms3DGame>();
                Action<string, object> set = (name, value) => type.GetField(name, flags).SetValue(game, value);
                Func<string, object> call = name => type.GetMethod(name, flags).Invoke(game, null);
                // The rows' session number is set here, so Event never reads or writes PlayerPrefs (put back below).
                if (session <= 0) sessionField.SetValue(null, 1);
                events = (List<string>)type.GetField("events", flags).GetValue(game);
                set("levelProfile", profile);

                profile.runSeed = 0;
                var drawn = (bool)call("RetryIsNewBuilding");
                profile.runSeed = 20261211;
                var replayed = !(bool)call("RetryIsNewBuilding");
                profile.runSeed = 0;
                set("autopilot", true);
                set("autopilotSeed", 7);
                var autoFixed = !(bool)call("RetryIsNewBuilding");
                set("autopilotSeed", 0);
                var autoDrawn = (bool)call("RetryIsNewBuilding");
                set("autopilot", false);

                // No record (no map run): nothing to file, the outcome row alone.
                events.Clear();
                call("FileCaughtCause");
                call("EventCatch");
                var bare = events.Count == 1 && Column(events[0], 1) == "outcome" && Column(events[0], 2) == "\"caught\"";

                // A visit filed but not the catch: still no caught row.
                var record = new FrontRoomsCaughtCause();
                record.BeginVisit(new FrontRoomsRelayCall(DevicePoint, 0, FrontRoomsRelayCallCause.Device, true, false, 20f, null, "glass"));
                set("caughtCause", record);
                events.Clear();
                call("EventCatch");
                var unfiled = events.Count == 1 && Column(events[0], 1) == "outcome";

                // Filed: the visit's why, no hunter so no how, NEXT (Map Seed unset); then the outcome row and the caught row.
                events.Clear();
                call("FileCaughtCause");
                var filed = record.Caught && record.Why == FrontRoomsCaughtWhy.GlassBroken && record.How == FrontRoomsCaughtHow.Unknown
                    && record.NextNewBuilding && record.Lines().Length == 2;
                call("EventCatch");
                var rows = events.Count == 2 && Column(events[0], 1) == "outcome" && Column(events[1], 1) == "caught"
                    && Column(events[1], 2) == "\"why=glass_broken how=unknown\"";

                // Once: a second filing, now with Map Seed set, changes nothing.
                profile.runSeed = 5;
                call("FileCaughtCause");
                var once = record.NextNewBuilding && record.Why == FrontRoomsCaughtWhy.GlassBroken && record.How == FrontRoomsCaughtHow.Unknown;

                // With Map Seed set a new record's catch has no NEXT line: the sweep's ROUTINE PATROL alone.
                var same = new FrontRoomsCaughtCause();
                same.BeginVisit(new FrontRoomsRelayCall(Target, 0, FrontRoomsRelayCallCause.Sweep, false, false, 20f));
                set("caughtCause", same);
                call("FileCaughtCause");
                var noNext = same.Caught && !same.NextNewBuilding && same.NextText == null && same.Lines().Length == 1
                    && same.WhyText == FrontRoomsLanguage.T("ALARM: ROUTINE PATROL");
                return drawn && replayed && autoFixed && autoDrawn && bare && unfiled && filed && rows && once && noNext;
            }
            finally
            {
                // Nothing is left to save, whatever becomes of the object.
                if (events != null) events.Clear();
                UnityEngine.Object.DestroyImmediate(root);
                UnityEngine.Object.DestroyImmediate(profile);
                sessionField.SetValue(null, session);
            }
        });

        Debug.Log("[CaughtCauseTests] PASS: " + checks + " checks");
    }

    // One column of an events CSV row: time, kind, "detail" (quoted), relay_m, floor, session (no detail here holds a comma).
    static string Column(string row, int i)
    {
        var parts = row.Split(',');
        return i < parts.Length ? parts[i] : null;
    }

    // A policy at T1 just into BUILD-UP: armed, the 60 s RELAX ticked out (Attention 20, nothing heard).
    static FrontRoomsRelayDirectorPolicy BuildUpPolicy(FrontRoomsRelayDirectorRules rules)
    {
        var p = new FrontRoomsRelayDirectorPolicy(rules);
        p.Arm();
        TickPolicy(p, 60f);
        if (p.Phase != FrontRoomsRelayDirectorPhase.BuildUp) throw new Exception("the policy is not in BUILD-UP after RELAX (" + p.Phase + ")");
        return p;
    }

    // A director with a Summon placed and the Relay on the map (Listen), the encounter begun.
    static FrontRoomsRelayDirector OnMapAfterSummon(FakeHunter h)
    {
        var d = new FrontRoomsRelayDirector(h);
        d.Arm(false, false);
        d.Summon(Target);
        Tick(d, Dt);
        if (h.Placements != 1) throw new Exception("the Summon was not placed (" + d.Phase + ")");
        h.State = HunterState.Listen;
        Tick(d, Dt);
        return d;
    }

    static void TickPolicy(FrontRoomsRelayDirectorPolicy p, float seconds)
    {
        var n = Mathf.RoundToInt(seconds / Dt);
        for (var i = 0; i < n; i++) p.Tick(Dt);
    }

    static void Tick(FrontRoomsRelayDirector d, float seconds)
    {
        var n = Mathf.RoundToInt(seconds / Dt);
        for (var i = 0; i < n; i++) d.Tick(Dt, 1, false, Feet, Eye, Forward);
    }

    static bool Near(float a, float b) => Mathf.Abs(a - b) < .001f;

    static void Check(string name, Func<bool> test)
    {
        checks++;
        bool ok;
        try { ok = test(); }
        catch (Exception e) { throw new Exception("[CaughtCauseTests] FAIL: " + name + " (" + e.GetType().Name + ": " + e.Message + ")\n" + e.StackTrace); }
        if (!ok) throw new Exception("[CaughtCauseTests] FAIL: " + name);
        Debug.Log("[CaughtCauseTests] ok: " + name);
    }
}
