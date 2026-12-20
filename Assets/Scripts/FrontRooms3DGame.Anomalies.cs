using System.Collections.Generic;
using System.Globalization;
using FrontRooms.Map;
using UnityEngine;

/// <summary>
/// The anomalies and the last guard's memos, the game's half (Red 2026-12-17 in 总控's chat, quoting each proposal, then 「就这么改」:
/// "加异常和小事件…每一种的含义要固定" and "加一条故事线。你手里的手机原本属于最后一个保安。终端里的备忘录可以讲他一路往下走的经过，
/// 顺便给一些提示。这样迷路时去探索也有回报。"; MAP_GENERATION.md "Anomalies: one sign, one meaning" and "The last guard's memos").
/// One meaning each (FrontRoomsAnomalies; looks 游戏视觉's, 屏幕干扰 session):
/// - The last guard's memos: B1..B6 (floors 2-7) each hold one, on the floor's first office terminal placed
///   (FrontRoomsMapWorld.OfficeGuardSetNow, asked at placement so a floor change never hands on a stale set; content
///   terminal_30..35.json, his descent in his words with a hint from the floor's own plan: the tokens {GUARD_HINT} and {GUARD_RUN},
///   GuardToken). Read on the terminal, it files into the phone as every memo does (I7: memo:terminal_3n:0, its note the hint), so
///   exploring is paid in words. Deeper floors have none: his trail ends.
/// - (b) Warm coffee, "the last guard was here moments ago; his memo is here": floor 1's reception counter cup (his note is on the
///   reception's terminal), and a cup set on each B1..B6 guard terminal's desk, both with 游戏视觉's FrontRoomsCoffeeSteam.
/// - (a) The ringing phone, "it is coming to that phone": from B1, at most one a floor (RingerChance, one roll a floor at its first
///   terminal placed that is not the guard's): a desk phone (游戏视觉's FrontRoomsDeskPhoneRing) on that terminal's desk, which rings
///   the first time the player is RingerNearMetres-RingerFarMetres from it and, until the sound line plays its ring
///   (FrontRoomsAnomalies.RingHeard), only with it in view; RingerBursts rings at most, stopping early when the Relay comes within
///   RingerAnsweredMetres. Its first ring is a device call there (DeviceTrigger "phone:floor:zone"; the caught card's PHONE RANG):
///   the Relay comes to the phone, never to the player. Never on floor 1 (A40: floor 1 has only the set piece's phone, which calls
///   nothing).
/// - (c) A CRT that shows you from behind, "you have been here before" (总控 2026-12-17: a loop marker): an office terminal's CRT in a
///   room the player walked through (within LoopVisitMetres), left (past LoopLeftMetres) and comes back to (within LoopBackMetres,
///   the screen in view) while the lost watch says they are lost (FrontRoomsLostWatch.Stage at least LoopLostStage): 游戏视觉's
///   FrontRoomsBackFeed shows the player from behind for LoopBackSeconds, once a floor.
/// Logs: ANOMALY lines; events rows "anomaly". Nothing here plays a sound (the events are the sound line's) or reads the Relay
/// for the player (the ringer's stop reads the hunter's distance to the phone only).
/// </summary>
public sealed partial class FrontRooms3DGame
{
    /// <summary>The ringing phone: the chance a floor (B1 and deeper) has one, the ring's reach, its rings, its stop.</summary>
    public const float RingerChance = .6f, RingerNearMetres = 9f, RingerFarMetres = 24f, RingerAnsweredMetres = 2.2f;
    public const int RingerBursts = 3;
    /// <summary>The loop marker: a visit, leaving it, coming back; how long the screen shows the player; the lost watch's stage.</summary>
    public const float LoopVisitMetres = 6f, LoopLeftMetres = 15f, LoopBackMetres = 5f, LoopBackSeconds = 3f, LoopBackDegrees = 40f;
    public const int LoopLostStage = 1;
    // Places on a terminal desk (FrontRoomsMapWorld.OfficeDeskTopLocal): the phone at its left end, the cup left of the keyboard.
    const float RingerDeskX = -.52f, RingerDeskBack = .32f, RingerDeskYaw = 12f, CoffeeDeskX = -.22f, CoffeeDeskBack = .22f;

