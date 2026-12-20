using System;
using System.Globalization;
using FrontRooms.Map;

/// <summary>TR5: why it came, as the caught card's alarm log says it. Append only (the tokens and the lines are per name).</summary>
public enum FrontRoomsCaughtWhy
{
    /// <summary>Not known for this run (no visit filed: v1, tools that place the Relay themselves; an unknown device id; an Attention call with nothing heard since the meter rested): the line is left out.</summary>
    Unknown,
    /// <summary>No call sent it: the dry spell's quiet-player sweep (Sweep), floor 1's onboarding send (Gate: "it comes anyway"), a tools Summon.</summary>
    RoutinePatrol,
    /// <summary>Attention, Sprint the loudest.</summary>
    RunningHeard,
    /// <summary>Attention, Slam the loudest.</summary>
    DoorSlammed,
    /// <summary>Attention, Barge the loudest.</summary>
    DoorForced,
    /// <summary>A device: a broken window ("glass").</summary>
    GlassBroken,
    /// <summary>A device: the floor key taken at the security station ("station").</summary>
    StairKeyRemoved,
    /// <summary>Attention, PhoneBeep the loudest (the phone's low-battery beep).</summary>
    LowBatteryTone,
    /// <summary>Attention, PhoneDock the loudest (the charger clicked into an outlet).</summary>
    ChargerHeard,
    /// <summary>Attention, EaseDoor the loudest (placeholder line, not named by the row).</summary>
    DoorOpened,
    /// <summary>Attention, Unlock the loudest (placeholder).</summary>
    DoorUnlocked,
    /// <summary>Attention, Rattle the loudest: a locked door's handle tried (placeholder).</summary>
    LockedDoorTried,
    /// <summary>Attention, Pry the loudest: a sash pried (placeholder).</summary>
    WindowPried,
    /// <summary>Attention, Other the loudest (placeholder; Other adds 0 today, so it never names a call).</summary>
    NoiseHeard,
    /// <summary>Attention, Walk the loudest (placeholder; Walk adds 0 at every tier, so it never names a call).</summary>
    FootstepsHeard,
    /// <summary>A device: a Run! room's alarm (FrontRoomsRunRooms.Tag; placeholder).</summary>
    RoomAlarm,
    /// <summary>A device: an alarm push-bar door opened ("alarmdoor:..."; placeholder).</summary>
    DoorAlarm,
    /// <summary>A device: a foiled window, its pane broken or its sash pried ("foil:..."; the id does not say which; placeholder).</summary>
    WindowAlarm,
    /// <summary>A device: a desk phone rang in an empty office ("phone:..."; 关卡设计's anomaly A, 2026-12-17; placeholder words).</summary>
    PhoneRang
}

/// <summary>TR5: how it found the player, as the caught card's alarm log says it. Append only.</summary>
public enum FrontRoomsCaughtHow
{
    /// <summary>Not known (no catch, or a catch the hunter did not file): the line is left out.</summary>
    Unknown,
    /// <summary>The lock-on that began the chase came by sight (v1: a v1 catch needs sight).</summary>
    Sight,
    /// <summary>The lock-on that began the chase came by touch (within FrontRoomsMapHunter.TouchMetres, 1.5 m).</summary>
    Contact,
    /// <summary>A broken door leaf, thrown by the Relay's break, met the player's capsule.</summary>
    DoorThrown,
    /// <summary>
    /// TW10 (教程设计's plan §3d H3; words signed by 叙事设计 12-19, 97_player_phone.md §9): a catch in a hiding place it heard the
    /// player go into (it looked in because it heard). Set by the hide check's catch (FrontRoomsMapHunter.Hide.cs, 交互设计's).
    /// </summary>
    HeardGoingIn
}

