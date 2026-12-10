using System;
using System.Collections.Generic;
using UnityEngine;

/// <summary>
/// The lamp spec's telemetry (Documentation/research/relay_pursuit/50_lamp_territory.md section 6 item 3 and section 7,
/// 2026-12-09; definitions by the system design line). Rows:
/// - "stage": each change of the Relay's warning stage, with W (FrontRoomsMapHunter.WarningDistance) and the flat metres;
/// - "seen": the player starts or stops seeing the Relay (FrontRoomsMapHunter.PlayerSeesRelay, with RelayLit and metres;
///   both refresh at 10 Hz and have no events, so they are polled each frame; rows at most two a second);
/// - "lock-on": each lock-on (FrontRoomsMapHunter.TargetAcquired, v2 only): sight or touch, metres, the G3 runs;
/// - "probe": the player's response at each W1 burst's onset and +1, +2, +3 s, and at random control onsets
///   (speed, yaw change since the onset, pitch, gait, phone raised, in the room set);
/// - "fair catch": at each catch, the fair-catch test and which part failed;
/// - later "shed" / "relit", when the circuits (FrontRoomsTerritoryLamps) exist.
/// Trace columns lamps_lit, lamps_dim and lamp_mean: the lamps within 8 m of the player's cell
/// (FrontRoomsMapWorld.LampLevel, LampBaseLevel, LampModeOf): lit at level 0.15 or more (RelayLitLevel), not dipped and
/// not Failing, Dead, Dim or Off; every other lamp is dim. lamp_mean is their mean level (0 dark, 1 full).
/// run.json gains "danger" (seconds in danger, "near, unwarned", the Relay seen lit), "probes" and "catches".
/// A danger sample: warning stage 1 or more, or a lock-on or chase in progress (later: the player's cell in a shed circuit).
/// A fair catch: the lock-on that began the fatal chase met G3 (3 s continuous stage 1, then 1 s stage 2), the encounter
/// had a burst, and the Relay was on screen and lit for at least 1.0 s in the 5 s before the catch.
/// Game-time clock (gameT): pauses and the caught card do not count. ASCII; no tuples.
/// </summary>
public static partial class FrontRoomsRunLog
{
    const int ProbeSteps = 4;                 // +0, +1, +2, +3 s
    const float ProbeStepSeconds = 1f;
    const float ControlGapMin = 20f, ControlGapMax = 40f;
    const float ControlClearSeconds = 4f;     // a control onset needs no burst in the 4 s before it
    const float FairSeenWindow = 5f, FairSeenNeed = 1f, G3Stage1 = 3f, G3Stage2 = 1f;
    const float NearUnwarnedMetres = 30f;

    sealed class Probe
    {
        public bool burst, contaminated;
        public int n, step;
        public float onsetT, onsetYaw, nextT;
        public Vector3 centre;
        public HashSet<long> roomSet;
    }

    struct StageMark { public float t; public int stage; }
    struct Span { public float a, b; }

    static readonly List<Probe> probes = new List<Probe>(16);
    static readonly List<StageMark> stageMarks = new List<StageMark>(64);
    static readonly List<Span> seenSpans = new List<Span>(32);
    static readonly List<object> catchesDone = new List<object>();
    static System.Random probeRng = new System.Random(1);
    static float nextControlT, lastBurstT = -100f, encounterStartT = -1f, lockOnT = -1f, lockOnMetres = -1f;
    static float seenStartT, dangerS, nearUnwarnedS;
    static int stageNow, burstN, controlN, encounterBursts;
    static bool lockOnTouch, seeingNow, seeingLit, seenHook, lockOnHooked, lockOnG3Known;
    static float lockOnS1, lockOnS2, seenLitTotal, lastSeenRowT = -10f, inViewStartT;
    static bool rowSees, rowLit;
    static float sLampMean = -1f;
    static int sLampsLit = -1, sLampsDim = -1;
    static readonly List<FrontRooms.Map.GridCoord> roomBuf = new List<FrontRooms.Map.GridCoord>(64);

