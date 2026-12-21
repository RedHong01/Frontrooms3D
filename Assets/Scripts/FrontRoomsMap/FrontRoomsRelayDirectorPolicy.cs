using System;
using System.Collections.Generic;
using UnityEngine;

/// <summary>
/// The director's policy vocabulary.  This file deliberately has no
/// MonoBehaviour and does not drive the current timed-release hunter.  It is
/// the deterministic system layer that the v2 director adapter can call once
/// the map-owned Arrive/path contracts are ready.
/// </summary>
public enum FrontRoomsRelayDirectorPhase
{
    Dormant,
    Relax,
    BuildUp,
    Pending,
    Encounter,
    Sustain,
    Fade
}

/// <summary>
/// Why a call went out. Append only. Gate (V3a): floor 1's first call with a station when no device call is queued at
/// its gate (A26 M7's 150 s fallback, A15's third zone, or the gate with the take already sent); it bypasses RELAX like
/// a device but plays no device sound. Summon (V3a): a tools call (the autopilot's debug Summon), never in play.
/// </summary>
public enum FrontRoomsRelayCallCause
{
    Attention,
    Device,
    Sweep,
    Handoff,
    Gate,
    Summon
}

/// <summary>
/// What the player did (Disturb). Append only. Gains (RELAY 6, with the 10-07..10-14 rules): Walk 0 at every
/// tier, the handheld Walk gait included (10-08: on-map hearing only, never the panel); Sprint +3 per step;
/// EaseDoor +1; Unlock +1 (the open after a key turn); Rattle +1 (a locked door's handle tried, 6 m);
/// Barge +8; Slam +12; Pry +8; Other 0. E on a broken door is a failed try, not a door verb: it is never
/// reported, and broken doors are never rehung (Red, 10-14). The player phone (A70, system_design/player_phone.md sec. 9,
/// 2026-12-03): PhoneDock +1 (the charger clicked into an outlet, 3 m) and PhoneBeep +1 (the low-battery beep, 6 m); the
/// charging hum (3 m, 0) is a noise only and never a disturbance.
/// </summary>
public enum FrontRoomsRelayDisturbanceKind
{
    Walk,
    Sprint,
    EaseDoor,
    Unlock,
    Barge,
    Slam,
    Pry,
    Other,
    Rattle,
    PhoneDock,
    PhoneBeep
}

public enum FrontRoomsRelayDisturbanceSource
{
    Player,
    Relay,
    World
}

public enum FrontRoomsRelayAwayReason
{
    ExitReached,
    BuildEdge,
    UnbuiltCell,
    Watched,
    Timeout,
    GiveUp,
    Test
}

/// <summary>A call handed to the hunter.  The estimate is a sound estimate,
/// never the player's current cell.</summary>
public sealed class FrontRoomsRelayCall
{
    public readonly Vector3 Estimate;
    public readonly int ErrorCells;
    public readonly FrontRoomsRelayCallCause Cause;
    public readonly bool Explicit;
    public readonly bool Queued;
    public readonly float AttentionAtCall;
    /// <summary>TR5: an Attention call's loudest kind, the one that added most to Attention since it last rested (the policy's LoudestSinceRest at the call); null for every other cause, or with nothing heard.</summary>
    public readonly FrontRoomsRelayDisturbanceKind? Loudest;
    /// <summary>TR5: a Device or Handoff call's device id as tripped ("glass", "station", ...), kept through the queued slot; null when none was given.</summary>
    public readonly string DeviceId;

    public FrontRoomsRelayCall(Vector3 estimate, int errorCells,
        FrontRoomsRelayCallCause cause, bool explicitCall, bool queued,
        float attentionAtCall)
        : this(estimate, errorCells, cause, explicitCall, queued, attentionAtCall, null, null)
    {
    }

    public FrontRoomsRelayCall(Vector3 estimate, int errorCells,
        FrontRoomsRelayCallCause cause, bool explicitCall, bool queued,
        float attentionAtCall, FrontRoomsRelayDisturbanceKind? loudest, string deviceId)
    {
        Estimate = estimate;
        ErrorCells = Mathf.Max(0, errorCells);
        Cause = cause;
        Explicit = explicitCall;
        Queued = queued;
        AttentionAtCall = attentionAtCall;
        Loudest = loudest;
        DeviceId = deviceId;
    }

    /// <summary>The same call at another estimate (a placement's): its cause, flags, loudest kind and device id kept (TR5).</summary>
    public FrontRoomsRelayCall At(Vector3 estimate, int errorCells) =>
        new FrontRoomsRelayCall(estimate, errorCells, Cause, Explicit, Queued, AttentionAtCall, Loudest, DeviceId);
}

/// <summary>
/// The tunable part of the v2 pacing proposal.  Values are copied on
/// construction so a scene or tier asset cannot mutate a running policy
/// halfway through a call.
/// </summary>
[Serializable]
public sealed class FrontRoomsRelayDirectorRules
{
    public float[] callThreshold = { 0f, 60f, 56f, 52f, 48f, 45f };
    public float[] attentionDecay = { 0f, 3f, 2.75f, 2.5f, 2.25f, 2f };
    public float[] peakThreshold = { 0f, 100f, 105f, 110f, 115f, 120f };
    public float[] onMapCap = { 0f, 75f, 80f, 90f, 100f, 110f };
    public int[] redispatchBudget = { 0, 1, 1, 2, 2, 3 };
    public int[] lockOnCap = { 0, 2, 2, 2, 3, 3 };
    public float[] chaseCap = { 0f, 25f, 27f, 30f, 32f, 35f };
    // Encounter pace (Red 2026-12-21): the tier table's (FrontRoomsTierRules) RELAX and dry spell, mirrored here.
    public float[] relaxSeconds = { 0f, 70f, 60f, 55f, 50f, 45f };
    public float[] drySpellSeconds = { 0f, 150f, 135f, 120f, 105f, 90f };

    public float firstRunGraceSeconds = 60f;
    public float pendingTimeoutSeconds = 10f;
    public float pendingDropAttention = 20f;
    public float sustainSeconds = 4f;
    public float initialAttention = 20f;
    public float maxAttention = 100f;