    int anomalyFloor = -1;
    FrontRoomsDeskPhoneRing ringer;
    GridCoord ringerZone;
    bool ringerChosen, ringerRung, ringerDone, coffeeSet, loopShown;
    float ringerAt = -1f, coffeeLookAt, loopAt = -1f;
    int ringerRolls;
    string ringerId = "";
    FrontRoomsBackFeed loopFeed;
    // The loop marker's rooms on this floor, by terminal zone: 1 walked through, 2 left after that.
    readonly Dictionary<GridCoord, int> loopVisits = new Dictionary<GridCoord, int>();

    /// <summary>The guard's memo set for a floor: terminal_30 on B1 (floor 2) .. terminal_35 on B6 (floor 7); -1 elsewhere.</summary>
    public static int GuardSetFor(int floor) =>
        floor >= 2 && floor - 2 < FrontRoomsMapWorld.GuardSetCount ? FrontRoomsMapWorld.GuardSetFirst + floor - 2 : -1;

    // ---------- The run's start (OfficeTerminalsRunBegin) and each floor ----------

    void AnomaliesRunBegin()
    {
        anomalyFloor = -1;
        AnomaliesFloorBegin();
        FrontRoomsTerminalContent.TokenSource = GuardToken;
        if (map != null) map.OfficeGuardSetNow = () => GuardSetFor(floor);
    }

    void AnomaliesFloorBegin()
    {
        if (ringer != null) ringer.Ring(false);
        ringer = null;
        if (loopFeed != null && FrontRoomsBackFeed.Current == loopFeed) FrontRoomsBackFeed.End();
        loopFeed = null;
        ringerChosen = ringerRung = ringerDone = coffeeSet = loopShown = false;
        ringerAt = loopAt = -1f;
        coffeeLookAt = 0f;
        ringerRolls = 0;
        loopVisits.Clear();
    }

    // Each frame of a map run, before the terminals' deal (UpdateOfficeTerminals).
    void UpdateAnomalies()
    {
        if (map == null || playerRoot == null) return;
        if (anomalyFloor != floor)
        {
            AnomaliesFloorBegin();
            anomalyFloor = floor;
        }
        if (phase != Phase.Playing && phase != Phase.Inspect) return;
        if (floor == 1) UpdateReceptionCoffee();
        if (floor < 2) return;
        UpdateRinger();
        UpdateLoopBack();
    }

    // ---------- (b) warm coffee ----------

    // Floor 1: the reception counter's cup (the station module's Kit_CoffeeCup, placed a few props a frame) is warm.
    void UpdateReceptionCoffee()
    {
        if (coffeeSet || !map.HasStation || elapsed < coffeeLookAt) return;
        coffeeLookAt = elapsed + .5f;
        var set = map.GetComponentInChildren<FrontRoomsStationSet>(false);
        if (set == null) return;
        Transform cup = null;
        foreach (var t in set.GetComponentsInChildren<Transform>(false))
            if (t.name == "Kit_CoffeeCup") { cup = t; break; }
        if (cup == null) return;
        coffeeSet = true;
        if (FrontRoomsCoffeeSteam.Attach(cup.gameObject, 1f) != null) FrontRoomsAnomalies.CountWarmed();
        Log("ANOMALY · LEVEL 0 (floor 1) · the reception's coffee is warm: the last guard was here moments ago (his note is on the reception's terminal)");
        Event("anomaly", "coffee warm (reception)");
    }

    // ---------- Terminals placed: the guard's cup, the floor's ringing phone ----------

