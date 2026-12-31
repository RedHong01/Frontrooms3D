#if FRONTROOMS_RELAY_V2
using System;
using System.Globalization;
using System.Text;
using UnityEngine;

// The Relay's pace: the shipped director, its learning window and the guarantee, played against a scripted player and a scripted
// Relay. The script draws from one integer stream and counts its times in whole units, so the port plays the very same run.
public static partial class FrontRoomsUnrealRuleGoldens
{
    const int PaceSeconds = 1500;

    /// <summary>
    /// One line a run of twenty-five minutes over several floors: how often each event came, when the learning window opened and
    /// closed, and the digests of every event with its tick, and of the director's own clocks every sixteenth tick. A unit is 1/64 s
    /// (every sum exact in both languages) or 1/60 s (the game's own frame; events only). -frontRoomsGoldenRun RUN also writes that
    /// run's events one by one (pace-events.txt).
    /// </summary>
    static void ExportPace()
    {
        var text = Header("pace", "run unit step guarantee window ticks floors phases devices queued called dispatched dropped sweeps sendAways restores perceived steps " +
            "windowChanges placed failed redirects fades caps gaveUps aways opened closed closedBy digest clocks");
        var only = int.Parse(Argument("-frontRoomsGoldenRun", "-1"), CultureInfo.InvariantCulture);
        var events = only >= 0 ? Header("pace-events", "tick event values") : null;
        for (var run = 0; run < 320; run++)
        {
            if (only >= 0 && only != run) continue;
            text.Append(new PaceRun(run, events).Play()).Append('\n');
        }
        Write("pace.txt", text);
        if (events != null) Write("pace-events.txt", events);
    }

    sealed class PaceRun : IFrontRoomsRelayHunter, IFrontRoomsRelayHunterV3b, IFrontRoomsRelayHunterV4b, IFrontRoomsRelayHunterLearning, IFrontRoomsRelayHunterGuarantee
    {
        static readonly string[] Ways = { "", "stage 2", "seen", "lock-on", "almost", "chase", "brownout", "shed in view" };

        readonly int run, unit, step;
        readonly bool guarantee, window, quiet, exact;
        readonly StringBuilder events;
        readonly Digest digest = new Digest(), clocks = new Digest();
        readonly int[] counts = new int[19];
        readonly FrontRoomsRelayDirector director;
        uint rng;
        int tick, opened = -1, closed = -1, closedBy;

        public PaceRun(int run, StringBuilder events)
        {
            this.run = run;
            this.events = events;
            exact = run < 240;
            unit = exact ? 64 : 60;
            step = exact ? 1 << (run % 5) : 1;
            guarantee = run % 4 < 2;
            window = run % 4 == 0 || run % 4 == 3;
            // Half the runs make hardly a sound, so that the dry spell sends the sweeps.
            quiet = run / 4 % 2 == 1;
            rng = unchecked((uint)run * 2654435761u + 20656951u) | 1u;
            director = new FrontRoomsRelayDirector(this) { LearningWindowEnabled = window, GuaranteeEnabled = guarantee };
            var policy = director.Policy;
            policy.PhaseChanged += next => Log(0, (int)next);
            policy.DeviceTriggered += call => LogCall(1, call);
            policy.CallQueued += call => LogCall(2, call);
            policy.Called += call => LogCall(3, call);
            policy.DispatchRequested += call => LogCall(4, call);
            policy.PendingDropped += call => { tries = 0; LogCall(5, call); };
            policy.SweepRequested += call => LogCall(6, call);
            policy.SendAwayRequested += reason => Log(7, (int)reason);
            policy.Restore += () => Log(8);
            policy.Perceived += how => Log(9, Array.IndexOf(Ways, how));
            policy.GuaranteeStepped += (closer, perceived, skip) => Log(10, closer, perceived ? 1 : 0, skip ? 1 : 0);
            director.LearningWindowChanged += w =>
            {
                if (w.IsOpen) opened = tick; else closed = tick;
                closedBy = (int)w.ClosedBy;
                Log(11, w.IsOpen ? 1 : 0, closedBy, w.Episodes);
            };
        }