    public FrontRoomsRelayDirectorRules Clone()
    {
        var copy = new FrontRoomsRelayDirectorRules
        {
            firstRunGraceSeconds = firstRunGraceSeconds,
            pendingTimeoutSeconds = pendingTimeoutSeconds,
            pendingDropAttention = pendingDropAttention,
            sustainSeconds = sustainSeconds,
            initialAttention = initialAttention,
            maxAttention = maxAttention
        };
        copy.callThreshold = (float[])callThreshold.Clone();
        copy.attentionDecay = (float[])attentionDecay.Clone();
        copy.peakThreshold = (float[])peakThreshold.Clone();
        copy.onMapCap = (float[])onMapCap.Clone();
        copy.redispatchBudget = (int[])redispatchBudget.Clone();
        copy.lockOnCap = (int[])lockOnCap.Clone();
        copy.chaseCap = (float[])chaseCap.Clone();
        copy.relaxSeconds = (float[])relaxSeconds.Clone();
        copy.drySpellSeconds = (float[])drySpellSeconds.Clone();
        return copy;
    }

    public int ClampTier(int tier)
    {
        var count = Mathf.Min(callThreshold.Length, Mathf.Min(attentionDecay.Length,
            Mathf.Min(peakThreshold.Length, Mathf.Min(onMapCap.Length,
            Mathf.Min(redispatchBudget.Length, Mathf.Min(lockOnCap.Length,
            Mathf.Min(chaseCap.Length, Mathf.Min(relaxSeconds.Length, drySpellSeconds.Length))))))));
        return Mathf.Clamp(tier, 1, Mathf.Max(1, count - 1));
    }

    public float At(float[] values, int tier, float fallback)
    {
        if (values == null || values.Length == 0) return fallback;
        if (values.Length == 1) return values[0];
        var i = Mathf.Clamp(tier, 1, values.Length - 1);
        return values[i];
    }

    public int At(int[] values, int tier, int fallback)
    {
        if (values == null || values.Length == 0) return fallback;
        if (values.Length == 1) return values[0];
        var i = Mathf.Clamp(tier, 1, values.Length - 1);
        return values[i];
    }
}

/// <summary>
/// Pure pacing policy for Relay Pursuit v2.
///
/// The current game still uses FrontRoomsMapHunter directly.  This class is
/// intentionally an isolated seam: the future adapter will feed it map
/// availability and hunter callbacks, while the policy remains testable
/// without a scene, NavMesh, audio source, or visual asset.
/// </summary>
public sealed class FrontRoomsRelayDirectorPolicy
{
    sealed class Disturbance
    {
        public Vector3 point;
        public float weight;
        public int errorCells;
        public float time;
    }

    readonly FrontRoomsRelayDirectorRules rules;
    readonly List<Disturbance> disturbances = new List<Disturbance>();

    bool armed;
    bool firstRunGrace;
    bool onMap;
    bool inSanctuary;
    bool warningFelt;
    bool almostSeen;
    bool playerPerceivesRelay;
    bool firstCallHeld;
    bool queuedDevice;
    FrontRoomsRelayCall pending;
    Vector3 queuedPoint;
    string queuedDeviceId;
    float now;
    float phaseTime;
    float relaxRemaining;
    float pendingTime;
    float drySpell;
    float encounterTime;
    float sustainRemaining;
    float lastGainTime = float.NegativeInfinity;
    float attention;
    float pressure;
    int tier = 1;
    int redispatches;
    // Why the current (or last) FADE began (V3b: the give-up beat's own FADE still lets a device re-dispatch).
    FrontRoomsRelayAwayReason fadeReason = FrontRoomsRelayAwayReason.Timeout;
    int lockOns;
    float currentChaseTime;
#if FRONTROOMS_RELAY_V2
    // V4b (ruled 2026-10-30): this chase has lasted LockOnCountSeconds and counted toward lockOnCap.
    bool lockOnCounted;
#endif
    int currentStage;
    // A97 item 8 (50_lamp_territory.md 4.2): the run's learning window is open (the director's FrontRoomsLearningWindow sets it).
    bool learningWindow;
    // The guarantee (12-17; Red 12-17 00:0x in the coordinator's chat, 「就这么改」): on (SetGuarantee, the game's), the encounters
    // in a row that ended with nothing perceived (run-level: Arm and Disarm keep it), and this encounter's first perception.
    bool guarantee;
    int unperceived;
    bool encounterPerceived;
    string perceivedHow;
    // TR5: what each disturbance kind has added to Attention since the meter last rested (by kind), each kind's latest gain in
    // order (a tie goes to the later), and whether anything is held.
    static readonly int KindSlots = KindSlotCount();
    readonly float[] restGain = new float[KindSlots];
    readonly int[] restOrder = new int[KindSlots];
    int restClock;
    bool restHeard;

    public FrontRoomsRelayDirectorPhase Phase { get; private set; }
    public float Attention => attention;
    public float Pressure => pressure;
    public float DrySpell => drySpell;
    public float EncounterTime => encounterTime;
    public float RelaxRemaining => relaxRemaining;
    public float PendingTime => pendingTime;
    public float PhaseTime => phaseTime;
    public int Tier => tier;
    public int CurrentStage => currentStage;
    public bool FirstRunGrace => firstRunGrace;
    public bool Armed => armed;
    public bool OnMap => onMap;
    public bool WarningFelt => warningFelt;
    public bool HasPendingCall => pending != null;
    public bool HasQueuedDevice => queuedDevice;
    /// <summary>The floor's first call is held (HoldFirstCall): floor 1 with a station, until its gate.</summary>
    public bool FirstCallHeld => firstCallHeld;
    public string QueuedDeviceId => queuedDeviceId;
    public FrontRoomsRelayCall PendingCall => pending;
    /// <summary>Re-dispatches (on-map device calls and handoffs) spent this encounter.</summary>
    public int Redispatches => redispatches;
    /// <summary>Why the current or last FADE began (GiveUp: the give-up beat's own).</summary>
    public FrontRoomsRelayAwayReason FadeReason => fadeReason;

