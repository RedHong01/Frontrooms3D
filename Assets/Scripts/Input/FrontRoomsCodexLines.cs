using System.Collections.Generic;
using UnityEngine;

// TR15 (交互设计, 2026-12-17; research/tutorial/20_requests.md row TR15, 10_proposal.md section 15.3 F12; 总控's chat 12-17
// 10:0x, Red: "开子对话做最急的 5 条"): each rule the player learns is named at the next safe moment, never at the moment of the
// Relay event that taught it (rule 11). FrontRoomsCodex holds a learned rule from every screen; this file says it at:
// - the next landing: the stairwell's flash line shows the record line (FrontRoomsRecord.LandingLine), then "RULE · <words>"
//   for each rule learned since the last landing, one after another (FrontRooms3DGame calls Landing at the floor change and
//   takes Next whenever its flash line is free);
// - the caught card: its alarm log names one rule before NEXT, the newest held at the catch: the one the catch itself taught
//   (IT COMES TO SOUND when a noise of the player's sent it, learned here before the card is laid) or else the last learned
//   since the last landing (Caught from FrontRooms3DGame.End, CaughtLog for both cards). Any other held rule comes out unread,
//   for the phone's RULES page;
// - a run's start: rules an earlier run left held (a run quit to the title) come out silently, unread.
// The phone shows a rule from its release on: the RULES page, its row's dot, the DOCS key's dot (FrontRoomsPhoneView).

/// <summary>
/// The lines that name the rules (TR15): the landing's flash lines and the caught card's RULE line. Static and run-scoped:
/// cleared at each map run's start (FrontRooms3DGame.MapRunStarted).
/// </summary>
public static class FrontRoomsCodexLines
{
    /// <summary>How long the landing's record line and each rule line stay on the flash line (s of play).</summary>
    public const float RecordSeconds = 3f, RuleSeconds = 4f;