/// <summary>
/// TR5, the caught card's alarm log (research/tutorial/20_requests.md row TR5, Red's yes of 2026-12-09 in the tutorial line's chat:
/// add it, in the voice of an alarm log). Under the card's stats line: why it came, how it found you and what happens next. This
/// is the run's record, pure C#: true for that run only, never a guess; a line the code cannot know for sure is left out (null).
/// The words are placeholders (the narrative line writes the nine tables; the English line is the tables' key); the graphic line
/// owns the card's layout and type (Documentation/research/desktop_ui/FIX_CARD_VL217.md section F: between the stats and TRY
/// AGAIN, IBM Plex Mono caps in ink, the colons in one column, the lines left-aligned in one block centred on the card).
///
/// Who fills it:
/// - FrontRoomsRelayDirector (Relay v2) owns one a run (CaughtCause; Disarm keeps it, a new run makes a new director). A visit
///   begins (BeginVisit) with the placement that puts the Relay on the map (TryPlace; the tools' DebugPlaceOnMap) and with a
///   handoff: a new Arrive placement for a device, the Relay backstage again and stepping in anew, unseen at stage 0 and at least
///   30 m of warning away before it, so the player meets a new arrival brought by that device (the pacing encounter goes on:
///   budget, Pressure and C37's re-acquisition carry over). A re-dispatch on foot (the walk) is the same visit, now for its
///   device (Redirect): the alarm that sent the Relay walking is what brought it to the player, so a sweep walked to broken glass
///   that then catches reads GLASS BROKEN, not ROUTINE PATROL (the map line's ruling, 2026-12-11). The call carries its cause, an Attention call's loudest kind since the meter last rested
///   (FrontRoomsRelayDirectorPolicy.LoudestSinceRest) and a Device or Handoff call's device id, kept through the queued slot, a
///   held first call, a PENDING drop and its re-send. The visit ends (EndVisit) when the Relay goes Away or the floor is left.
/// - FrontRoomsMapHunter.CaughtHow, set just before its Caught: the lock-on that began the chase by touch (Contact) or by sight
///   (Sight; HowOfLockOn), or a broken leaf thrown against the player (DoorThrown). v1 catches only a player it sees: Sight.
/// - FrontRooms3DGame.End files the catch (FileCaughtCause: Catch) before the card is laid, with whether TRY AGAIN starts LEVEL 0
///   in a new building (RetryIsNewBuilding: the level profile's Map Seed unset; not the Editor autopilot's fixed seed), and writes
///   the events CSV's "caught" row (EventCatch: EventDetail, after the "outcome" row) before it saves. Without FRONTROOMS_RELAY_V2
///   the game makes its own record and no visit is filed, so the card has no WHY line.
///
/// What others read (the desktop card, the touch card, telemetry), all set once the caught card opens (Phase.Caught):
/// - FrontRooms3DGame.CaughtCause: this record (null before a map run). The touch card gets its caught data through
///   IFrontRoomsTouchHost.CaughtStats (the FrontRoomsTouchCaught struct, filled in FrontRooms3DGame.Mobile.cs), so the same
///   lines can ride there (a string[] filled from CaughtCause?.AlignedLines(FrontRoomsCaughtCause.MonospacedLogFace), the
///   lines as the desktop card draws them; see AlignedLines below). A CaughtCause member added to IFrontRoomsTouchHost
///   instead must also be added to its second implementer, FrontRoomsAdaptiveLayoutTests.HostStub (Assets/Editor/Input).
/// - Caught; Why, How and NextNewBuilding: the raw causes, frozen at the catch. VisitCause, VisitLoudest and VisitDeviceId: the
///   raw call of the visit that ended in the catch, each null when none was filed (OnVisit false: v1, tools).
/// - WhyText, HowText, NextText: the three lines through FrontRoomsLanguage.T, each null when unknown (leave that line out);
///   Lines(): the known ones in their order (why, how, next). The same lines on desktop and touch.
/// - AlignedLines(monospaced): what both cards draw (the graphic line's FIX_CARD_VL217 section F2): Lines() with the colons in
///   one column, each line led with spaces up to the longest label ("  ALARM: ...", "LOCATED: ...", "   NEXT: ..."; a label is
///   the text up to and including the line's first colon, ':' or the fullwidth U+FF1A, counted in text elements). Only when
///   every line has a colon, there are two lines or more and the face is monospaced; otherwise exactly Lines(). Each card says
///   whether the face it draws the log in is monospaced: both cards draw it in IBM Plex Mono's role (desktop Plex Mono 20, the
///   touch card Plex Mono 15), so both pass MonospacedLogFace, which follows FrontRoomsLanguage: true while that role keeps
///   Plex Mono (English and every Latin or Cyrillic language), false for a CJK language, whose own gothic (its MetaFace) is
///   proportional, so its lines stay as they are. A card that draws the log in another face passes whether that face is
///   monospaced. Then each card lays the lines left-aligned in one block, as wide as its widest line, centred (F2; touch F4).
///   The static AlignedLines(lines, monospaced) is the same rule over any lines (the tests use it).
/// - WhyLine, HowLine and NextLine: the English placeholders; WhyLineLocal and HowLineLocal: any value's line through T.
/// - EventDetail: "why=TOKEN how=TOKEN", stable machine tokens (WhyToken, HowToken), never the translated words.
/// </summary>
public sealed class FrontRoomsCaughtCause
{
    /// <summary>The NEXT line's placeholder (English, the tables' key; the middle dot is U+00B7).</summary>
    public const string NextLine = "NEXT: LEVEL 0 \u00B7 NEW BUILDING";
    /// <summary>The device ids the game gives a broken window and the station take (FrontRooms3DGame's DeviceTrigger calls).</summary>
    public const string GlassDeviceId = "glass", StationDeviceId = "station";
    /// <summary>The ringing phone's device id's tag (FrontRooms3DGame.Anomalies.cs: "phone:&lt;floor&gt;:&lt;zone&gt;").</summary>
    public const string PhoneDeviceTag = "phone";