    /// <summary>A97 item 8 (50_lamp_territory.md 4.2): the run's learning window is open (SetLearningWindow): DrySpellLimit is its shorter one.</summary>
    public bool LearningWindow => learningWindow;

    /// <summary>
    /// TR5 (the caught card's WHY): the disturbance kind that added most to Attention since the meter last rested, or null with
    /// nothing heard. The meter rests at Arm, at Disarm and at an Away (Attention back to its initial value, RELAX after it), and
    /// when BUILD-UP's decay brings it back down to that value or below: what was heard before no longer counts. A PENDING drop
    /// is no rest. Each gain counts what it really added (less at the maxAttention clamp); a tie goes to the kind that added
    /// last. An Attention call carries it (FrontRoomsRelayCall.Loudest).
    /// </summary>
    public FrontRoomsRelayDisturbanceKind? LoudestSinceRest
    {
        get
        {
            var best = -1;
            for (var i = 0; i < restGain.Length; i++)
            {
                if (restGain[i] <= 0f) continue;
                if (best < 0 || restGain[i] > restGain[best] + RestTieMargin
                    || (restGain[i] >= restGain[best] - RestTieMargin && restOrder[i] > restOrder[best])) best = i;
            }
            return best < 0 ? (FrontRoomsRelayDisturbanceKind?)null : (FrontRoomsRelayDisturbanceKind)best;
        }
    }

    /// <summary>TR5: what <paramref name="kind"/> has added to Attention since the meter last rested (LoudestSinceRest).</summary>
    public float GainSinceRest(FrontRoomsRelayDisturbanceKind kind)
    {
        var i = (int)kind;
        return i >= 0 && i < restGain.Length ? restGain[i] : 0f;
    }

    // TR5: two kinds' gains this close are a tie.
    const float RestTieMargin = 1e-3f;

    /// <summary>
    /// The dry spell's limit now (BUILD-UP with no call this long: the quiet-player sweep): the tier's drySpellSeconds; while the
    /// learning window is open, FrontRoomsLearningWindow.DrySpellSeconds(tier) (90 s at every tier since 2026-12-21) or the tier's own, whichever
    /// is less. The rules' rows are never changed: the window is read here only.
    /// </summary>
    public float DrySpellLimit
    {
        get
        {
            var today = rules.At(rules.drySpellSeconds, tier, 150f);
            return learningWindow ? Mathf.Min(today, FrontRoomsLearningWindow.DrySpellSeconds(tier)) : today;
        }
    }

    /// <summary>A97 item 8: the director sets it as the run's learning window opens and closes. Like the tier, Arm and Disarm keep it.</summary>
    public void SetLearningWindow(bool open)
    {
        learningWindow = open;
    }

    // ---------- The guarantee: no quiet stretch without the Relay perceived (12-17) ----------

    /// <summary>The most steps the next sweep comes nearer: today's band, then about 20 m, then about 12 m of walking W.</summary>
    public const int CloserSteps = 2;

    /// <summary>
    /// The guarantee (关卡设计 12-17; Red 12-17 00:0x in the coordinator's chat, quoting the proposal 「如果 3 到 4 分钟里玩家没感知到
    /// 敌人，下次巡逻就更近一步（30 米 → 20 米 → 12 米），直到发生一次能被感知的遭遇。遭遇之后给喘息时间。」 then 「就这么改」). On (the
    /// game's switch; off here, so tools and tests that make a policy keep today's numbers): every encounter that ends (Away) with
    /// nothing perceived (NotePerceived never called while it was out), and every sweep call dropped by PENDING, moves the next
    /// sweep's waypoint 1 one band nearer (SweepStep, at most CloserSteps), and after such an Away BUILD-UP starts at once (the
    /// dry spell from 0: nothing was felt, so no RELAX is owed); an encounter perceived resets the step and RELAXes as ever
    /// (relaxSeconds by tier). The dry spell before a sweep is unchanged (DrySpellLimit: 150 s at T1, the learning window's 90 s; 240 s and 120 s until the encounter pace of 2026-12-21).
    /// </summary>
    public bool Guarantee => guarantee;

    /// <summary>The game turns the guarantee on (12-17). Run-level: Arm and Disarm keep it.</summary>
    public void SetGuarantee(bool on)
    {
        guarantee = on;
    }

    /// <summary>The next sweep's step nearer (0 today's band, 1 about 20 m, 2 about 12 m); 0 with the guarantee off.</summary>
    public int SweepStep => guarantee ? unperceived : 0;

    /// <summary>Encounters (and dropped sweeps) in a row that ended with nothing perceived; run-level.</summary>
    public int UnperceivedStreak => unperceived;

    /// <summary>This encounter was perceived (NotePerceived), and its first way ("stage 2", "seen", "almost", "lock-on", "chase", "brownout", "shed in view").</summary>
    public bool EncounterPerceived => encounterPerceived;
    public string PerceivedHow => perceivedHow;

    /// <summary>The first perception of an encounter (its way), as NotePerceived took it.</summary>
    public event Action<string> Perceived;
    /// <summary>The guarantee's step after an Away or a dropped sweep: the new step, whether that encounter was perceived, and whether RELAX was skipped.</summary>
    public event Action<int, bool, bool> GuaranteeStepped;

    /// <summary>
    /// The player perceived the Relay this encounter (12-17): a warning episode whose W1 brownout plays in the player's room,
    /// stage 2 (its steps heard), PlayerSeesRelay, an "almost", a lock-on or a chase, or a territory shed in view. The first one
    /// an encounter is kept (Perceived); Away reads it. Nothing while unarmed.
    /// </summary>
    public void NotePerceived(string how)
    {
        if (!armed || encounterPerceived) return;
        encounterPerceived = true;
        perceivedHow = how;
        Perceived?.Invoke(how);
    }