        int Roll(int n)
        {
            rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5;
            return (int)(rng % (uint)n);
        }

        Vector3 Spot()
        {
            var x = Roll(64);
            var z = Roll(64);
            return new Vector3(x, 0f, z);
        }

        void Log(int code, params int[] values)
        {
            counts[code]++;
            digest.Add(tick, code);
            digest.Add(values);
            events?.Append(tick).Append(' ').Append(code).Append(' ').Append(Line(values)).Append('\n');
        }

        static int Bits(float value) => BitConverter.ToInt32(BitConverter.GetBytes(value), 0);
        static int Thousandths(float value) => (int)Math.Floor(value * 1000.0 + .5);

        void LogCall(int code, FrontRoomsRelayCall call) => Log(code, (int)call.Cause, call.ErrorCells, (call.Explicit ? 1 : 0) + (call.Queued ? 2 : 0),
            exact ? Bits(call.AttentionAtCall) : 0, Bits(call.Estimate.x), Bits(call.Estimate.z));

        // ---------- The player ----------

        Vector3 feet = new Vector3(8f, 0f, 8f), forward = Vector3.forward;
        int floor = 1, floorLeft, wait, gateLeft, tier = 1, nextSanctuary, sanctuaryLeft, periodLeft, nextNoise, nextDevice, nextTurn, walkX, walkZ;
        bool noisy;

        public string Play()
        {
            var ticks = PaceSeconds * unit / step;
            var station = run % 3 != 2;
            var dt = exact ? step / 64f : 1f / 60f;
            wait = (1 + Roll(10)) * unit;
            nextSanctuary = (30 + Roll(90)) * unit;
            nextDevice = (40 + Roll(120)) * unit;
            for (tick = 0; tick < ticks; tick++)
            {
                if (!director.Armed)
                {
                    wait -= step;
                    if (wait <= 0)
                    {
                        director.Arm(floor == 1 && station, station);
                        floorLeft = (240 + Roll(360)) * unit;
                        gateLeft = (20 + Roll(60)) * unit;
                    }
                }
                else
                {
                    floorLeft -= step;
                    if (floorLeft <= 0)
                    {
                        director.Disarm();
                        floor++;
                        wait = (5 + Roll(15)) * unit;
                    }
                    else if (director.FirstCallHeld)
                    {
                        gateLeft -= step;
                        if (gateLeft <= 0) director.ReleaseFirstCall(Spot());
                    }
                }
                tier = Math.Min(5, 1 + tick / (240 * unit / step));

                if (sanctuaryLeft > 0) sanctuaryLeft -= step;
                else
                {
                    nextSanctuary -= step;
                    if (nextSanctuary <= 0)
                    {
                        sanctuaryLeft = (2 + Roll(10)) * unit;
                        nextSanctuary = (30 + Roll(90)) * unit;
                    }
                }
                periodLeft -= step;
                if (periodLeft <= 0)
                {
                    noisy = Roll(quiet ? 25 : 5) < 2;
                    periodLeft = (30 + Roll(90)) * unit;
                }
                nextNoise -= step;
                if (nextNoise <= 0)
                {
                    nextNoise = 1 + Roll(3 * unit);
                    if (noisy)
                    {
                        var kind = Roll(11);
                        var source = Roll(9) == 0 ? 1 : 0;
                        director.Disturb((FrontRoomsRelayDisturbanceKind)kind, Spot(), (FrontRoomsRelayDisturbanceSource)source, sanctuaryLeft > 0);
                    }
                }
                nextDevice -= step;
                if (nextDevice <= 0)
                {
                    nextDevice = (40 + Roll(120)) * unit * (quiet ? 6 : 1);
                    director.DeviceTrigger(Spot(), "glass");
                }
                nextTurn -= step;
                if (nextTurn <= 0)
                {
                    nextTurn = (1 + Roll(12)) * unit;
                    walkX = Roll(3) - 1;
                    walkZ = Roll(3) - 1;
                    var look = Roll(4);
                    forward = look == 0 ? Vector3.forward : look == 1 ? Vector3.right : look == 2 ? Vector3.back : Vector3.left;
                }
                feet += new Vector3(walkX * step / 32f, 0f, walkZ * step / 32f);

                director.Tick(dt, tier, sanctuaryLeft > 0, feet, feet + Vector3.up * 1.5f, forward);
                Relay();
                if (exact && tick % 16 == 0)
                {
                    var p = director.Policy;
                    clocks.Add((int)p.Phase, Bits(p.Attention), Bits(p.Pressure), Bits(p.DrySpell), Bits(p.RelaxRemaining), Bits(p.PendingTime), Bits(p.EncounterTime));
                }
            }
            return Line(run, unit, step, guarantee ? 1 : 0, window ? 1 : 0, ticks, floor) + " " + Line(counts) + " " + Line(opened, closed, closedBy) + " " + digest + " " + clocks;
        }