    static readonly List<string> queue = new List<string>(4);
    static readonly List<float> queueSeconds = new List<float>(4);
    static readonly List<FrontRoomsRule> took = new List<FrontRoomsRule>(FrontRoomsCodex.RuleCount);
    static FrontRoomsCaughtCause caughtFor;
    static bool caughtNamed;
    static FrontRoomsRule caughtRule;

    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.SubsystemRegistration)]
    static void ResetStatics()
    {
        Clear();
        took.Clear();
    }

    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.AfterSceneLoad)]
    static void Hook()
    {
        // Enter Play Mode without a domain reload keeps static handlers: take it off before adding it.
        FrontRooms3DGame.MapRunStarted -= OnRunStarted;
        FrontRooms3DGame.MapRunStarted += OnRunStarted;
    }

    static void OnRunStarted(FrontRoomsMapWorld world, FrontRoomsMapHunter hunter) => RunStarted();

    static void Clear()
    {
        queue.Clear();
        queueSeconds.Clear();
        caughtFor = null;
        caughtNamed = false;
    }

    /// <summary>A run starts: nothing queued, no catch; rules an earlier run left held come out unread (no line names them).</summary>
    public static void RunStarted()
    {
        Clear();
        FrontRoomsCodex.Release();
    }

    /// <summary>The player reached <paramref name="floor"/>'s landing: its record line ("B3 · RECORD B4", when there is one),
    /// then a line for each rule held since the last landing, released now. Replaces anything still queued.</summary>
    public static void Landing(int floor)
    {
        queue.Clear();
        queueSeconds.Clear();
        var record = FrontRoomsRecord.LandingLine(floor);
        if (record.Length > 0) Add(record, RecordSeconds);
        took.Clear();
        FrontRoomsCodex.Release(took);
        for (var i = 0; i < took.Count; i++) Add(RuleLine(took[i]), RuleSeconds);
    }

    static void Add(string line, float seconds)
    {
        queue.Add(line);
        queueSeconds.Add(seconds);
    }

    /// <summary>The next landing line and how long it stays, taken off the queue; false when none is left. The game asks only
    /// while its flash line is free, so a line never cuts another short.</summary>
    public static bool Next(out string line, out float seconds)
    {
        if (queue.Count == 0)
        {
            line = null;
            seconds = 0f;
            return false;
        }
        line = queue[0];
        seconds = queueSeconds[0];
        queue.RemoveAt(0);
        queueSeconds.RemoveAt(0);
        return true;
    }

    /// <summary>Landing lines still to show.</summary>
    public static int Queued => queue.Count;

    /// <summary>The landing's flash line for <paramref name="rule"/>: "RULE · IT COMES TO SOUND." in the current language.</summary>
    public static string RuleLine(FrontRoomsRule rule) => FrontRoomsLanguage.F("RULE \u00B7 {0}", FrontRoomsCodex.Words(rule));

    /// <summary>The caught card's log line for <paramref name="rule"/>: "RULE: IT COMES TO SOUND." in the current language.</summary>
    public static string LogLine(FrontRoomsRule rule) => FrontRoomsLanguage.F("RULE: {0}", FrontRoomsCodex.Words(rule));

    /// <summary>
    /// The catch was filed (FrontRooms3DGame.End, before the card is laid): the rule the catch taught is learned (IT COMES TO
    /// SOUND when its call came from a noise of the player's, SoundWhy), then the held rules come out; the newest is the card's
    /// RULE line, the others go to the phone unread. Once per record; the landing queue is dropped.
    /// </summary>
    public static void Caught(FrontRoomsCaughtCause cause)
    {
        if (cause == null || !cause.Caught || ReferenceEquals(cause, caughtFor)) return;
        queue.Clear();
        queueSeconds.Clear();
        caughtFor = cause;
        if (SoundWhy(cause.Why)) FrontRoomsCodex.Learn(FrontRoomsRule.ComesToSound);
        took.Clear();
        FrontRoomsCodex.Release(took);
        caughtNamed = took.Count > 0;
        if (caughtNamed) caughtRule = took[took.Count - 1];
    }

    /// <summary>The rule the caught card names for <paramref name="cause"/> (false when it names none).</summary>
    public static bool CaughtRule(FrontRoomsCaughtCause cause, out FrontRoomsRule rule)
    {
        rule = caughtRule;
        return caughtNamed && cause != null && ReferenceEquals(cause, caughtFor);
    }

    /// <summary>
    /// The caught card's alarm log for <paramref name="cause"/> as both cards draw it: ALARM, LOCATED, RULE and NEXT, each that
    /// is known, the colons in one column for a monospaced face (FrontRoomsCaughtCause.AlignedLines with MonospacedLogFace).
    /// Without a RULE line (a record Caught never saw, or a catch with nothing held) exactly the record's own AlignedLines.
    /// </summary>
    public static string[] CaughtLog(FrontRoomsCaughtCause cause)
    {
        if (cause == null) return new string[0];
        FrontRoomsRule rule;
        if (!CaughtRule(cause, out rule)) return cause.AlignedLines(FrontRoomsCaughtCause.MonospacedLogFace);
        var why = cause.WhyText;
        var how = cause.HowText;
        var next = cause.NextText;
        var lines = new List<string>(4);
        if (why != null) lines.Add(why);
        if (how != null) lines.Add(how);
        lines.Add(LogLine(rule));
        if (next != null) lines.Add(next);
        return FrontRoomsCaughtCause.AlignedLines(lines.ToArray(), FrontRoomsCaughtCause.MonospacedLogFace);
    }

    /// <summary>A catch whose call came from a noise of the player's: it teaches IT COMES TO SOUND.</summary>
    public static bool SoundWhy(FrontRoomsCaughtWhy why)
    {
        switch (why)
        {
            case FrontRoomsCaughtWhy.RunningHeard:
            case FrontRoomsCaughtWhy.DoorSlammed:
            case FrontRoomsCaughtWhy.DoorForced:
            case FrontRoomsCaughtWhy.GlassBroken:
            case FrontRoomsCaughtWhy.LowBatteryTone:
            case FrontRoomsCaughtWhy.ChargerHeard:
            case FrontRoomsCaughtWhy.DoorOpened:
            case FrontRoomsCaughtWhy.DoorUnlocked:
            case FrontRoomsCaughtWhy.LockedDoorTried:
            case FrontRoomsCaughtWhy.WindowPried:
            case FrontRoomsCaughtWhy.NoiseHeard:
            case FrontRoomsCaughtWhy.FootstepsHeard:
                return true;
        }
        return false;
    }
}