    // The guarantee at an Away (or a sweep dropped by PENDING: perceived false): the step, and whether RELAX is skipped.
    bool StepGuarantee(bool perceived, bool away)
    {
        if (!guarantee) return false;
        unperceived = perceived ? 0 : Mathf.Min(unperceived + 1, CloserSteps);
        var skipRelax = away && !perceived;
        GuaranteeStepped?.Invoke(unperceived, perceived, skipRelax);
        return skipRelax;
    }

    /// <summary>
    /// RELAY 6 (V3b): an on-map device call may re-dispatch now: armed, the Relay on the map, no first call held, the
    /// encounter's budget not spent, and the phase ENCOUNTER or SUSTAIN, or the give-up beat's own FADE (its patrol is still
    /// "on the map in Patrol"). A real FADE never re-dispatches (the trip queues).
    /// </summary>
    public bool CanRedispatch => armed && onMap && !firstCallHeld && redispatches < rules.At(rules.redispatchBudget, tier, 1)
        && (Phase == FrontRoomsRelayDirectorPhase.Encounter || Phase == FrontRoomsRelayDirectorPhase.Sustain
            || (Phase == FrontRoomsRelayDirectorPhase.Fade && fadeReason == FrontRoomsRelayAwayReason.GiveUp));

    /// <summary>
    /// RELAY 5, 6 (V3b): a device tripped while the Relay is on the map, re-dispatched (CanRedispatch): one re-dispatch
    /// spent, the device sounds at once (DeviceTriggered), then Called with the call (cause Handoff when
    /// <paramref name="handoff"/>, else Device; explicit) and DispatchRequested. From the give-up beat's FADE the phase
    /// goes back to ENCOUNTER (a new investigation; the on-map clock and Pressure are kept). Null, with nothing changed and
    /// no event, when it cannot re-dispatch (the caller then queues it with DeviceTrigger).
    /// </summary>
    public FrontRoomsRelayCall RedispatchDevice(Vector3 point, string deviceId, bool handoff)
    {
        if (!CanRedispatch) return null;
        redispatches++;
        // TR5: both calls carry the device's id (a handoff's names its visit on the caught card).
        var device = new FrontRoomsRelayCall(point, 0, FrontRoomsRelayCallCause.Device, true, false, attention, null, deviceId);
        DeviceTriggered?.Invoke(device);
        if (Phase == FrontRoomsRelayDirectorPhase.Fade) SetPhase(FrontRoomsRelayDirectorPhase.Encounter);
        var call = handoff ? new FrontRoomsRelayCall(point, 0, FrontRoomsRelayCallCause.Handoff, true, false, attention, null, deviceId) : device;
        Called?.Invoke(call);
        DispatchRequested?.Invoke(call);
        return call;
    }

    /// <summary>
    /// RELAY 6 (V3b): a device tripped during a chase or a door break is heard only as a noise: it sounds at once
    /// (DeviceTriggered) and is neither dispatched nor queued, and costs no budget. Since V3c (systems design 2026-10-30,
    /// reading 2 changed) the director no longer calls it: such a trip is heard and queued through DeviceTrigger (RELAY 4's
    /// slot, latest trip wins, out at the next Away). Kept as the bare "sound only" step for tools and tests.
    /// </summary>
    public void DeviceHeardOnly(Vector3 point)
    {
        if (!armed) return;
        DeviceTriggered?.Invoke(new FrontRoomsRelayCall(point, 0, FrontRoomsRelayCallCause.Device, true, false, attention));
    }

    public event Action<FrontRoomsRelayDirectorPhase> PhaseChanged;
    /// <summary>Raised at the device, immediately when a readable device is
    /// tripped.  It is separate from Called: placement may still be pending.</summary>
    public event Action<FrontRoomsRelayCall> DeviceTriggered;
    public event Action<FrontRoomsRelayCall> CallQueued;
    public event Action<FrontRoomsRelayCall> Called;
    public event Action<FrontRoomsRelayCall> DispatchRequested;
    public event Action<FrontRoomsRelayCall> PendingDropped;
    public event Action<FrontRoomsRelayCall> SweepRequested;
    public event Action<FrontRoomsRelayAwayReason> SendAwayRequested;
    public event Action Restore;

    public FrontRoomsRelayDirectorPolicy(FrontRoomsRelayDirectorRules source = null, int initialTier = 1)
    {
        rules = (source ?? new FrontRoomsRelayDirectorRules()).Clone();
        tier = rules.ClampTier(initialTier);
        attention = rules.initialAttention;
        Phase = FrontRoomsRelayDirectorPhase.Dormant;
    }

    public void SetTier(int value)
    {
        tier = rules.ClampTier(value);
    }

    /// <summary>Starts the run in the 60 s first-run RELAX window.</summary>
    public void Arm()
    {
        if (armed) return;
        armed = true;
        firstRunGrace = true;
        attention = rules.initialAttention;
        // TR5: a guard with Attention's own reset: nothing can be heard while unarmed and Disarm rests the meter, so it is a no-op today.
        RestMeter();
        pressure = 0f;
        drySpell = 0f;
        relaxRemaining = Mathf.Max(0f, rules.firstRunGraceSeconds);
        SetPhase(FrontRoomsRelayDirectorPhase.Relax);
    }

    /// <summary>
    /// The floor is left (C22: the Relay is parked at the seal), or the run ends: back to Dormant with
    /// nothing carried over but the tier (systems design P2, 10-29: every floor's arrival door counts as its start
    /// door, and Arm at its shut gives the same 60 s RELAX). The pending and queued calls, the recent
    /// disturbances, Attention, Pressure, the clocks, the encounter counters, the stage and sight inputs,
    /// the sanctuary flag and a held first call all go. No event but PhaseChanged (no Restore, no call).
    /// </summary>
    public void Disarm()
    {
        // The guarantee: an encounter perceived before the floor change counts; one cut short unperceived moves nothing.
        if (guarantee && encounterPerceived) unperceived = 0;
        encounterPerceived = false;
        perceivedHow = null;
        armed = false;
        firstRunGrace = false;
        onMap = false;
        inSanctuary = false;
        warningFelt = false;
        almostSeen = false;
        playerPerceivesRelay = false;
        firstCallHeld = false;
        pending = null;
        queuedDevice = false;
        queuedPoint = Vector3.zero;
        queuedDeviceId = null;
        disturbances.Clear();
        lastGainTime = float.NegativeInfinity;
        attention = rules.initialAttention;
        RestMeter();
        pressure = 0f;
        drySpell = 0f;
        relaxRemaining = 0f;
        pendingTime = 0f;
        encounterTime = 0f;
        sustainRemaining = 0f;
        redispatches = 0;
        lockOns = 0;
        currentChaseTime = 0f;
        currentStage = 0;
        SetPhase(FrontRoomsRelayDirectorPhase.Dormant);
    }