    /// <summary>A visit is on the map (BeginVisit, until EndVisit).</summary>
    public bool OnVisit { get; private set; }
    /// <summary>Visits filed this run.</summary>
    public int Visits { get; private set; }
    /// <summary>The visit's call cause; null while no visit is filed (OnVisit false), never a cause that did not happen.</summary>
    public FrontRoomsRelayCallCause? VisitCause { get; private set; }
    /// <summary>The visit's Attention call's loudest kind; null for any other cause, with nothing heard, or with no visit.</summary>
    public FrontRoomsRelayDisturbanceKind? VisitLoudest { get; private set; }
    /// <summary>The visit's Device or Handoff call's device id; null for any other cause, with none given, or with no visit.</summary>
    public string VisitDeviceId { get; private set; }
    /// <summary>Why the visit now on the map came (Unknown with none).</summary>
    public FrontRoomsCaughtWhy VisitWhy => OnVisit && VisitCause.HasValue ? WhyOf(VisitCause.Value, VisitLoudest, VisitDeviceId) : FrontRoomsCaughtWhy.Unknown;

    /// <summary>The catch was filed (Catch, once a run); from then on the visit is frozen.</summary>
    public bool Caught { get; private set; }
    /// <summary>At the catch: why the visit that ended in it came, how it found the player, and whether TRY AGAIN starts LEVEL 0 in a new maze.</summary>
    public FrontRoomsCaughtWhy Why { get; private set; }
    public FrontRoomsCaughtHow How { get; private set; }
    public bool NextNewBuilding { get; private set; }

    /// <summary>The caught card's WHY line through FrontRoomsLanguage.T; null before the catch or when unknown.</summary>
    public string WhyText => Caught ? WhyLineLocal(Why) : null;
    /// <summary>The HOW line through T; null before the catch or when unknown.</summary>
    public string HowText => Caught ? HowLineLocal(How) : null;
    /// <summary>The NEXT line through T; null before the catch or when a retry would not start a new maze.</summary>
    public string NextText => Caught && NextNewBuilding ? FrontRoomsLanguage.T("NEXT: LEVEL 0 \u00B7 NEW BUILDING") : null;

    /// <summary>The events CSV's "caught" row detail: the two causes as machine tokens.</summary>
    public string EventDetail => "why=" + WhyToken(Why) + " how=" + HowToken(How);

    /// <summary>The lines the card shows, in order (why, how, next), the unknown ones left out (none before the catch).</summary>
    public string[] Lines()
    {
        var why = WhyText;
        var how = HowText;
        var next = NextText;
        var count = (why != null ? 1 : 0) + (how != null ? 1 : 0) + (next != null ? 1 : 0);
        var lines = new string[count];
        var i = 0;
        if (why != null) lines[i++] = why;
        if (how != null) lines[i++] = how;
        if (next != null) lines[i] = next;
        return lines;
    }

    /// <summary>
    /// The lines the cards draw: Lines(), the colons in one column for a monospaced face (the class summary; the static
    /// AlignedLines). Pass MonospacedLogFace when the lines are drawn in IBM Plex Mono's role, as both cards do.
    /// </summary>
    public string[] AlignedLines(bool monospaced) => AlignedLines(Lines(), monospaced);