    // A terminal built on this floor (the map's OfficeTerminalPlaced, also for every rebuild of it).
    void AnomalyTerminalPlaced(FrontRoomsMapWorld.OfficeTerminal t)
    {
        if (t == null || t.root == null || floor < 2 || map == null || map.Cache == null) return;
        if (anomalyFloor != floor)
        {
            AnomaliesFloorBegin();
            anomalyFloor = floor;
        }
        if (FrontRoomsMapWorld.IsGuardSet(t.set))
        {
            // (b) The guard's memo terminal: his cup on its desk, still warm.
            var at = FrontRoomsMapWorld.OfficeDeskTopLocal(CoffeeDeskX, CoffeeDeskBack);
            var cup = FrontRoomsKitLibrary.Spawn("Kit_CoffeeCup", t.root.transform, at, 25f, null, false, "Kit_CoffeeCup", false);
            var warm = cup != null && FrontRoomsCoffeeSteam.Attach(cup, 1f) != null;
            if (warm) FrontRoomsAnomalies.CountWarmed();
            Log("ANOMALY · " + FloorLabel(floor) + " (floor " + floor + ") · the last guard's memo (set " + t.set + ") is on the terminal of zone " + t.zone
                + " (reader's cell " + t.cell + "), his coffee " + (warm ? "warm" : "set") + " on its desk");
            Event("anomaly", "guard memo and coffee on terminal " + t.zone);
            return;
        }
        if (!ringerChosen)
        {
            // (a) One roll a floor (its seed), at the floor's first terminal placed that is not the guard's; that terminal is the one.
            if (ringerRolls > 0) return;
            ringerRolls++;
            var roll = MapHash.Unit(MapHash.Hash(t.seed, floor, 0, 5113));
            if (roll >= RingerChance)
            {
                Log("ANOMALY · " + FloorLabel(floor) + " (floor " + floor + ") · no ringing phone on this floor (roll " + roll.ToString("0.00", CultureInfo.InvariantCulture) + ")");
                return;
            }
            ringerChosen = true;
            ringerZone = t.zone;
            Log("ANOMALY · " + FloorLabel(floor) + " (floor " + floor + ") · the ringing phone stands on the terminal desk of zone " + t.zone + " (reader's cell " + t.cell + ")");
        }
        // The phone stands on that desk at every build of it (a rung phone too, silent).
        if (t.zone != ringerZone) return;
        var local = FrontRoomsMapWorld.OfficeDeskTopLocal(RingerDeskX, RingerDeskBack);
        var phone = FrontRoomsKitLibrary.Spawn("Kit_DeskPhone", t.root.transform, local, RingerDeskYaw, null, false, "Kit_DeskPhone", false);
        if (ringer != null) ringer.Ring(false);
        ringer = phone != null ? FrontRoomsDeskPhoneRing.Attach(phone) : null;
        ringerId = FrontRoomsCaughtCause.PhoneDeviceTag + ":" + floor.ToString(CultureInfo.InvariantCulture) + ":" + t.zone.x.ToString(CultureInfo.InvariantCulture) + ","
            + t.zone.y.ToString(CultureInfo.InvariantCulture);
    }

    // ---------- (a) the ringing phone ----------

    void UpdateRinger()
    {
        if (ringer == null || ringerDone) return;
        var at = ringer.transform.position;
        var feet = playerRoot.position;
        var metres = Vector2.Distance(new Vector2(at.x, at.z), new Vector2(feet.x, feet.z));
        if (!ringerRung)
        {
            if (metres < RingerNearMetres || metres > RingerFarMetres) return;
            // Until the sound line plays the ring (FrontRoomsAnomalies.RingHeard), it rings only where it is seen ringing: in the
            // frustum with a clear line, so its sign is never missed while its call goes out (the line key and the rattle).
            if (!FrontRoomsAnomalies.RingHeard && !RingerSeen(at)) return;
            ringerRung = true;
            ringerAt = elapsed;
            ringer.Ring(true);
            FrontRoomsAnomalies.CountRung();
            var called = false;
#if FRONTROOMS_RELAY_V2
            if (director != null && director.Armed) called = director.DeviceTrigger(at, ringerId);
#endif
            Log("ANOMALY · " + FloorLabel(floor) + " (floor " + floor + ") · a phone rings in an empty office of zone " + ringerZone + ", the player "
                + metres.ToString("0.0", CultureInfo.InvariantCulture) + " m off: a device call (" + ringerId + ", " + (called ? "it comes" : "queued or held") + ")");
            Event("anomaly", "phone rings " + metres.ToString("0.0", CultureInfo.InvariantCulture) + " m");
            return;
        }
        var answered = relay != null && relay.Released && Vector2.Distance(new Vector2(relay.Position.x, relay.Position.z), new Vector2(at.x, at.z)) <= RingerAnsweredMetres;
        // The rule card (交互设计's codex): the player sees it reach the ringing phone.
        if (answered && relay.PlayerSeesRelay && FrontRoomsCodex.Learn(FrontRoomsRule.GoesToRingingPhone)) Log("ANOMALY · codex: it goes to a ringing phone (learnt)");
        // Three rings at most: it stops in the silence after the last (never a fourth burst's first frame), or at once when answered.
        if (!answered && ringer.Ringing && (ringer.Bursts < RingerBursts || ringer.Bursting)) return;
        ringer.Ring(false);
        ringerDone = true;
        Log("ANOMALY · the phone stops " + (answered ? "as the Relay reaches it" : "after " + RingerBursts + " rings") + ", " + (elapsed - ringerAt).ToString("0.0", CultureInfo.InvariantCulture) + " s after its first");
        Event("anomaly", answered ? "phone answered" : "phone stops");
    }

