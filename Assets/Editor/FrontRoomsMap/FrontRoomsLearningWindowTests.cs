using System;
using System.Collections.Generic;
using UnityEditor;
using UnityEngine;

/// <summary>
/// EditMode tests for A97 item 8's learning window (research/relay_pursuit/50_lamp_territory.md 4.2): FrontRoomsLearningWindow,
/// the policy's DrySpellLimit and FrontRoomsRelayDirector's open, close and hand-over, driven against a fake hunter (no scene, no
/// map). The hunter's half (the sweep's waypoint 1 at W 16-20 m, no lock-on beyond 9 m) and the show stop are
/// FrontRoomsMapInteractionTests' FirstLessonRows. Covered: the numbers and the profile's switch (on); the window alone (off it
/// never opens; it opens once; an episode is a stage 0 to 1 or more edge, nothing else; it closes at the start of the 3rd and at
/// 600 s, the episodes first, and never opens again); the policy's dry spell by tier (T1 120, T2-T4 125 / 130 / 135, T5 140 inside;
/// today's 240 / 210 / 180 / 160 / 140 outside; never more than the tier's own; the tier rows and the policy defaults untouched)
/// and the sweep's call at it; the director: off by default (today's numbers whatever is placed), the open at the run's first
/// placement with the policy and the hunter's half told and LearningWindowChanged once (its handler reads that placement as the
/// director's last: LastPlacement, LastCall, Calls), an episode only while the Relay is out,
/// the close at the 3rd episode and at 600 s with both told again, the clock running while disarmed, Disarm and Arm keeping it,
/// and the dry spell's sweep 120 s into BUILD-UP while open and 240 s after the close.
/// Headless: -executeMethod FrontRoomsLearningWindowTests.RunBatch -quit (throws on FAIL).
/// </summary>
public static class FrontRoomsLearningWindowTests
{
    // A quarter second is exact in binary, so 600 s is exactly 2400 ticks.
    const float Dt = .25f;
    static readonly Vector3 Feet = new Vector3(10f, 0f, 5f);
    static readonly Vector3 Eye = new Vector3(10f, 1.6f, 5f);
    static readonly Vector3 Forward = new Vector3(0f, 0f, 1f);
    static readonly Vector3 Target = new Vector3(40f, 0f, 40f);

    /// <summary>What the director drives, recorded, with the learning window's half: the test sets State and WarnStage.</summary>
    sealed class FakeHunter : IFrontRoomsRelayHunter, IFrontRoomsRelayHunterLearning
    {
        bool learning;
        public HunterState State { get; set; } = HunterState.Dormant;
        public bool Armed => State != HunterState.Dormant;
        public bool OnMap => FrontRoomsMapHunter.IsOnMap(State);
        public int WarnStage { get; set; }
        public bool PlayerPerceivesRelay { get; set; }
        public Vector3 Position { get; set; }
        public int LearningSets;
        public readonly List<FrontRoomsRelayPlacement> Tries = new List<FrontRoomsRelayPlacement>();
        public FrontRoomsRelayCall LastCall;
        public event Action<FrontRoomsRelayAwayReason> WentAway;
        // Never raised here: no give-up beat in these rows.
        public event Action<Vector3> GaveUp { add { } remove { } }

        public bool LearningWindow
        {
            get => learning;
            set
            {
                learning = value;
                LearningSets++;
            }
        }

        public void Arm()
        {
            if (State == HunterState.Dormant) State = HunterState.Away;
        }

        public void Disarm() => State = HunterState.Dormant;

        public bool Dispatch(FrontRoomsRelayCall call, FrontRoomsRelayPlacement placement, Vector3 playerFeet, Vector3 playerEye, Vector3 playerForward)
        {
            Tries.Add(placement);
            if (State != HunterState.Away) return false;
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
    }

    static int checks;

    [MenuItem("FrontRooms/Map/Test learning window (A97 item 8)")]
    public static void Run() => Execute();

    public static void RunBatch() => Execute();