    /// <summary>
    /// Whether the alarm log's face is monospaced in the current language: IBM Plex Mono's role keeps Plex Mono (no MetaFace:
    /// English and the Latin and Cyrillic languages); a CJK language swaps in its own gothic, which is proportional.
    /// </summary>
    public static bool MonospacedLogFace => FrontRoomsLanguage.Current == null || FrontRoomsLanguage.Current.MetaFace == null;

    // The colons a label ends at: ASCII and fullwidth (U+FF1A, a CJK table's).
    static readonly char[] Colons = { ':', '\uFF1A' };

    /// <summary>
    /// The graphic line's colon column (FIX_CARD_VL217 section F2): each line led with spaces up to the longest label, a label
    /// being the text up to and including the line's first colon (':' or U+FF1A), counted in text elements, which a monospaced
    /// face draws at one advance each. Only when <paramref name="monospaced"/>, with two lines or more, each with a colon; in any
    /// other case (a proportional or CJK face, a line with no colon, a single line, none) the lines come back as given. Always a
    /// new array (an empty one for null); the words never change, they are only led with spaces.
    /// </summary>
    public static string[] AlignedLines(string[] lines, bool monospaced)
    {
        if (lines == null) return new string[0];
        var aligned = (string[])lines.Clone();
        if (!monospaced || lines.Length < 2) return aligned;
        var labels = new int[lines.Length];
        var longest = 0;
        for (var i = 0; i < lines.Length; i++)
        {
            var colon = lines[i] == null ? -1 : lines[i].IndexOfAny(Colons);
            if (colon < 0) return aligned;
            labels[i] = new StringInfo(lines[i].Substring(0, colon + 1)).LengthInTextElements;
            if (labels[i] > longest) longest = labels[i];
        }
        for (var i = 0; i < lines.Length; i++)
            if (labels[i] < longest) aligned[i] = new string(' ', longest - labels[i]) + lines[i];
        return aligned;
    }

    /// <summary>A visit begins with <paramref name="call"/> (see the class summary). Ignored once caught or with no call.</summary>
    public void BeginVisit(FrontRoomsRelayCall call)
    {
        if (Caught || call == null) return;
        OnVisit = true;
        Visits++;
        VisitCause = call.Cause;
        VisitLoudest = call.Loudest;
        VisitDeviceId = call.DeviceId;
    }

    /// <summary>
    /// A device re-dispatched the visit already on the map on foot (the director's walk re-dispatch): still one visit, but why it
    /// came is now that device's call, the alarm that sent it walking to where the player was. Ignored once caught, with no call,
    /// or with no visit on the map (never a cause for a visit that was not filed).
    /// </summary>
    public void Redirect(FrontRoomsRelayCall call)
    {
        if (Caught || call == null || !OnVisit) return;
        VisitCause = call.Cause;
        VisitLoudest = call.Loudest;
        VisitDeviceId = call.DeviceId;
    }

    /// <summary>The visit is over (the Relay went Away, the floor was left). Ignored once caught.</summary>
    public void EndVisit()
    {
        if (Caught) return;
        OnVisit = false;
        VisitCause = null;
        VisitLoudest = null;
        VisitDeviceId = null;
    }

    /// <summary>The catch, once: <paramref name="how"/> (the hunter's CaughtHow), the visit's why as filed, and whether TRY AGAIN starts LEVEL 0 in a new building.</summary>
    public void Catch(FrontRoomsCaughtHow how, bool nextNewBuilding)
    {
        if (Caught) return;
        Caught = true;
        Why = VisitWhy;
        How = how;
        NextNewBuilding = nextNewBuilding;
    }