    /// <summary>
    /// Floor 1 with a station (A26 M7, C32; plan V3a): hold the floor's first call until the station gate
    /// (the onboarding's gate, Red 2026-10-30: FrontRoomsMapHunter.StationSendDue says Explored or Fallback; Left only for
    /// the tools' -autopilotOnboardOff). While held, BUILD-UP's threshold and the dry
    /// spell never call (Attention still gains and decays; the dry clock pauses), and a device trip sounds at once
    /// (DeviceTriggered) and waits in the queued slot. Lifting the hold while the Relay is Away (RELAX or BUILD-UP)
    /// sends a queued device call at once, so the adapter can report the station take as a device while held and
    /// lift the hold at the gate. Disarm clears it; Arm leaves it as set.
    /// </summary>
    public void HoldFirstCall(bool value)
    {
        if (firstCallHeld == value) return;
        firstCallHeld = value;
        if (value || !armed || !queuedDevice || onMap || pending != null) return;
        if (Phase != FrontRoomsRelayDirectorPhase.Relax && Phase != FrontRoomsRelayDirectorPhase.BuildUp) return;
        // TR5: the queued call keeps its device's id.
        var queued = new FrontRoomsRelayCall(queuedPoint, 0, FrontRoomsRelayCallCause.Device,
            true, true, attention, null, queuedDeviceId);
        queuedDevice = false;
        queuedDeviceId = null;
        BeginPending(queued);
    }

    /// <summary>
    /// V3a: a call that is neither noise nor a device (Gate: floor 1's first call with a station when its gate is due and no
    /// device call is queued; Summon: a tools call). Like a device it leaves RELAX at once; unlike one it never queues: false,
    /// with nothing changed, unless armed, Away (RELAX or BUILD-UP, not on the map), with no call pending and no first call
    /// held. CallQueued as any call that starts pending; Called once placed (ResolvePending).
    /// </summary>
    public bool ForceCall(Vector3 estimate, int errorCells, FrontRoomsRelayCallCause cause, bool explicitCall)
    {
        if (!armed || onMap || pending != null || firstCallHeld) return false;
        if (Phase != FrontRoomsRelayDirectorPhase.Relax && Phase != FrontRoomsRelayDirectorPhase.BuildUp) return false;
        BeginPending(new FrontRoomsRelayCall(estimate, errorCells, cause, explicitCall, false, attention));
        return true;
    }

    /// <summary>
    /// V3a: send the queued device call now, as NotifyAway would, when the Relay is already Away (RELAX or BUILD-UP, no call
    /// pending, no first call held): the slot a PENDING drop fills (DropPending) is otherwise only emptied by the next Away.
    /// False, with nothing changed, when there is none or it cannot go out.
    /// </summary>
    public bool ReleaseQueued()
    {
        if (!armed || !queuedDevice || onMap || pending != null || firstCallHeld) return false;
        if (Phase != FrontRoomsRelayDirectorPhase.Relax && Phase != FrontRoomsRelayDirectorPhase.BuildUp) return false;
        // TR5: the queued call keeps its device's id.
        var queued = new FrontRoomsRelayCall(queuedPoint, 0, FrontRoomsRelayCallCause.Device, true, true, attention, null, queuedDeviceId);
        queuedDevice = false;
        queuedDeviceId = null;
        BeginPending(queued);
        return true;
    }

    public void SetOnMap(bool value)
    {
        onMap = value;
    }

    public void SetSanctuary(bool value)
    {
        inSanctuary = value;
    }

    /// <summary>Advance clocks.  All calls are emitted as commands/events;
    /// no hunter or map object is touched here.</summary>
    public void Tick(float deltaTime)
    {
        if (!armed || deltaTime <= 0f) return;
        var dt = Mathf.Min(deltaTime, 1f);
        now += dt;
        phaseTime += dt;

        PruneDisturbances();

        if (Phase == FrontRoomsRelayDirectorPhase.Relax)
        {
            relaxRemaining = Mathf.Max(0f, relaxRemaining - dt);
            if (relaxRemaining <= 0f)
            {
                firstRunGrace = false;
                drySpell = 0f;
                SetPhase(FrontRoomsRelayDirectorPhase.BuildUp);
            }
            return;
        }

        if (Phase == FrontRoomsRelayDirectorPhase.BuildUp)
        {
            if (!float.IsNegativeInfinity(lastGainTime) && now - lastGainTime >= 3f)
            {
                attention = Mathf.Max(0f, attention - rules.At(rules.attentionDecay, tier, 0f) * dt);
                // TR5: decayed back to its resting value the meter has rested: what was heard before no longer counts.
                if (attention <= rules.initialAttention) RestMeter();
            }

            if (!inSanctuary && !firstCallHeld)
            {
                drySpell += dt;
                // A97 item 8: the learning window's shorter dry spell while it is open (DrySpellLimit).
                var dryLimit = DrySpellLimit;
                if (drySpell >= dryLimit) RequestSweep();
            }

            if (attention >= rules.At(rules.callThreshold, tier, 60f))
                RequestAttentionCall();
            return;
        }

        if (Phase == FrontRoomsRelayDirectorPhase.Pending)
        {
            pendingTime += dt;
            if (pendingTime > rules.pendingTimeoutSeconds)
                DropPending();
            return;
        }

        if (Phase == FrontRoomsRelayDirectorPhase.Encounter || Phase == FrontRoomsRelayDirectorPhase.Sustain)
        {
            encounterTime += dt;
            AddPressure(dt);
            if (Phase == FrontRoomsRelayDirectorPhase.Encounter)
            {
                var peak = rules.At(rules.peakThreshold, tier, 100f);
                var cap = rules.At(rules.onMapCap, tier, 75f);
                if (pressure >= peak || encounterTime >= cap)
                    EnterSustain();
            }
            else
            {
                sustainRemaining = Mathf.Max(0f, sustainRemaining - dt);
                if (sustainRemaining <= 0f) EnterFade();
            }
            if (currentChaseTime > 0f)
            {
                currentChaseTime += dt;
#if FRONTROOMS_RELAY_V2
                // V4b (ruled 2026-10-30, RELAY 4): a lock-on counts toward lockOnCap only once its chase has lasted 5 s.
                if (!lockOnCounted && currentChaseTime >= LockOnCountSeconds)
                {
                    lockOnCounted = true;
                    lockOns++;
                }
#endif
                if (currentChaseTime >= rules.At(rules.chaseCap, tier, 25f))
                    EnterFade(FrontRoomsRelayAwayReason.Timeout);
            }
            return;
        }

        if (Phase == FrontRoomsRelayDirectorPhase.Fade)
        {
            // The hunter owns the actual exit.  We only keep the phase stable
            // until NotifyAway is received, preventing a second call.
            return;
        }
    }