    static void ResetRelaySummary()
    {
        probes.Clear();
        stageMarks.Clear();
        seenSpans.Clear();
        catchesDone.Clear();
        probeRng = new System.Random(RunId.GetHashCode());
        nextControlT = gameT + NextControlGap();
        lastBurstT = -100f;
        encounterStartT = lockOnT = lockOnMetres = -1f;
        dangerS = nearUnwarnedS = 0f;
        burstN = controlN = encounterBursts = 0;
        lockOnTouch = seeingNow = seeingLit = lockOnG3Known = false;
        lockOnS1 = lockOnS2 = seenLitTotal = inViewStartT = 0f;
        lastSeenRowT = -10f;
        rowSees = rowLit = false;
        stageNow = WarnStage();
        stageMarks.Add(new StageMark { t = gameT, stage = stageNow });
        if (stageNow > 0) encounterStartT = gameT;
    }

    static float NextControlGap() => ControlGapMin + (float)probeRng.NextDouble() * (ControlGapMax - ControlGapMin);

    // ---------- stage ----------

    /// <summary>The Relay's warning stage changed (FrontRoomsMapHunter.WarnStageChanged).</summary>
    static void OnStage(int stage)
    {
        float w = RelayWarnMetres();
        Row("stage", stage.ToString(Inv) + (float.IsNaN(w) ? "" : ", W " + w.ToString("0.0", Inv) + " m") + ", relay " + F1(RelayMetres()) + " m");
        if (stageNow == 0 && stage > 0) { encounterStartT = gameT; encounterBursts = 0; }
        stageNow = stage;
        stageMarks.Add(new StageMark { t = gameT, stage = stage });
        if (stageMarks.Count > 60) stageMarks.RemoveRange(0, stageMarks.Count - 60);
    }

    /// <summary>G3's two runs ending at T, as the hunter counts them (WarnRunSeconds, WarnStage2RunSeconds): s1 the unbroken
    /// time at stage 1 or more, s2 the unbroken time at stage 2. Used when no lock-on reported the hunter's own values.</summary>
    static void G3At(float T, out float s1, out float s2)
    {
        s1 = s2 = 0f;
        int i = stageMarks.Count - 1;
        while (i >= 0 && stageMarks[i].t > T) i--;
        float end = T;
        for (int j = i; j >= 0 && stageMarks[j].stage >= 2; j--) { s2 += end - stageMarks[j].t; end = stageMarks[j].t; }
        end = T;
        for (int j = i; j >= 0 && stageMarks[j].stage >= 1; j--) { s1 += end - stageMarks[j].t; end = stageMarks[j].t; }
    }

    /// <summary>A lock-on began (the start of a chase). touch: the Relay found the player by contact, not by sight.</summary>
    static void NoteLockOn(bool touch, float metres)
    {
        lockOnT = gameT;
        lockOnTouch = touch;
        lockOnMetres = metres;
    }

    // ---------- seen ----------

    /// <summary>Called every frame with the hunter's current answer (when it exposes one): rows on each edge.</summary>
    static void SeenTick(bool sees, bool lit)
    {
        seenHook = true;
        if (sees != seeingNow || lit != seeingLit)
        {
            // The spans (for the fair-catch test and relay_seen_lit_s) follow every edge exactly.
            CloseSeenSpan();
            if (sees && !seeingNow) inViewStartT = gameT;
            seenStartT = gameT;
            seeingNow = sees;
            seeingLit = lit;
        }
        // The rows follow the latest state at most twice a second, so a short glimpse is never left open.
        if ((seeingNow != rowSees || seeingLit != rowLit) && gameT - lastSeenRowT >= 0.5f) WriteSeenRow();
    }

    static void WriteSeenRow()
    {
        lastSeenRowT = gameT;
        string where = "lit " + (seeingLit ? "yes" : "no") + ", " + F1(RelayMetres()) + " m";
        if (seeingNow && !rowSees) Row("seen", "relay on, " + where);
        else if (!seeingNow && rowSees) Row("seen end", "relay after " + (gameT - inViewStartT).ToString("0.0", Inv) + " s, " + where);
        else Row("seen", "relay " + where);
        rowSees = seeingNow;
        rowLit = seeingLit;
    }

    static void CloseSeenSpan()
    {
        if (seeingNow && seeingLit && gameT > seenStartT)
        {
            seenLitTotal += gameT - seenStartT;
            seenSpans.Add(new Span { a = seenStartT, b = gameT });
            if (seenSpans.Count > 30) seenSpans.RemoveRange(0, seenSpans.Count - 30);
        }
    }