    /// <summary>Why a call came: Attention by its loudest kind, Device and Handoff by the device id, Sweep, Gate and Summon a routine patrol.</summary>
    public static FrontRoomsCaughtWhy WhyOf(FrontRoomsRelayCallCause cause, FrontRoomsRelayDisturbanceKind? loudest, string deviceId)
    {
        switch (cause)
        {
            case FrontRoomsRelayCallCause.Attention: return loudest.HasValue ? WhyOfKind(loudest.Value) : FrontRoomsCaughtWhy.Unknown;
            case FrontRoomsRelayCallCause.Device:
            case FrontRoomsRelayCallCause.Handoff: return WhyOfDevice(deviceId);
            case FrontRoomsRelayCallCause.Sweep:
            case FrontRoomsRelayCallCause.Gate:
            case FrontRoomsRelayCallCause.Summon: return FrontRoomsCaughtWhy.RoutinePatrol;
            default: return FrontRoomsCaughtWhy.Unknown;
        }
    }

    /// <summary>A noise call's line by the disturbance kind that added most to Attention.</summary>
    public static FrontRoomsCaughtWhy WhyOfKind(FrontRoomsRelayDisturbanceKind kind)
    {
        switch (kind)
        {
            case FrontRoomsRelayDisturbanceKind.Walk: return FrontRoomsCaughtWhy.FootstepsHeard;
            case FrontRoomsRelayDisturbanceKind.Sprint: return FrontRoomsCaughtWhy.RunningHeard;
            case FrontRoomsRelayDisturbanceKind.EaseDoor: return FrontRoomsCaughtWhy.DoorOpened;
            case FrontRoomsRelayDisturbanceKind.Unlock: return FrontRoomsCaughtWhy.DoorUnlocked;
            case FrontRoomsRelayDisturbanceKind.Barge: return FrontRoomsCaughtWhy.DoorForced;
            case FrontRoomsRelayDisturbanceKind.Slam: return FrontRoomsCaughtWhy.DoorSlammed;
            case FrontRoomsRelayDisturbanceKind.Pry: return FrontRoomsCaughtWhy.WindowPried;
            case FrontRoomsRelayDisturbanceKind.Other: return FrontRoomsCaughtWhy.NoiseHeard;
            case FrontRoomsRelayDisturbanceKind.Rattle: return FrontRoomsCaughtWhy.LockedDoorTried;
            case FrontRoomsRelayDisturbanceKind.PhoneDock: return FrontRoomsCaughtWhy.ChargerHeard;
            case FrontRoomsRelayDisturbanceKind.PhoneBeep: return FrontRoomsCaughtWhy.LowBatteryTone;
            default: return FrontRoomsCaughtWhy.Unknown;
        }
    }

    /// <summary>A device call's line by its id: "glass", "station", a Run! room ("run"), an alarm door ("alarmdoor:..."), a foiled window ("foil:..."); any other id is unknown.</summary>
    public static FrontRoomsCaughtWhy WhyOfDevice(string deviceId)
    {
        if (string.IsNullOrEmpty(deviceId)) return FrontRoomsCaughtWhy.Unknown;
        if (deviceId == GlassDeviceId) return FrontRoomsCaughtWhy.GlassBroken;
        if (deviceId == StationDeviceId) return FrontRoomsCaughtWhy.StairKeyRemoved;
        if (IsDevice(deviceId, FrontRoomsRunRooms.Tag)) return FrontRoomsCaughtWhy.RoomAlarm;
        if (IsDevice(deviceId, FrontRoomsAlarmDoors.Tag)) return FrontRoomsCaughtWhy.DoorAlarm;
        if (IsDevice(deviceId, FrontRoomsFoil.Tag)) return FrontRoomsCaughtWhy.WindowAlarm;
        if (IsDevice(deviceId, PhoneDeviceTag)) return FrontRoomsCaughtWhy.PhoneRang;
        return FrontRoomsCaughtWhy.Unknown;
    }

    // The device kind's tag alone, or the tag and its own part ("foil:(x, y)-(x, y)").
    static bool IsDevice(string deviceId, string tag) => deviceId == tag || deviceId.StartsWith(tag + ":", StringComparison.Ordinal);

    /// <summary>How a chase's catch found the player: its lock-on by touch (Contact) or by sight (Sight).</summary>
    public static FrontRoomsCaughtHow HowOfLockOn(bool touch) => touch ? FrontRoomsCaughtHow.Contact : FrontRoomsCaughtHow.Sight;