    public void Disturb(FrontRoomsRelayDisturbanceKind kind, Vector3 point,
        FrontRoomsRelayDisturbanceSource source = FrontRoomsRelayDisturbanceSource.Player,
        bool sanctuary = false)
    {
        if (!armed || source != FrontRoomsRelayDisturbanceSource.Player) return;
        // Attention is a BUILD-UP clock.  It is frozen in RELAX, PENDING and
        // every on-map phase while the hunter's own ears are authoritative.
        if (Phase != FrontRoomsRelayDirectorPhase.BuildUp || onMap) return;

        var gain = Gain(kind);
        if (sanctuary || inSanctuary) gain = 0f;
        if (gain <= 0f) return;

        var before = attention;
        attention = Mathf.Clamp(attention + gain, 0f, rules.maxAttention);
        lastGainTime = now;
        // TR5: what this kind really added since the meter last rested (LoudestSinceRest).
        NoteRestGain(kind, attention - before);
        disturbances.Add(new Disturbance { point = point, weight = gain, errorCells = ErrorCells(kind), time = now });
        if (Phase == FrontRoomsRelayDirectorPhase.BuildUp && attention >= rules.At(rules.callThreshold, tier, 60f))
            RequestAttentionCall();
    }

    /// <summary>Readable devices bypass RELAX, but cannot create a second
    /// dispatch while the hunter is on the map or withdrawing.  One queued
    /// slot is kept and the latest trip wins.</summary>
    public bool DeviceTrigger(Vector3 point, string deviceId = null)
    {
        if (!armed) return false;
        // TR5: the call carries the device's id, pending or queued.
        var call = new FrontRoomsRelayCall(point, 0, FrontRoomsRelayCallCause.Device,
            true, false, attention, null, deviceId);
        DeviceTriggered?.Invoke(call);
        if (!onMap && !firstCallHeld && Phase != FrontRoomsRelayDirectorPhase.Pending && Phase != FrontRoomsRelayDirectorPhase.Fade)
        {
            BeginPending(call);
            return true;
        }

        queuedDevice = true;
        queuedPoint = point;
        queuedDeviceId = deviceId;
        CallQueued?.Invoke(new FrontRoomsRelayCall(point, 0, FrontRoomsRelayCallCause.Device,
            true, true, attention, null, deviceId));
        return false;
    }

    /// <summary>Called by the map-owned Arrive solver after a valid candidate
    /// exists.  A false result leaves the request pending for another retry.</summary>
    public bool ResolvePending(bool accepted, Vector3 estimate = default(Vector3), int errorCells = 0)
    {
        if (Phase != FrontRoomsRelayDirectorPhase.Pending || pending == null) return false;
        if (!accepted) return false;

        var call = pending;
        // TR5: At keeps the call's loudest kind and device id.
        if (estimate != default(Vector3))
            call = call.At(estimate, errorCells);
        pending = null;
        pendingTime = 0f;
        drySpell = 0f;
        SetPhase(FrontRoomsRelayDirectorPhase.Encounter);
        encounterTime = 0f;
        redispatches += call.Cause == FrontRoomsRelayCallCause.Handoff ? 1 : 0;
        Called?.Invoke(call);
        DispatchRequested?.Invoke(call);
        if (call.Cause == FrontRoomsRelayCallCause.Sweep) SweepRequested?.Invoke(call);
        return true;
    }

    public void NotifyStage(int stage)
    {
        if (!armed || !onMap) return;
        currentStage = Mathf.Clamp(stage, 0, 3);
        if (currentStage >= 1) warningFelt = true;
    }

    /// <summary>
    /// Pressure's sight input (RELAY 8, amended 10-14): FrontRoomsMapHunter's PlayerPerceivesRelay
    /// (PlayerSeesRelay on the reference frustum and RelayLit), never SeesPlayer or the device's own
    /// RelayOnScreen. Feeds "you see it" +4/s, and lets "almost" +5/s count outside stage 2.
    /// </summary>
    public void NotifyPlayerPerceivesRelay(bool value)
    {
        playerPerceivesRelay = value;
    }

    public void NotifyAlmostSeen(bool value)
    {
        almostSeen = value;
    }

#if FRONTROOMS_RELAY_V2
    /// <summary>A lock-on counts toward lockOnCap only once its chase has lasted this long (RELAY 4, ruled 2026-10-30).</summary>
    public const float LockOnCountSeconds = 5f;

    /// <summary>Lock-ons counted this encounter (chases of LockOnCountSeconds or more).</summary>
    public int LockOnsCounted => lockOns;