    /// <summary>Seconds the Relay was on screen and lit within [a, b]; NaN when the hunter exposes no sight state.</summary>
    static float SeenLitWithin(float a, float b)
    {
        if (!seenHook) return float.NaN;
        float total = 0f;
        for (int i = 0; i < seenSpans.Count; i++)
            total += Mathf.Max(0f, Mathf.Min(b, seenSpans[i].b) - Mathf.Max(a, seenSpans[i].a));
        if (seeingNow && seeingLit) total += Mathf.Max(0f, b - Mathf.Max(a, seenStartT));
        return total;
    }

    // ---------- probes ----------

    /// <summary>A W1 burst's onset: probes at +0..+3 s; a control still running is marked contaminated.</summary>
    static void ProbeBurst(Vector3 centre)
    {
        lastBurstT = gameT;
        burstN++;
        encounterBursts++;
        for (int i = 0; i < probes.Count; i++) if (!probes[i].burst) probes[i].contaminated = true;
        StartProbe(true, burstN, centre);
    }

    static void StartProbe(bool burst, int n, Vector3 centre)
    {
        if (probes.Count >= 12) return;
        probes.Add(new Probe { burst = burst, n = n, step = 0, onsetT = gameT, nextT = gameT, onsetYaw = CamYaw(), centre = centre, roomSet = RoomSetNow() });
    }

    /// <summary>Every frame while a run is open: due probe rows, new control onsets, the hunter's sight state.</summary>
    static void RelayTick()
    {
        if (!paused && !caughtRowWritten && gameT >= nextControlT)
        {
            nextControlT = gameT + NextControlGap();
            if (gameT - lastBurstT >= ControlClearSeconds)
            {
                controlN++;
                StartProbe(false, controlN, player != null ? player.position : Vector3.zero);
            }
        }
        for (int i = probes.Count - 1; i >= 0; i--)
        {
            var p = probes[i];
            if (gameT < p.nextT) continue;
            WriteProbe(p);
            p.step++;
            p.nextT = p.onsetT + p.step * ProbeStepSeconds;
            if (p.step >= ProbeSteps) probes.RemoveAt(i);
        }
        bool sees, lit;
        if (RelaySight(out sees, out lit)) SeenTick(sees, lit);
    }

    static void WriteProbe(Probe p)
    {
        float yaw = CamYaw();
        float turn = float.IsNaN(yaw) || float.IsNaN(p.onsetYaw) ? float.NaN : Mathf.Abs(Mathf.DeltaAngle(p.onsetYaw, yaw));
        string roomSet = InRoomSetText(p);
        Row("probe", (p.burst ? "burst " : "control ") + p.n.ToString(Inv) + " +" + p.step.ToString(Inv) + " s"
            + "; speed " + F1(sSpeed) + "; yaw change " + (float.IsNaN(turn) ? "" : Mathf.RoundToInt(turn).ToString(Inv))
            + "; pitch " + (cam != null ? Mathf.RoundToInt(-Mathf.DeltaAngle(0f, cam.transform.eulerAngles.x)).ToString(Inv) : "")
            + "; gait " + GaitCode() + "; phone " + PhoneState().ToString(Inv) + "; room set " + roomSet
            + (p.contaminated ? "; contaminated" : ""));
    }

    static float CamYaw() => cam != null ? cam.transform.eulerAngles.y : float.NaN;

    // ---------- danger ----------

    /// <summary>A danger sample (section 7): stage 1 or more, or a lock-on or chase in progress.</summary>
    static bool IsDanger() => WarnStage() >= 1 || RelayLocked() || (relay != null && relay.InChase);

    static bool RelayLocked()
    {
#if FRONTROOMS_RELAY_V2
        return relay != null && relay.LockedOn;
#else
        return false;
#endif
    }

    static void RelayAccumulate(float window)
    {
        if (IsDanger()) dangerS += window;
        else
        {
            float m = RelayMetres();
            if (m >= 0f && m <= NearUnwarnedMetres) nearUnwarnedS += window;
        }
    }

    // ---------- the catch ----------