    /// <summary>The WHY line's English placeholder (the tables' key); null when unknown.</summary>
    public static string WhyLine(FrontRoomsCaughtWhy why)
    {
        switch (why)
        {
            case FrontRoomsCaughtWhy.RoutinePatrol: return "ALARM: ROUTINE PATROL";
            case FrontRoomsCaughtWhy.RunningHeard: return "ALARM: RUNNING HEARD";
            case FrontRoomsCaughtWhy.DoorSlammed: return "ALARM: DOOR SLAMMED";
            case FrontRoomsCaughtWhy.DoorForced: return "ALARM: DOOR FORCED";
            case FrontRoomsCaughtWhy.GlassBroken: return "ALARM: GLASS BROKEN";
            case FrontRoomsCaughtWhy.StairKeyRemoved: return "ALARM: STAIR KEY REMOVED";
            case FrontRoomsCaughtWhy.LowBatteryTone: return "ALARM: LOW-BATTERY TONE";
            case FrontRoomsCaughtWhy.ChargerHeard: return "ALARM: CHARGER HEARD";
            case FrontRoomsCaughtWhy.DoorOpened: return "ALARM: DOOR OPENED";
            case FrontRoomsCaughtWhy.DoorUnlocked: return "ALARM: DOOR UNLOCKED";
            case FrontRoomsCaughtWhy.LockedDoorTried: return "ALARM: LOCKED DOOR TRIED";
            case FrontRoomsCaughtWhy.WindowPried: return "ALARM: WINDOW PRIED";
            case FrontRoomsCaughtWhy.NoiseHeard: return "ALARM: NOISE HEARD";
            case FrontRoomsCaughtWhy.FootstepsHeard: return "ALARM: FOOTSTEPS HEARD";
            case FrontRoomsCaughtWhy.RoomAlarm: return "ALARM: ROOM ALARM TRIPPED";
            case FrontRoomsCaughtWhy.DoorAlarm: return "ALARM: DOOR ALARM TRIPPED";
            case FrontRoomsCaughtWhy.WindowAlarm: return "ALARM: WINDOW ALARM TRIPPED";
            case FrontRoomsCaughtWhy.PhoneRang: return "ALARM: PHONE RANG";
            default: return null;
        }
    }

    /// <summary>The HOW line's English placeholder (the tables' key); null when unknown.</summary>
    public static string HowLine(FrontRoomsCaughtHow how)
    {
        switch (how)
        {
            case FrontRoomsCaughtHow.Sight: return "LOCATED: BY SIGHT";
            case FrontRoomsCaughtHow.Contact: return "LOCATED: BY CONTACT";
            case FrontRoomsCaughtHow.DoorThrown: return "LOCATED: DOOR THROWN";
            case FrontRoomsCaughtHow.HeardGoingIn: return "LOCATED: HEARD GOING IN";
            default: return null;
        }
    }

    /// <summary>The WHY line in the player's language: each placeholder written inside T(...) so the table checker finds it (the same words as WhyLine).</summary>
    public static string WhyLineLocal(FrontRoomsCaughtWhy why)
    {
        switch (why)
        {
            case FrontRoomsCaughtWhy.RoutinePatrol: return FrontRoomsLanguage.T("ALARM: ROUTINE PATROL");
            case FrontRoomsCaughtWhy.RunningHeard: return FrontRoomsLanguage.T("ALARM: RUNNING HEARD");
            case FrontRoomsCaughtWhy.DoorSlammed: return FrontRoomsLanguage.T("ALARM: DOOR SLAMMED");
            case FrontRoomsCaughtWhy.DoorForced: return FrontRoomsLanguage.T("ALARM: DOOR FORCED");
            case FrontRoomsCaughtWhy.GlassBroken: return FrontRoomsLanguage.T("ALARM: GLASS BROKEN");
            case FrontRoomsCaughtWhy.StairKeyRemoved: return FrontRoomsLanguage.T("ALARM: STAIR KEY REMOVED");
            case FrontRoomsCaughtWhy.LowBatteryTone: return FrontRoomsLanguage.T("ALARM: LOW-BATTERY TONE");
            case FrontRoomsCaughtWhy.ChargerHeard: return FrontRoomsLanguage.T("ALARM: CHARGER HEARD");
            case FrontRoomsCaughtWhy.DoorOpened: return FrontRoomsLanguage.T("ALARM: DOOR OPENED");
            case FrontRoomsCaughtWhy.DoorUnlocked: return FrontRoomsLanguage.T("ALARM: DOOR UNLOCKED");
            case FrontRoomsCaughtWhy.LockedDoorTried: return FrontRoomsLanguage.T("ALARM: LOCKED DOOR TRIED");
            case FrontRoomsCaughtWhy.WindowPried: return FrontRoomsLanguage.T("ALARM: WINDOW PRIED");
            case FrontRoomsCaughtWhy.NoiseHeard: return FrontRoomsLanguage.T("ALARM: NOISE HEARD");
            case FrontRoomsCaughtWhy.FootstepsHeard: return FrontRoomsLanguage.T("ALARM: FOOTSTEPS HEARD");
            case FrontRoomsCaughtWhy.RoomAlarm: return FrontRoomsLanguage.T("ALARM: ROOM ALARM TRIPPED");
            case FrontRoomsCaughtWhy.DoorAlarm: return FrontRoomsLanguage.T("ALARM: DOOR ALARM TRIPPED");
            case FrontRoomsCaughtWhy.WindowAlarm: return FrontRoomsLanguage.T("ALARM: WINDOW ALARM TRIPPED");
            case FrontRoomsCaughtWhy.PhoneRang: return FrontRoomsLanguage.T("ALARM: PHONE RANG");
            default: return null;
        }
    }