        // ---------- The Relay ----------

        int left, beat, kind, hold, chaseLeft, tries;
        bool sweeping, gaveUp, fading, hard, looked, blocked;

        public HunterState State { get; private set; } = HunterState.Dormant;
        public bool Armed => State != HunterState.Dormant;
        public bool OnMap => FrontRoomsMapHunter.IsOnMap(State);
        public int WarnStage { get; private set; }
        public bool PlayerPerceivesRelay { get; private set; }
        public Vector3 Position => Vector3.zero;
        public bool LockedOn { get; private set; }
        public float Spotting { get; private set; }
        public bool LearningWindow { get; set; }
        public int SweepStep { get; set; }
        public Vector3 SweepTarget { get; private set; }
        public event Action<FrontRoomsRelayAwayReason> WentAway;
        public event Action<Vector3> GaveUp;
        public event Action<Vector3> TargetAcquired;
        public event Action WayOutLook;

        public void Arm()
        {
            if (State == HunterState.Dormant) State = HunterState.Away;
        }

        public void Disarm()
        {
            State = HunterState.Dormant;
            Calm();
        }

        void Calm()
        {
            WarnStage = 0;
            PlayerPerceivesRelay = LockedOn = false;
            Spotting = 0f;
        }

        // A fifth of the calls find no place at all.
        bool Finds()
        {
            if (tries == 0) blocked = Roll(5) == 0;
            tries++;
            if (blocked || Roll(3) == 0) return false;
            tries = 0;
            return true;
        }

        void Come(bool sweep)
        {
            State = HunterState.Arrive;
            Calm();
            sweeping = sweep;
            gaveUp = fading = hard = looked = false;
            kind = Roll(8);
            left = (1 + Roll(4)) * unit;
            beat = hold = 0;
        }

        public bool Dispatch(FrontRoomsRelayCall call, FrontRoomsRelayPlacement placement, Vector3 playerFeet, Vector3 playerEye, Vector3 playerForward)
        {
            var found = Finds();
            Log(found ? 12 : 13, 0, (int)placement, 0, 0, 0);
            if (found) Come(false);
            return found;
        }

        public bool Sweep(FrontRoomsRelayCall call, bool relaxed, Vector3 playerFeet, Vector3 playerEye, Vector3 playerForward, Vector3 playerHeading)
        {
            var found = Finds();
            // The band its first waypoint is looked for in, as the shipped hunter reads the step and the window.
            Log(found ? 12 : 13, 1, relaxed ? 1 : 0, Mathf.Clamp(SweepStep + (LearningWindow ? 1 : 0), 0, 2), Thousandths(playerHeading.x), Thousandths(playerHeading.z));
            if (!found) return false;
            SweepTarget = Spot() + Vector3.one;
            Come(true);
            return true;
        }

        public FrontRoomsRelayRedispatchKind RedispatchKind(Vector3 point, Vector3 playerFeet, Vector3 playerEye)
        {
            if (State == HunterState.Chase || State == HunterState.BreakDoor) return FrontRoomsRelayRedispatchKind.NoiseOnly;
            if (!OnMap || State == HunterState.Withdraw || fading) return FrontRoomsRelayRedispatchKind.Queue;
            return Roll(2) == 0 ? FrontRoomsRelayRedispatchKind.Walk : FrontRoomsRelayRedispatchKind.Handoff;
        }