    static void Execute()
    {
        checks = 0;

        Check("the numbers: closes at episode 3 or 600 s; the dry spell inside T1 120, T2 125, T3 130, T4 135, T5 140 (clamped below and above); the sweep's waypoint 1 at W 16-20 m; a new profile and the shipped one have it on", () =>
        {
            var fresh = ScriptableObject.CreateInstance<FrontRoomsLevelProfile>();
            var freshOn = fresh.learningWindow;
            UnityEngine.Object.DestroyImmediate(fresh);
            return FrontRoomsLearningWindow.CloseEpisodes == 3 && Near(FrontRoomsLearningWindow.CloseSeconds, 600f)
                && Near(FrontRoomsLearningWindow.DrySpellSeconds(1), 120f) && Near(FrontRoomsLearningWindow.DrySpellSeconds(2), 125f)
                && Near(FrontRoomsLearningWindow.DrySpellSeconds(3), 130f) && Near(FrontRoomsLearningWindow.DrySpellSeconds(4), 135f)
                && Near(FrontRoomsLearningWindow.DrySpellSeconds(5), 140f) && Near(FrontRoomsLearningWindow.DrySpellSeconds(0), 120f)
                && Near(FrontRoomsLearningWindow.DrySpellSeconds(9), 140f) && Near(FrontRoomsLearningWindow.SweepNearMinW, 16f)
                && Near(FrontRoomsLearningWindow.SweepNearMaxW, 20f) && freshOn && FrontRoomsLevelProfiles.Resolve().learningWindow;
        });

        Check("the window alone: off it never opens; on it opens once at its clock; only a stage 0 to 1+ edge is an episode; the 3rd closes it (Episodes) and it never opens again", () =>
        {
            var w = new FrontRoomsLearningWindow();
            w.Tick(5f, 0);
            var off = !w.Open() && !w.HasOpened && !w.IsOpen && !w.Tick(1f, 1) && w.Episodes == 0;
            w.Enabled = true;
            var opened = w.Open() && w.IsOpen && Near(w.OpenedAt, 6f) && !w.Open() && w.Episodes == 0 && w.ClosedBy == FrontRoomsLearningWindow.CloseReason.None;
            var steps = new[] { 1, 2, 1, 0, 0, 2, 2, 0 };
            var changed = false;
            foreach (var stage in steps) changed |= w.Tick(Dt, stage);
            var two = !changed && w.IsOpen && w.Episodes == 2;
            var closed = w.Tick(Dt, 1) && !w.IsOpen && w.HasOpened && w.Episodes == 3 && w.ClosedBy == FrontRoomsLearningWindow.CloseReason.Episodes
                && Near(w.ClosedAt, w.Clock);
            w.Tick(Dt, 0);
            var after = !w.Tick(Dt, 1) && w.Episodes == 3 && !w.Open() && !w.IsOpen;
            return off && opened && two && closed && after;
        });

        Check("the window alone: 600 s of its clock after the open closes it (Seconds), not a tick before; the episodes come first in one tick", () =>
        {
            var w = new FrontRoomsLearningWindow { Enabled = true };
            w.Tick(3f, 0);
            w.Open();
            var closedEarly = false;
            for (var i = 0; i < 2399; i++) closedEarly |= w.Tick(Dt, 0);
            var stillOpen = !closedEarly && w.IsOpen && Near(w.SecondsOpen, 599.75f);
            var closes = w.Tick(Dt, 0) && w.ClosedBy == FrontRoomsLearningWindow.CloseReason.Seconds && Near(w.SecondsOpen, 600f) && Near(w.ClosedAt, 603f);
            var e = new FrontRoomsLearningWindow { Enabled = true };
            e.Open();
            e.Tick(Dt, 1);
            e.Tick(Dt, 0);
            e.Tick(Dt, 1);
            e.Tick(Dt, 0);
            for (var i = 0; i < 2395; i++) e.Tick(Dt, 0);
            var both = e.Tick(Dt, 1) && e.ClosedBy == FrontRoomsLearningWindow.CloseReason.Episodes && e.Episodes == 3;
            return stillOpen && closes && both;
        });

        Check("the policy's dry spell: outside the window the tier's own (240 / 210 / 180 / 160 / 140), inside T1 120 / 125 / 130 / 135 / T5 140; never more than the tier's own; the tier rows and the defaults untouched", () =>
        {
            var defaults = new FrontRoomsRelayDirectorRules();
            float[] today = { 0f, 240f, 210f, 180f, 160f, 140f };
            float[] inside = { 0f, 120f, 125f, 130f, 135f, 140f };
            var ok = true;
            for (var t = 1; t <= 5; t++)
            {
                var policy = new FrontRoomsRelayDirectorPolicy();
                policy.SetTier(t);
                ok &= !policy.LearningWindow && Near(policy.DrySpellLimit, today[t]) && Near(defaults.drySpellSeconds[t], today[t]);
                policy.SetLearningWindow(true);
                ok &= policy.LearningWindow && Near(policy.DrySpellLimit, inside[t]);
                policy.SetLearningWindow(false);
                ok &= Near(policy.DrySpellLimit, today[t]);
            }
            var shorter = new FrontRoomsRelayDirectorRules();
            shorter.drySpellSeconds[1] = 100f;
            var short1 = new FrontRoomsRelayDirectorPolicy(shorter, 1);
            short1.SetLearningWindow(true);
            var table = new FrontRoomsTierRules().DirectorRules();
            var rowsSame = true;
            for (var t = 1; t <= 5; t++) rowsSame &= Near(table.drySpellSeconds[t], today[t]);
            return ok && Near(short1.DrySpellLimit, 100f) && rowsSame && table.ClampTier(9) == 5;
        });

        Check("the policy's sweep call: inside the window at T1 the dry spell's Sweep call comes 120 s into BUILD-UP (none at 119.75 s); outside at 240 s", () =>
        {
            var inside = SweepAfter(true);
            var outside = SweepAfter(false);
            return Near(inside, 120f) && Near(outside, 240f);
        });

        Check("the director, off by default: a director made as tools and tests make one places its calls with today's numbers; the window never opens and nothing is told", () =>
        {
            var h = new FakeHunter();
            var d = new FrontRoomsRelayDirector(h);
            var told = 0;
            d.LearningWindowChanged += w => told++;
            d.Arm(false, true);
            d.Summon(Target);
            Tick(d, h, Dt);
            var placed = h.State == HunterState.Arrive && d.LastPlacement == FrontRoomsRelayPlacement.FirstSend;
            return !d.LearningWindowEnabled && placed && !d.LearningWindow.HasOpened && !d.Policy.LearningWindow && !h.LearningWindow && h.LearningSets == 0 && told == 0
                && Near(d.Policy.DrySpellLimit, 240f);
        });

        Check("the director, on: the window opens at the run's first placement (the station run's FirstSend), the policy and the hunter's half told, LearningWindowChanged once, its handler reading that placement; an episode only while the Relay is out; the 3rd closes it and both are told again", () =>
        {
            var h = new FakeHunter();
            var d = new FrontRoomsRelayDirector(h) { LearningWindowEnabled = true };
            var told = 0;
            var atOpen = "";
            d.LearningWindowChanged += w =>
            {
                told++;
                // The placement that opened it is the director's last one by then (LastPlacement, LastCall, Calls).
                if (w.IsOpen) atOpen = d.LastPlacement + " " + (d.LastCall != null ? d.LastCall.Cause.ToString() : "none") + " " + d.Calls;
            };
            d.Arm(false, true);
            Tick(d, h, 2f);
            var notYet = !d.LearningWindow.HasOpened && told == 0;
            d.Summon(Target);
            Tick(d, h, Dt);
            var open = h.State == HunterState.Arrive && d.LastPlacement == FrontRoomsRelayPlacement.FirstSend && d.LearningWindow.IsOpen
                && Near(d.LearningWindow.OpenedAt, 2.25f) && d.Policy.LearningWindow && h.LearningWindow && h.LearningSets == 1 && told == 1
                && atOpen == "FirstSend Summon 1";
            // Backstage (Arrive) a stage is no episode (the real hunter has none there anyway).
            h.WarnStage = 1;
            Tick(d, h, 1f);
            var backstage = d.LearningWindow.Episodes == 0;
            h.State = HunterState.Listen;
            Tick(d, h, Dt);
            var one = d.LearningWindow.Episodes == 1;
            h.WarnStage = 2;
            Tick(d, h, 1f);
            h.WarnStage = 0;
            Tick(d, h, 1f);
            h.WarnStage = 2;
            Tick(d, h, 1f);
            var two = d.LearningWindow.Episodes == 2 && d.LearningWindow.IsOpen && told == 1;
            h.WarnStage = 0;
            Tick(d, h, Dt);
            h.WarnStage = 1;
            Tick(d, h, Dt);
            var closed = !d.LearningWindow.IsOpen && d.LearningWindow.ClosedBy == FrontRoomsLearningWindow.CloseReason.Episodes && d.LearningWindow.Episodes == 3
                && !d.Policy.LearningWindow && !h.LearningWindow && h.LearningSets == 2 && told == 2;
            return notYet && open && backstage && one && two && closed;
        });

        Check("the director, on: 600 s of game time after the open closes it (Seconds); the clock runs while it is disarmed (a floor change); Disarm and Arm keep it, it never opens again", () =>
        {
            var h = new FakeHunter();
            var d = new FrontRoomsRelayDirector(h) { LearningWindowEnabled = true };
            d.Arm(false, false);
            d.Summon(Target);
            Tick(d, h, Dt);
            var open = d.LearningWindow.IsOpen && d.LastPlacement == FrontRoomsRelayPlacement.Normal;
            var openedAt = d.LearningWindow.OpenedAt;
            Tick(d, h, 100f);
            d.Disarm();
            Tick(d, h, 200f);
            var disarmed = !d.Armed && d.LearningWindow.IsOpen && Near(d.LearningWindow.Clock - openedAt, 300f) && d.Policy.LearningWindow;
            d.Arm(false, false);
            Tick(d, h, 299.75f);
            var stillOpen = d.LearningWindow.IsOpen;
            Tick(d, h, Dt);
            var closed = !d.LearningWindow.IsOpen && d.LearningWindow.ClosedBy == FrontRoomsLearningWindow.CloseReason.Seconds && Near(d.LearningWindow.SecondsOpen, 600f)
                && !d.Policy.LearningWindow && !h.LearningWindow;
            h.SendAway(FrontRoomsRelayAwayReason.Test);
            d.Disarm();
            d.Arm(false, false);
            Tick(d, h, 61f);
            d.Summon(Target);
            Tick(d, h, Dt);
            var never = h.State == HunterState.Arrive && !d.LearningWindow.IsOpen && d.LearningWindow.HasOpened && !d.Policy.LearningWindow;
            return open && disarmed && stillOpen && closed && never;
        });

        Check("the director, on: the dry spell's sweep comes 120 s into BUILD-UP after an Away while the window is open (T1), 240 s once it has closed", () =>
        {
            return Near(DirectorSweepAfter(false), 120f) && Near(DirectorSweepAfter(true), 240f);
        });

        Debug.Log("[LearningWindowTests] PASS: " + checks + " checks");
    }

