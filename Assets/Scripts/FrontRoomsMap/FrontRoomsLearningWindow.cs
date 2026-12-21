using UnityEngine;

/// <summary>
/// A97 item 8, the learning window (research/relay_pursuit/50_lamp_territory.md 4.2; A99, Red 2026-12-09: all as recommended).
/// Run-level: it opens at the run's first placement (a dispatch or a sweep; FirstSend in a station run) and closes for
/// good at the start of the CloseEpisodes-th warning episode after it (an episode: WarnStage 0 to 1 or more while the Relay is out)
/// or CloseSeconds of game time after it, whichever comes first (the 2nd episode or 240 s since the encounter pace of 2026-12-21,
/// Red: the Relay locks on more easily; it was the 3rd or 600 s). It never opens again in the run (a retry reloads the scene, a
/// new run makes a new director). While it is open:
/// - the dry spell is at most DrySpellSeconds(tier): 90 s at every tier (2026-12-21; was T1 120 s ... T5 140 s), never more than
///   the tier's own (FrontRoomsRelayDirectorPolicy.DrySpellLimit; the tier rows and the policy defaults are not touched);
/// - the quiet-player sweep's nearest waypoint (waypoint 1) stands at W SweepNearMinW-SweepNearMaxW (12-16 m; 14-22 m after it;
///   16-20 and 21-30 m until 2026-12-21),
///   every other waypoint and leg as today (FrontRoomsMapHunter.V3b);
/// - no lock-on beyond C37's 9 m: the spotting meter is held under the G3 gate's level unless the player is within
///   CloseLockOnMetres, measured as the C37 hold measures it ("almost" still plays; FrontRoomsMapHunter.V4b).
/// Pure C#: FrontRoomsRelayDirector owns one, ticks it every frame with its own dt and the hunter's stage, opens it at its first
/// placement and hands its state to the policy and the hunter. Off (Enabled false, the default here) it never opens; the game
/// switches it on from the level profile's learningWindow (on) and -learningWindowOff / -learningWindowOn.
/// </summary>
public sealed class FrontRoomsLearningWindow
{
    /// <summary>It closes at the start of this warning episode after it opened (episodes 1 and 2 lie inside it).</summary>
    public const int CloseEpisodes = 2;
    /// <summary>It closes this many seconds of game time after it opened.</summary>
    public const float CloseSeconds = 240f;
    /// <summary>The quiet-player sweep's waypoint 1 inside the window, W in metres (today's band: FrontRoomsMapHunter.SweepMinW-SweepNearMaxW, 14-22 m).</summary>
    public const float SweepNearMinW = 12f, SweepNearMaxW = 16f;

    // The dry spell inside the window, tiers 1-5 (index 0 unused, as the director's rules).
    static readonly float[] DrySpells = { 0f, 90f, 90f, 90f, 90f, 90f };

    /// <summary>What closed it.</summary>
    public enum CloseReason : byte { None, Episodes, Seconds }

    int lastStage;

    /// <summary>Off: Open does nothing, so the window never opens and every number is today's.</summary>
    public bool Enabled { get; set; }
    /// <summary>It has opened this run (open now, or closed since).</summary>
    public bool HasOpened { get; private set; }
    /// <summary>Open now: opened and not closed.</summary>
    public bool IsOpen => HasOpened && ClosedBy == CloseReason.None;
    /// <summary>Its clock: every Tick's dt (the director ticks it every frame of map play, armed or not: game time).</summary>
    public float Clock { get; private set; }
    /// <summary>Clock at the opening (-1 before), and at the close (-1 before).</summary>
    public float OpenedAt { get; private set; } = -1f;
    public float ClosedAt { get; private set; } = -1f;
    /// <summary>Warning episodes counted since it opened (it closes on the CloseEpisodes-th).</summary>
    public int Episodes { get; private set; }
    /// <summary>What closed it (None while it has not closed).</summary>
    public CloseReason ClosedBy { get; private set; }
    /// <summary>Seconds it has been (or was) open; 0 before it opened.</summary>
    public float SecondsOpen => !HasOpened ? 0f : (IsOpen ? Clock : ClosedAt) - OpenedAt;

    /// <summary>The dry spell inside the window at a tier (clamped to 1-5); the policy takes the lesser of it and the tier's own.</summary>
    public static float DrySpellSeconds(int tier) => DrySpells[Mathf.Clamp(tier, 1, DrySpells.Length - 1)];

    /// <summary>The run's first placement: it opens now, once, when Enabled. True when it opened in this call.</summary>
    public bool Open()
    {
        if (!Enabled || HasOpened) return false;
        HasOpened = true;
        OpenedAt = Clock;
        Episodes = 0;
        lastStage = 0;
        return true;
    }

    /// <summary>
    /// Every frame: its clock, then, while open, a warning episode on each WarnStage 0 to 1 or more (<paramref name="warnStage"/>:
    /// the hunter's stage while the Relay is out, 0 otherwise) and the close at the CloseEpisodes-th or CloseSeconds after it
    /// opened, the episodes first. True when it closed in this call.
    /// </summary>
    public bool Tick(float dt, int warnStage)
    {
        if (dt > 0f) Clock += dt;
        if (!IsOpen) return false;
        var stage = Mathf.Max(0, warnStage);
        var edge = stage >= 1 && lastStage == 0;
        lastStage = stage;
        if (edge && ++Episodes >= CloseEpisodes) return Close(CloseReason.Episodes);
        if (Clock - OpenedAt >= CloseSeconds) return Close(CloseReason.Seconds);
        return false;
    }

    bool Close(CloseReason why)
    {
        ClosedBy = why;
        ClosedAt = Clock;
        return true;
    }

    public override string ToString() =>
        !Enabled && !HasOpened ? "off" : !HasOpened ? "not open yet" : IsOpen ? "open " + SecondsOpen.ToString("0.0", System.Globalization.CultureInfo.InvariantCulture) + " s, " + Episodes + " episodes"
            : "closed (" + ClosedBy + ") after " + SecondsOpen.ToString("0.0", System.Globalization.CultureInfo.InvariantCulture) + " s, " + Episodes + " episodes";
}