        public bool Handoff(FrontRoomsRelayCall call, Vector3 playerFeet, Vector3 playerEye, Vector3 playerForward)
        {
            var found = Roll(4) != 0;
            Log(14, 1, found ? 1 : 0);
            if (found) Come(false);
            return found;
        }

        public bool Redirect(FrontRoomsRelayCall call)
        {
            Log(14, 0, 1);
            State = HunterState.Hunt;
            sweeping = gaveUp = false;
            left = (10 + Roll(20)) * unit;
            return true;
        }

        public void Fade(bool hardEnd)
        {
            Log(15, hardEnd ? 1 : 0);
            fading = true;
            hard |= hardEnd;
        }

        public void CapChase(float loseSeconds)
        {
            Log(16, Thousandths(loseSeconds));
            chaseLeft = Math.Min(chaseLeft, (int)(loseSeconds * unit));
        }

        public void SendAway(FrontRoomsRelayAwayReason reason) => throw new NotSupportedException();

        void Go(HunterState next, int units)
        {
            State = next;
            left = units;
        }

        void Relay()
        {
            if (!OnMap && State != HunterState.Arrive) return;
            left -= step;
            switch (State)
            {
                case HunterState.Arrive:
                    if (left <= 0) Go(HunterState.Listen, unit * 3 / 2);
                    return;
                case HunterState.Chase:
                case HunterState.BreakDoor:
                    chaseLeft -= step;
                    if (chaseLeft <= 0)
                    {
                        Calm();
                        Go(HunterState.Search, (5 + Roll(8)) * unit);
                    }
                    else if (left <= 0)
                    {
                        if (State == HunterState.Chase) Go(HunterState.BreakDoor, (1 + Roll(4)) * unit);
                        else Go(HunterState.Chase, (3 + Roll(20)) * unit);
                    }
                    return;
                case HunterState.Withdraw:
                    if (!looked && !hard && Roll(6 * unit) < step)
                    {
                        looked = true;
                        WayOutLook?.Invoke();
                    }
                    if (hard) left = Math.Min(left, unit / 2);
                    if (left > 0) return;
                    Calm();
                    State = HunterState.Away;
                    var why = Roll(7);
                    Log(18, why);
                    WentAway?.Invoke((FrontRoomsRelayAwayReason)why);
                    return;
            }
            if (hold > 0)
            {
                hold -= step;
                if (hold > 0) return;
                chaseLeft = (4 + Roll(40)) * unit;
                Go(HunterState.Chase, (3 + Roll(20)) * unit);
                return;
            }
            if (fading && !gaveUp || hard)
            {
                Go(HunterState.Withdraw, (3 + Roll(12)) * unit);
                return;
            }
            beat -= step;
            if (beat <= 0)
            {
                beat = unit / 4 + Roll(2 * unit);
                Beat();
                if (hold > 0) return;
            }
            if (left > 0) return;
            if (State == HunterState.Listen && !gaveUp) Go(sweeping ? HunterState.Wander : HunterState.Hunt, (10 + Roll(30)) * unit);
            else if (State == HunterState.Listen && Roll(2) == 0) Go(HunterState.Wander, Roll(20) * unit + unit);
            else if (gaveUp || Roll(4) == 0) Go(HunterState.Withdraw, (3 + Roll(12)) * unit);
            else
            {
                gaveUp = true;
                Go(HunterState.Listen, 3 * unit);
                Log(17);
                GaveUp?.Invoke(Vector3.zero);
            }
        }

        // What the player may notice of this visit: three kinds in eight leave nothing.
        void Beat()
        {
            if (kind < 3) return;
            WarnStage = Roll(kind == 3 ? 2 : 3);
            if (kind == 5) PlayerPerceivesRelay = Roll(2) == 0;
            if (kind == 6 && Roll(6) == 0 && director.GuaranteeEnabled) director.NotePerceived("brownout");
            if (kind < 6) return;
            Spotting = Roll(4) * .25f;
            if (kind != 7 || Roll(3) != 0) return;
            LockedOn = true;
            Spotting = 1f;
            hold = unit / 2;
            TargetAcquired?.Invoke(feet);
        }
    }
}
#endif