    bool RingerSeen(Vector3 at)
    {
        if (cam == null || !FrontRoomsAnomalies.InFrustum(cam, at)) return false;
        var eye = cam.transform.position;
        var target = at + Vector3.up * .08f;
        var to = target - eye;
        var d = to.magnitude;
        if (d < .1f) return true;
        // Clear to a hand short of the phone (the desk and the phone's own colliders aside).
        return !Physics.Raycast(eye, to / d, d - .25f, ~0, QueryTriggerInteraction.Ignore);
    }

    // ---------- (c) the CRT shows you from behind: you have been here before ----------

    void UpdateLoopBack()
    {
        // The picture's end: LoopBackSeconds after it began, if the feed is still ours.
        if (loopFeed != null && elapsed - loopAt >= LoopBackSeconds)
        {
            if (FrontRoomsBackFeed.Current == loopFeed) FrontRoomsBackFeed.End();
            loopFeed = null;
        }
        if (loopShown || cam == null) return;
        var feet = playerRoot.position;
        var watch = FrontRoomsLostWatch.Current;
        var lost = watch != null && watch.Stage >= LoopLostStage;
        var terminals = map.OfficeTerminalsNow;
        for (var i = 0; i < terminals.Count; i++)
        {
            var t = terminals[i];
            if (t == null || t.screen == null) continue;
            var screen = t.screen.transform.position;
            var flat = Vector2.Distance(new Vector2(screen.x, screen.z), new Vector2(feet.x, feet.z));
            loopVisits.TryGetValue(t.zone, out var state);
            if (state == 0)
            {
                if (flat <= LoopVisitMetres) loopVisits[t.zone] = 1;
                continue;
            }
            if (state == 1)
            {
                if (flat >= LoopLeftMetres) loopVisits[t.zone] = 2;
                continue;
            }
            if (!lost || flat > LoopBackMetres) continue;
            var to = screen - cam.transform.position;
            if (Vector3.Angle(cam.transform.forward, to) > LoopBackDegrees || !FrontRoomsDeskStill.InView(cam, new Bounds(screen, Vector3.one * .4f))) continue;
            loopShown = true;
            loopAt = elapsed;
            loopFeed = FrontRoomsBackFeed.Begin(t.screen.gameObject, BackFeedPose.Follow());
            FrontRoomsAnomalies.CountBack();
            Log("ANOMALY · " + FloorLabel(floor) + " (floor " + floor + ") · back at the terminal of zone " + t.zone + " while lost (stage " + watch.Stage + ", "
                + watch.LostMetres.ToString("0", CultureInfo.InvariantCulture) + " lost metres): it shows the player from behind for "
                + LoopBackSeconds.ToString("0", CultureInfo.InvariantCulture) + " s" + (loopFeed == null ? " (no feed on this platform)" : ""));
            Event("anomaly", "crt back (been here before)");
            return;
        }
    }