    /// <summary>V4b: TargetAcquired fired (at the fill, before the hold): Pressure +15 once. The chase's clock starts with NotifyChaseStarted.</summary>
    public void NotifyTargetAcquired()
    {
        if (!armed || !onMap || (Phase != FrontRoomsRelayDirectorPhase.Encounter
            && Phase != FrontRoomsRelayDirectorPhase.Sustain)) return;
        warningFelt = true;
        pressure = Mathf.Min(rules.At(rules.peakThreshold, tier, 100f), pressure + 15f);
    }

    /// <summary>V4b: StateChanged(Chase): Pressure's +6/s, the chaseCap clock and the 5 s count start.</summary>
    public void NotifyChaseStarted()
    {
        if (!armed || !onMap || (Phase != FrontRoomsRelayDirectorPhase.Encounter
            && Phase != FrontRoomsRelayDirectorPhase.Sustain)) return;
        lockOnCounted = false;
        currentChaseTime = 0.0001f;
    }

    /// <summary>RELAY 11: the one cautious look on the way out counts toward lockOnCap. The way out is FADE from the give-up beat on, so no phase test: the count outlives a re-dispatch from that beat.</summary>
    public void NotifyWayOutLook()
    {
        if (!armed || !onMap) return;
        lockOns++;
    }

    /// <summary>The chase ended: RELAY 4, lock-ons at lockOnCap (chases of 5 s or more) go to FADE after that chase.</summary>
    public void NotifyChaseEnded()
    {
        currentChaseTime = 0f;
        lockOnCounted = false;
        if (lockOns >= rules.At(rules.lockOnCap, tier, 2)
            && (Phase == FrontRoomsRelayDirectorPhase.Encounter || Phase == FrontRoomsRelayDirectorPhase.Sustain)) EnterFade();
    }
#else
    public void NotifyTargetAcquired()
    {
        if (!armed || !onMap || (Phase != FrontRoomsRelayDirectorPhase.Encounter
            && Phase != FrontRoomsRelayDirectorPhase.Sustain)) return;
        warningFelt = true;
        pressure = Mathf.Min(rules.At(rules.peakThreshold, tier, 100f), pressure + 15f);
        lockOns++;
        currentChaseTime = 0.0001f;
        var cap = rules.At(rules.lockOnCap, tier, 2);
        if (lockOns >= cap) EnterFade();
    }

    public void NotifyChaseEnded()
    {
        currentChaseTime = 0f;
    }
#endif

    public bool RequestHandoff(Vector3 estimate, int errorCells = 0)
    {
        if (!armed || !onMap || Phase != FrontRoomsRelayDirectorPhase.Encounter ||
            currentStage != 0 || redispatches >= rules.At(rules.redispatchBudget, tier, 1)) return false;
        var call = new FrontRoomsRelayCall(estimate, errorCells, FrontRoomsRelayCallCause.Handoff,
            true, false, attention);
        redispatches++;
        Called?.Invoke(call);
        DispatchRequested?.Invoke(call);
        return true;
    }

    public void NotifyGaveUp()
    {
        if (!armed || (Phase != FrontRoomsRelayDirectorPhase.Encounter && Phase != FrontRoomsRelayDirectorPhase.Fade)) return;
        EnterFade(FrontRoomsRelayAwayReason.GiveUp);
    }

    /// <summary>Completes Withdraw.  This is the only transition that starts
    /// RELAX and the only place that emits RESTORE.</summary>
    public void NotifyAway(FrontRoomsRelayAwayReason reason)
    {
        if (!armed) return;
        onMap = false;
        var shouldRestore = warningFelt;
        warningFelt = false;
        currentStage = 0;
        almostSeen = false;
        playerPerceivesRelay = false;
        pressure = 0f;
        encounterTime = 0f;
        sustainRemaining = 0f;
        lockOns = 0;
        redispatches = 0;
        currentChaseTime = 0f;
        attention = rules.initialAttention;
        RestMeter();
        drySpell = 0f;
        // The guarantee (12-17): an encounter nothing of which was perceived moves the next sweep nearer and owes no RELAX.
        var perceived = encounterPerceived;
        encounterPerceived = false;
        perceivedHow = null;
        var skipRelax = StepGuarantee(perceived, true);
        relaxRemaining = skipRelax ? 0f : rules.At(rules.relaxSeconds, tier, 100f);
        if (reason == FrontRoomsRelayAwayReason.UnbuiltCell)
            relaxRemaining *= .5f;
        SetPhase(skipRelax ? FrontRoomsRelayDirectorPhase.BuildUp : FrontRoomsRelayDirectorPhase.Relax);
        if (shouldRestore) Restore?.Invoke();

        // A held first call keeps it queued until HoldFirstCall(false).
        if (queuedDevice && !firstCallHeld)
        {
            // TR5: the queued call keeps its device's id.
            var queued = new FrontRoomsRelayCall(queuedPoint, 0, FrontRoomsRelayCallCause.Device,
                true, true, attention, null, queuedDeviceId);
            queuedDevice = false;
            queuedDeviceId = null;
            // Device calls are allowed to leave RELAX immediately.  The
            // player still gets the CALLED event, rather than a silent wake.
        BeginPending(queued);
        }
    }

    void RequestAttentionCall()
    {
        if (Phase != FrontRoomsRelayDirectorPhase.BuildUp || onMap || pending != null || firstCallHeld) return;
        var estimate = EstimateRecent(out var error);
        // TR5: the call carries the kind that added most to the meter since it last rested.
        BeginPending(new FrontRoomsRelayCall(estimate, error, FrontRoomsRelayCallCause.Attention,
            false, false, attention, LoudestSinceRest, null));
    }

    void RequestSweep()
    {
        if (Phase != FrontRoomsRelayDirectorPhase.BuildUp || onMap || pending != null || firstCallHeld) return;
        drySpell = 0f;
        var estimate = EstimateRecent(out var ignored);
        BeginPending(new FrontRoomsRelayCall(estimate, 0, FrontRoomsRelayCallCause.Sweep,
            false, false, attention));
    }

    void BeginPending(FrontRoomsRelayCall call)
    {
        pending = call;
        pendingTime = 0f;
        SetPhase(FrontRoomsRelayDirectorPhase.Pending);
        CallQueued?.Invoke(call);
    }