    // The policy alone at T1: armed, the 60 s RELAX, then BUILD-UP with nothing heard: the seconds into BUILD-UP at which the dry
    // spell's Sweep call starts pending (-1 when none in 300 s).
    static float SweepAfter(bool window)
    {
        var policy = new FrontRoomsRelayDirectorPolicy();
        policy.SetTier(1);
        policy.SetLearningWindow(window);
        policy.Arm();
        for (var i = 0; i < 240; i++) policy.Tick(Dt);
        if (policy.Phase != FrontRoomsRelayDirectorPhase.BuildUp) return -1f;
        for (var i = 1; i <= 1200; i++)
        {
            policy.Tick(Dt);
            if (policy.Phase == FrontRoomsRelayDirectorPhase.Pending && policy.PendingCall != null && policy.PendingCall.Cause == FrontRoomsRelayCallCause.Sweep) return i * Dt;
        }
        return -1f;
    }

    // Through the director at T1 with the window on: the first placement opens it; with closeFirst three episodes close it; then the
    // Relay goes Away (RELAX 100 s) and BUILD-UP runs with nothing heard: the seconds into BUILD-UP at which the policy's Sweep call
    // starts pending (-1 when none in 300 s).
    static float DirectorSweepAfter(bool closeFirst)
    {
        var h = new FakeHunter();
        var d = new FrontRoomsRelayDirector(h) { LearningWindowEnabled = true };
        d.Arm(false, false);
        d.Summon(Target);
        Tick(d, h, Dt);
        if (!d.LearningWindow.IsOpen) return -1f;
        if (closeFirst)
        {
            h.State = HunterState.Listen;
            for (var n = 0; n < 3; n++)
            {
                h.WarnStage = 1;
                Tick(d, h, Dt);
                h.WarnStage = 0;
                Tick(d, h, Dt);
            }
            if (d.LearningWindow.IsOpen) return -1f;
        }
        h.SendAway(FrontRoomsRelayAwayReason.Test);
        if (d.Phase != FrontRoomsRelayDirectorPhase.Relax) return -1f;
        var guard = 0;
        while (d.Phase == FrontRoomsRelayDirectorPhase.Relax && guard++ < 1000) Tick(d, h, Dt);
        if (d.Phase != FrontRoomsRelayDirectorPhase.BuildUp) return -1f;
        for (var i = 1; i <= 1200; i++)
        {
            Tick(d, h, Dt);
            if (d.Phase == FrontRoomsRelayDirectorPhase.Pending && d.Policy.PendingCall != null && d.Policy.PendingCall.Cause == FrontRoomsRelayCallCause.Sweep) return i * Dt;
        }
        return -1f;
    }

    static void Tick(FrontRoomsRelayDirector d, FakeHunter h, float seconds)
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
        catch (Exception e) { throw new Exception("[LearningWindowTests] FAIL: " + name + " (" + e.GetType().Name + ": " + e.Message + ")\n" + e.StackTrace); }
        if (!ok) throw new Exception("[LearningWindowTests] FAIL: " + name);
        Debug.Log("[LearningWindowTests] ok: " + name);
    }
}