    // ---------- The memos' tokens ----------

    /// <summary>
    /// FrontRoomsTerminalContent's hook for the guard's tokens, in the set's language (FrontRoomsLanguage rows, AI drafts marked
    /// UNSIGNED until 叙事设计 signs them; the English signed 12-17, TR16): {GUARD_HINT} the EXIT's side from the floor's TV (the floor station's beacon) as the
    /// floor's plan has it, or the floor with no key; {GUARD_RUN} a Run! warning where Run! rooms may come, else empty; {LINE_214} the
    /// hall desk's line (SetPiece.cs); {LOBBY_DOOR} Unlock lobby door's STATE (stage 2, FrontRooms3DGame.Reception.cs: Unlocked. once E1 is
    /// unlocked, else Locked. Take the stair key first.). Null for any other token (left as written).
    /// </summary>
    string GuardToken(string token, string language)
    {
        if (token == "GUARD_HINT") return GuardWords(GuardHint(), language);
        // TR14's option: the reception terminal's Call hall desk (set 21's 6th item) says whether the line rings (SetPiece.cs).
        if (token == "LINE_214") return GuardWords(SetPieceLineWord, language);
        // The first room's stage 2 (关卡设计, with 一楼遭遇's OK 12-19): the reception terminal's Unlock lobby door says whether E1 is unlocked.
        if (token == "LOBBY_DOOR") return GuardWords(ReceptionLobbyDoorWord, language);
        if (token == "GUARD_RUN") return map != null && map.RunRoomsOn ? GuardWords("Some halls down here have an alarm. If one goes off around you, run for the far door and do not stop.", language) : "";
        return null;
    }

    // A line in the set's language: the English key on an English set (a CJK terminal shows English until its face lands), else the
    // player's row (the set is in the player's language then).
    static string GuardWords(string english, string language) =>
        string.IsNullOrEmpty(language) || language == FrontRoomsWorldText.English ? english : FrontRoomsLanguage.T(english);

    string GuardHint()
    {
        // TW13 (教程设计's plan; Red 12-19 19:27 in the zone-look chat: in the gray the wall arrows point at it, A112): every
        // "follow the arrows" adds "but never in the gray". From the floor where forged turn sets begin (FrontRoomsWayCueDriver,
        // ForgedSets and ForgedFromFloor: B2; Red 12-17, the untrustworthy arrows are hollow) it names the solid arrows. Words
        // signed by 叙事设计 12-19 in ten languages.
        var solid = FrontRoomsWayCueDriver.ForgedSets && floor >= FrontRoomsWayCueDriver.ForgedFromFloor;
        if (map == null || !map.HasStation || !map.StationLayout.floorStation)
            return solid ? "There is no key on this floor. The EXIT is unlocked: follow the solid arrows, but never in the gray."
                : "There is no key on this floor. The EXIT is unlocked: follow the arrows, but never in the gray.";
        var l = map.StationLayout;
        var arrival = startDoorCell;
        var tv = new GridCoord(l.station.x + l.station.w / 2, l.station.y + l.station.h / 2);
        var x = map.ExitCell;
        var toTv = new Vector2(tv.x - arrival.x, tv.y - arrival.y);
        var toExit = new Vector2(x.x - tv.x, x.y - tv.y);
        if (toTv.sqrMagnitude < .01f || toExit.sqrMagnitude < .01f)
            return solid ? "The stair key hangs in the cabinet by the TV. Take it, then follow the solid arrows to the EXIT, but never in the gray."
                : "The stair key hangs in the cabinet by the TV. Take it, then follow the arrows to the EXIT, but never in the gray.";
        var angle = Vector2.Angle(toTv, toExit);
        if (angle < 60f) return "The stair key hangs in the cabinet by the TV. The EXIT is further on, the same way.";
        if (angle > 120f) return "The stair key hangs in the cabinet by the TV. Then turn back: the EXIT is back toward the stair you came down.";
        return "The stair key hangs in the cabinet by the TV. The EXIT is off to one side of it.";
    }
}