    void DropPending()
    {
        if (pending == null) return;
        var dropped = pending;
        pending = null;
        pendingTime = 0f;
        attention = Mathf.Max(0f, rules.At(rules.callThreshold, tier, 60f) - rules.pendingDropAttention);
        SetPhase(FrontRoomsRelayDirectorPhase.BuildUp);
        PendingDropped?.Invoke(dropped);
        // The guarantee (12-17): a sweep that never came is another quiet stretch: the next one nearer.
        if (dropped.Cause == FrontRoomsRelayCallCause.Sweep) StepGuarantee(false, false);
        if (dropped.Cause == FrontRoomsRelayCallCause.Device)
        {
            queuedDevice = true;
            queuedPoint = dropped.Estimate;
            // TR5: the slot holds the dropped call again, its device's id with its point.
            queuedDeviceId = dropped.DeviceId;
        }
    }

    void EnterSustain()
    {
        if (Phase != FrontRoomsRelayDirectorPhase.Encounter) return;
        sustainRemaining = Mathf.Max(0f, rules.sustainSeconds);
        SetPhase(FrontRoomsRelayDirectorPhase.Sustain);
    }

    void EnterFade(FrontRoomsRelayAwayReason reason = FrontRoomsRelayAwayReason.Timeout)
    {
        if (Phase == FrontRoomsRelayDirectorPhase.Fade) return;
        fadeReason = reason;
        SetPhase(FrontRoomsRelayDirectorPhase.Fade);
        SendAwayRequested?.Invoke(reason);
    }

    void SetPhase(FrontRoomsRelayDirectorPhase next)
    {
        if (Phase == next) return;
        Phase = next;
        phaseTime = 0f;
        PhaseChanged?.Invoke(next);
    }

    void AddPressure(float dt)
    {
#if FRONTROOMS_RELAY_V2
        // RELAY 4 as written (ruled 2026-10-30): the highest applicable rate, never the sum; a chase adds +6/s.
        var rate = currentStage >= 2 ? 2.5f : currentStage == 1 ? 1f : 0f;
        if (playerPerceivesRelay) rate = Mathf.Max(rate, 4f);
        if (almostSeen && (currentStage >= 2 || playerPerceivesRelay)) rate = Mathf.Max(rate, 5f);
        if (currentChaseTime > 0f) rate = Mathf.Max(rate, 6f);
        pressure += rate * dt;
#else
        if (currentStage >= 2) pressure += 2.5f * dt;
        else if (currentStage == 1) pressure += 1f * dt;
        if (playerPerceivesRelay) pressure += 4f * dt;
        if (almostSeen && (currentStage >= 2 || playerPerceivesRelay)) pressure += 5f * dt;
#endif
        pressure = Mathf.Min(rules.At(rules.peakThreshold, tier, 100f), pressure);
    }

    float Gain(FrontRoomsRelayDisturbanceKind kind)
    {
        switch (kind)
        {
            case FrontRoomsRelayDisturbanceKind.Sprint: return 3f;
            case FrontRoomsRelayDisturbanceKind.EaseDoor:
            case FrontRoomsRelayDisturbanceKind.Unlock:
            case FrontRoomsRelayDisturbanceKind.Rattle:
            case FrontRoomsRelayDisturbanceKind.PhoneDock:
            case FrontRoomsRelayDisturbanceKind.PhoneBeep: return 1f;
            case FrontRoomsRelayDisturbanceKind.Barge: return 8f;
            case FrontRoomsRelayDisturbanceKind.Slam: return 12f;
            case FrontRoomsRelayDisturbanceKind.Pry: return 8f;
            default: return 0f;
        }
    }

    int ErrorCells(FrontRoomsRelayDisturbanceKind kind)
    {
        switch (kind)
        {
            case FrontRoomsRelayDisturbanceKind.Sprint: return 2;
            case FrontRoomsRelayDisturbanceKind.EaseDoor:
            case FrontRoomsRelayDisturbanceKind.Unlock:
            case FrontRoomsRelayDisturbanceKind.Rattle:
            case FrontRoomsRelayDisturbanceKind.Barge:
            case FrontRoomsRelayDisturbanceKind.Slam:
            case FrontRoomsRelayDisturbanceKind.Pry:
            case FrontRoomsRelayDisturbanceKind.PhoneDock:
            case FrontRoomsRelayDisturbanceKind.PhoneBeep: return 1;
            default: return 0;
        }
    }

    Vector3 EstimateRecent(out int errorCells)
    {
        PruneDisturbances();
        var sum = Vector3.zero;
        var total = 0f;
        errorCells = 0;
        for (var i = 0; i < disturbances.Count; i++)
        {
            var d = disturbances[i];
            sum += d.point * d.weight;
            total += d.weight;
            errorCells = Mathf.Max(errorCells, d.errorCells);
        }
        return total > 0f ? sum / total : Vector3.zero;
    }

    void PruneDisturbances()
    {
        for (var i = disturbances.Count - 1; i >= 0; i--)
            if (now - disturbances[i].time > 10f) disturbances.RemoveAt(i);
    }

    // TR5: a gain that really added to the meter, under its kind (LoudestSinceRest).
    void NoteRestGain(FrontRoomsRelayDisturbanceKind kind, float added)
    {
        var i = (int)kind;
        if (added <= 0f || i < 0 || i >= restGain.Length) return;
        restGain[i] += added;
        restOrder[i] = ++restClock;
        restHeard = true;
    }

    // TR5: the meter rested (LoudestSinceRest): nothing heard before counts.
    void RestMeter()
    {
        if (!restHeard) return;
        Array.Clear(restGain, 0, restGain.Length);
        Array.Clear(restOrder, 0, restOrder.Length);
        restHeard = false;
    }

    // TR5: one slot per disturbance kind (the enum is append only).
    static int KindSlotCount()
    {
        var max = 0;
        foreach (FrontRoomsRelayDisturbanceKind kind in Enum.GetValues(typeof(FrontRoomsRelayDisturbanceKind)))
            max = Mathf.Max(max, (int)kind);
        return max + 1;
    }
}