    /// <summary>The HOW line in the player's language (literals inside T(...), the same words as HowLine).</summary>
    public static string HowLineLocal(FrontRoomsCaughtHow how)
    {
        switch (how)
        {
            case FrontRoomsCaughtHow.Sight: return FrontRoomsLanguage.T("LOCATED: BY SIGHT");
            case FrontRoomsCaughtHow.Contact: return FrontRoomsLanguage.T("LOCATED: BY CONTACT");
            case FrontRoomsCaughtHow.DoorThrown: return FrontRoomsLanguage.T("LOCATED: DOOR THROWN");
            case FrontRoomsCaughtHow.HeardGoingIn: return FrontRoomsLanguage.T("LOCATED: HEARD GOING IN");
            default: return null;
        }
    }

    /// <summary>The WHY token for telemetry (the events CSV): lower case, stable, never translated.</summary>
    public static string WhyToken(FrontRoomsCaughtWhy why)
    {
        switch (why)
        {
            case FrontRoomsCaughtWhy.RoutinePatrol: return "routine_patrol";
            case FrontRoomsCaughtWhy.RunningHeard: return "running_heard";
            case FrontRoomsCaughtWhy.DoorSlammed: return "door_slammed";
            case FrontRoomsCaughtWhy.DoorForced: return "door_forced";
            case FrontRoomsCaughtWhy.GlassBroken: return "glass_broken";
            case FrontRoomsCaughtWhy.StairKeyRemoved: return "stair_key_removed";
            case FrontRoomsCaughtWhy.LowBatteryTone: return "low_battery_tone";
            case FrontRoomsCaughtWhy.ChargerHeard: return "charger_heard";
            case FrontRoomsCaughtWhy.DoorOpened: return "door_opened";
            case FrontRoomsCaughtWhy.DoorUnlocked: return "door_unlocked";
            case FrontRoomsCaughtWhy.LockedDoorTried: return "locked_door_tried";
            case FrontRoomsCaughtWhy.WindowPried: return "window_pried";
            case FrontRoomsCaughtWhy.NoiseHeard: return "noise_heard";
            case FrontRoomsCaughtWhy.FootstepsHeard: return "footsteps_heard";
            case FrontRoomsCaughtWhy.RoomAlarm: return "room_alarm";
            case FrontRoomsCaughtWhy.DoorAlarm: return "door_alarm";
            case FrontRoomsCaughtWhy.WindowAlarm: return "window_alarm";
            case FrontRoomsCaughtWhy.PhoneRang: return "phone_rang";
            default: return "unknown";
        }
    }

    /// <summary>The HOW token for telemetry: lower case, stable, never translated.</summary>
    public static string HowToken(FrontRoomsCaughtHow how)
    {
        switch (how)
        {
            case FrontRoomsCaughtHow.Sight: return "sight";
            case FrontRoomsCaughtHow.Contact: return "contact";
            case FrontRoomsCaughtHow.DoorThrown: return "door_thrown";
            case FrontRoomsCaughtHow.HeardGoingIn: return "heard_going_in";
            default: return "unknown";
        }
    }
}