    /// <summary>The fair-catch test at a catch: a row and a run.json entry.</summary>
    static void EvaluateCatch()
    {
        float T = gameT;
        bool haveLock = lockOnT >= 0f && lockOnT <= T;
        float s1, s2;
        if (haveLock && lockOnG3Known) { s1 = lockOnS1; s2 = lockOnS2; }
        else G3At(haveLock ? lockOnT : T, out s1, out s2);
        bool g3 = s1 + 1e-4f >= G3Stage1 && s2 + 1e-4f >= G3Stage2;
        bool burst = encounterBursts > 0;
        float seen = SeenLitWithin(T - FairSeenWindow, T);
        bool seenKnown = !float.IsNaN(seen);
        bool seenOk = seenKnown && seen >= FairSeenNeed;
        var failed = new List<object>();
        if (!g3) failed.Add("no warning");
        if (!burst) failed.Add("no burst");
        if (seenKnown && !seenOk) failed.Add("never seen");
        string verdict = failed.Count > 0 ? "no" : seenKnown ? "yes" : "unknown";
        Row("fair catch", verdict + "; g3 stage 1 " + s1.ToString("0.0", Inv) + " s, stage 2 " + s2.ToString("0.0", Inv) + " s"
            + (haveLock ? "" : " (no lock-on seen: measured at the catch)") + (lockOnTouch ? ", touch lock-on" : "")
            + "; bursts in the encounter " + encounterBursts.ToString(Inv)
            + "; seen lit " + (seenKnown ? seen.ToString("0.0", Inv) + " s" : "unknown")
            + (failed.Count > 0 ? "; failed: " + string.Join(", ", failed.ConvertAll(o => (string)o).ToArray()) : ""));
        var d = new Dictionary<string, object>();
        d["t"] = R1(T);
        d["floor"] = floor;
        d["fair"] = verdict;
        d["failed"] = failed;
        d["g3"] = g3;
        d["stage1_s"] = R1(s1);
        d["stage2_s"] = R1(s2);
        d["lock_on_seen"] = haveLock;
        d["touch"] = lockOnTouch;
        d["lock_on_metres"] = lockOnMetres >= 0f ? (object)R1(lockOnMetres) : null;
        d["bursts_in_encounter"] = encounterBursts;
        d["seen_lit_s"] = seenKnown ? (object)R1(seen) : null;
        d["g3_source"] = haveLock && lockOnG3Known ? "hunter" : "log";
        catchesDone.Add(d);
    }

    static Dictionary<string, object> DangerBlock()
    {
        var d = new Dictionary<string, object>();
        d["danger_s"] = R1(dangerS);
        d["near_unwarned_s"] = R1(nearUnwarnedS);
        float seenNow = seeingNow && seeingLit ? gameT - seenStartT : 0f;
        d["relay_seen_lit_s"] = seenHook ? (object)R1(seenLitTotal + seenNow) : null;
        return d;
    }

    static Dictionary<string, object> ProbesBlock()
    {
        var d = new Dictionary<string, object>();
        d["bursts"] = burstN;
        d["controls"] = controlN;
        return d;
    }

    // ---------- what the hunter exposes (filled in from the scouts' map of public hooks) ----------

    /// <summary>W: min(route metres, 3 x straight metres), the distance the stages are judged by; NaN off the map.</summary>
    static float RelayWarnMetres()
    {
        if (relay == null) return float.NaN;
        float w = relay.WarningDistance;
        return float.IsInfinity(w) || float.IsNaN(w) ? float.NaN : w;
    }

    /// <summary>The hunter's own sight answer (10 Hz): the Relay in the player's view, and lit.</summary>
    static bool RelaySight(out bool sees, out bool lit)
    {
        sees = lit = false;
        if (relay == null) return false;
        sees = relay.PlayerSeesRelay;
        lit = relay.RelayLit;
        return true;
    }

#if FRONTROOMS_RELAY_V2
    static void HookRelayLamp(FrontRoomsMapHunter h)
    {
        if (h == null) return;
        h.TargetAcquired += OnTargetAcquired;
        lockOnHooked = true;
    }

    static void UnhookRelayLamp(FrontRoomsMapHunter h)
    {
        if (h != null) h.TargetAcquired -= OnTargetAcquired;
    }

    /// <summary>The lock-on (TargetAcquired): the hunter has written LastLockOn* just before.</summary>
    static void OnTargetAcquired(Vector3 feet)
    {
        if (!Running || relay == null) return;
        NoteLockOn(relay.LastLockOnTouch, relay.LastLockOnMetres);
        lockOns++;
        lockOnS1 = relay.LastLockOnStage1Seconds;
        lockOnS2 = relay.LastLockOnStage2Seconds;
        lockOnG3Known = true;
        Row("lock-on", (relay.LastLockOnTouch ? "touch" : "sight") + ", " + F1(relay.LastLockOnMetres) + " m, stage "
            + relay.LastLockOnStage.ToString(Inv) + ", G3 runs " + lockOnS1.ToString("0.0", Inv) + " / " + lockOnS2.ToString("0.0", Inv)
            + " s, hold " + relay.LastLockOnHoldSeconds.ToString("0.00", Inv) + " s" + (relay.LastLockOnReacquired ? ", again" : ""));
    }
#else
    static void HookRelayLamp(FrontRoomsMapHunter h) { }
    static void UnhookRelayLamp(FrontRoomsMapHunter h) { }
#endif

    /// <summary>The room set of the player's cell now (FrontRoomsWayfinding.RoomSet, as the bursts use it).</summary>
    static HashSet<long> RoomSetNow()
    {
        if (world == null || player == null) return null;
        try
        {
            roomBuf.Clear();
            FrontRoomsWayfinding.RoomSet(world, world.CellOf(player.position), roomBuf);
            if (roomBuf.Count == 0) return null;
            var set = new HashSet<long>();
            for (int i = 0; i < roomBuf.Count; i++) set.Add(((long)roomBuf[i].x << 32) ^ (uint)roomBuf[i].y);
            return set;
        }
        catch (Exception e) { Fail("room set", e); return null; }
    }

    /// <summary>Whether the player's cell is still in the burst's room set: "1", "0", or "" when unknown.</summary>
    static string InRoomSetText(Probe p)
    {
        if (p.roomSet == null || world == null || player == null) return "";
        var c = world.CellOf(player.position);
        return p.roomSet.Contains(((long)c.x << 32) ^ (uint)c.y) ? "1" : "0";
    }

    // ---------- lamps round the player ----------

    static void RegisterLampColumns()
    {
        Column("lamps_lit", () => sLampsLit >= 0 ? sLampsLit.ToString(Inv) : "");
        Column("lamps_dim", () => sLampsDim >= 0 ? sLampsDim.ToString(Inv) : "");
        Column("lamp_mean", () => sLampMean >= 0f ? sLampMean.ToString("0.00", Inv) : "");
    }

    /// <summary>Once a sample: the lamps whose cells lie within 8 m of the player's cell (3 m cells: dx^2 + dy^2 <= 7).
    /// Lit: level 0.15 or more (RelayLitLevel), not dipped, and not a Failing, Dead, Dim or Off lamp; every other lamp is dim.</summary>
    static void SampleLamps()
    {
        sLampsLit = sLampsDim = -1;
        sLampMean = -1f;
        if (world == null || player == null) return;
        try
        {
            var c = world.CellOf(player.position);
            int lit = 0, dim = 0, n = 0;
            float sum = 0f;
            for (int dx = -2; dx <= 2; dx++)
                for (int dy = -2; dy <= 2; dy++)
                {
                    if (dx * dx + dy * dy > 7) continue;
                    var cell = new FrontRooms.Map.GridCoord(c.x + dx, c.y + dy);
                    float level = world.LampLevel(cell);
                    if (level < 0f) continue;
                    float baseLevel = world.LampBaseLevel(cell);
                    var mode = world.LampModeOf(cell);
                    bool weak = mode == FrontRooms.Map.ModuleLamp.Failing || mode == FrontRooms.Map.ModuleLamp.Dead
                        || mode == FrontRooms.Map.ModuleLamp.Dim || mode == FrontRooms.Map.ModuleLamp.Off;
                    n++;
                    sum += level;
                    if (!weak && level >= FrontRoomsMapHunter.RelayLitLevel && level >= baseLevel - 0.02f) lit++;
                    else dim++;
                }
            sLampsLit = lit;
            sLampsDim = dim;
            sLampMean = n > 0 ? sum / n : 0f;
        }
        catch (Exception e) { Fail("lamps", e); }
    }
}
