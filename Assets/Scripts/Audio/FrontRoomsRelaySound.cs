using FMOD.Studio;
using UnityEngine;

namespace FrontRooms.Audio
{
    /// <summary>
    /// The Relay's body sound. Footsteps come from the rig's own Step event (a foot
    /// plant from the gait phase), so the footfall can never drift from the
    /// animation.
    /// W2 (RELAY §9.3, C10): its steps are heard from warning stage 1 (Red's 12-18 round, A + B, 2026-12-19: heavier, sooner,
    /// its direction readable), far and muffled past F 18 m, or while the player sees it, from its real position. The level
    /// comes from the path the sound travels (the hunter's path distance F), never from the straight line through walls, and
    /// the shut openings on that path muffle it (low-pass only), plus a distance low-pass, so the first steps read muffled.
    /// Behind the ears a step is darker, not quieter (Behind); while F falls fast it is brighter and louder (coming at you).
    /// Its low sound (C30, FrontRoomsSoundDirector.HumByStage): on, the Relay/Hum event
    /// follows the same rules as the steps; off, the v1 Relay/Presence drone plays
    /// whenever it is released, from straight-line proximity and the walls between.
    /// </summary>
    public sealed class FrontRoomsRelaySound : MonoBehaviour
    {
        public FrontRoomsMapHunter hunter;
        public FrontRoomsMapWorld map;
        public Transform listener;
        public System.Func<Vector3, float> dampnessAt;

        // RELAY §9.3: gain 0.55 + 0.45 (1 - F/18) inside the near band (a floor, so the near steps are clearly heard); in sight it
        // falls off as 18/F past 18 m (or the far band's gain, whichever is more).
        const float NearBand = 18f, GainFloor = .55f;
        // Red's 12-18 round (RELAY 9.3 as 游戏视觉 signs it): from stage 1 the steps come far and muffled past the near band:
        // gain 0.2 at F 30 rising to the floor 0.55 at 18, gone by 36 (stage 1's exit); muffle at least 0.6 out there.
        const float FarBand = 30f, FarExit = 36f, FarGain = .2f, FarMuffle = .6f;
        // Behind the ears: Behind 0 at 100 deg off the view, 1 at 160 (the bank gives back the panner's rear loss and darkens).
        const float BehindFrom = 100f, BehindFull = 160f;
        // Coming at you: F falling at least 1 m/s for 1 s (a door's 9 m jump ignored), let go after 1 s under 0.3 m/s;
        // then +0.10 PathGain (about +4 dB) and 0.15 less muffle.
        const float ComingRate = 1f, ComingHold = 1f, ComingLetGo = .3f, ComingGain = .10f, ComingMuffle = .15f, JumpMetres = 6f;
        // Item 5 (关卡设计's TryPathEntryToPlayer): unseen, a step is heard where its path enters the player's room set (the
        // doorway or the corridor's mouth it will come through), gliding to its real place over its last metres to that point.
        const float EntryNear = 1f, EntryGlide = 3f;

        FrontRoomsRelayRig rig;
        Vector3 lastPosition;
        float speed, muffle, gain, humGain, humMuffle, wallOcclusion, nextOcclusionCheck, liteOcclusion, nextLiteCheck;
        float openingMuffle;   // the openings' part of the muffle alone (no distance term): what the words say (audit truth-4)
        const float ShutOpeningCost = 9f, PeekEar = .15f;   // FrontRoomsMapPathField's cost of one shut opening; muffle taken off during a peek
        bool audible, audibleClose, coming, seenNow;
        float sampleF, sampleAt = -1f, closing, comingFor, calmFor;
        readonly RaycastHit[] hits = new RaycastHit[12];
        EventInstance presence;
        PARAMETER_ID occlusionId, gainId, proximityId, behindId;
        bool idsReady;

        /// <summary>The steps' muffle passed to FMOD as Occlusion (0 clear .. 0.85 two or more shut openings).</summary>
        public float Occlusion => muffle;
        public float Speed => speed;
        /// <summary>The level from the path, 0..1 (FMOD PathGain).</summary>
        public float PathGain => gain;
        /// <summary>Heard at all: warning stage 1 or more, in the player's sight, or walking its L11 beat at the stairwell door.</summary>
        public bool Audible => audible;
        /// <summary>F falling fast: the steps are coming at the player (brighter, louder, their own caption).</summary>
        public bool Coming => coming;

        /// <summary>
        /// TR14 (12-17, 关卡设计): the floor-1 set piece (FrontRooms3DGame.SetPiece.cs) drives this rig along its script while the
        /// hunter is not Released, behind the reception's sealed glass and in the player's sight; the game sets this while the player
        /// is in the reception. Its steps are then heard as seen (§9.3's 18/F past 18 m), muffled by the pane (one shut opening,
        /// 0.55) or by the distance, whichever is more; no hum, no drone. Off (the default) changes nothing.
        /// </summary>
        public bool ScriptedBehindGlass;

        bool BehindGlass => ScriptedBehindGlass && hunter != null && !hunter.Released;

        /// <summary>The listener is in the stairwell (the map's exit area X): the safe zone (Red, 2026-10-22).</summary>
        bool ListenerInSafeZone => map != null && listener != null && map.InExitArea(map.CellOf(listener.position));

        void Awake()
        {
            rig = GetComponent<FrontRoomsRelayRig>();
            lastPosition = transform.position;
        }

        void OnEnable()
        {
            if (rig != null) { rig.Step += OnStep; rig.CeilingBrush += OnCeilingBrush; rig.Squeeze += OnSqueeze; }
            // The rig is off while the Relay is Dormant, and C22 parks it at every floor change: what it heard on the
            // old floor goes, so no step plays at the old level before UpdateHearing runs at the new release point.
            lastPosition = transform.position;
            speed = 0f;
            audible = audibleClose = false;
            gain = 0f;
            humHoldUntil = 0f;
            ResetComing();
        }

        void OnDisable()
        {
            if (rig != null) { rig.Step -= OnStep; rig.CeilingBrush -= OnCeilingBrush; rig.Squeeze -= OnSqueeze; }
            leaning = false;
            FrontRoomsFmod.Stop(ref presence, true);
        }

        // The catch (found in 游戏视觉's sound films, 2026-12-19: V24a's only full-scale samples): the director stops every bus
        // at once and rings the tinnitus, but the hum saw its loop stopped, 'finished by itself', and started it again at
        // contact, a 50 Hz burst under the ringing. Hushed, the Relay makes no sound until the director's next run start.
        bool hushed;

        /// <summary>The catch: everything of the Relay's stops now and stays silent (the director's hard cut).</summary>
        public void Hush()
        {
            hushed = true;
            leaning = false;
            humHoldUntil = 0f;
            FrontRoomsFmod.Stop(ref presence, true);
        }

        /// <summary>A new run: heard again.</summary>
        public void Unhush() => hushed = false;

        void Update()
        {
            var dt = Time.deltaTime;
            if (dt <= 0f) return;
            if (hushed) return;
            var p = transform.position;
            var delta = p - lastPosition;
            delta.y = 0f;
            lastPosition = p;
            if (delta.magnitude > 3f) return;                         // relayed / teleported closer
            speed = Mathf.Lerp(speed, delta.magnitude / dt, 1f - Mathf.Exp(-dt * 10f));
            if (BehindGlass)
            {
                UpdateBehindGlass();
                FrontRoomsFmod.Stop(ref presence);
                return;
            }
            UpdateHearing();
            UpdateLean();
            if (FrontRoomsSoundDirector.HumByStage) UpdateHum(dt);
            else
            {
                UpdateWallOcclusion();
                UpdatePresenceV1(hunter != null && hunter.Released);
            }
        }

        void OnStep(int foot, Vector3 position)
        {
            if (hushed) return;
            if (hunter == null || !(hunter.Released || BehindGlass) || !audible || gain <= .001f) return;   // past the exit band: silent, no caption
            if (hunter.WindowStepping) return;   // over a sill: Relay/WindowStep is the climb's sound (audit relay-2)
            var gait = SoundIds.RelayGait.Walk;
            if (hunter.State == HunterState.Chase) gait = SoundIds.RelayGait.Run;
            else if (speed < 1.2f) gait = SoundIds.RelayGait.Drag;
            var damp = dampnessAt != null ? dampnessAt(position) : .4f;
            var at = BehindGlass ? position : HeardAt(position);
            var w = StepWeight(foot, gait);
            FrontRoomsFmod.OneShot(SoundIds.RelayFootstep, at,
                SoundIds.Param.RelayGait, (float)gait, SoundIds.Param.Occlusion, muffle, SoundIds.Param.Dampness, damp,
                volumeDb: WeightDb(w), p4: SoundIds.Param.PathGain, v4: gain, p5: SoundIds.Param.Behind, v5: BehindOf(at), semitones: (.55f - w) * 1.6f);
            FrontRoomsFmod.Caption(StepCaption(), at, 1.2f);
        }

        // How hard each step comes down (Red 2026-12-20: 「也没有那种随机的强弱变化」). Never two the same: one side of the big body lands a
        // little heavier, now and then the weight comes down hard, the first step out of a stand is careful, a step that slows it plants
        // harder, a step that turns it pivots. 0.62 is the old level (0 dB); heavier is louder and a touch lower, lighter softer and higher.
        readonly System.Random stepRandom = new System.Random();   // a private generator: a sound never moves the game's random sequence
        float lastStepAt = -9f, speedAtStep, yawAtStep;

        float StepWeight(int foot, SoundIds.RelayGait gait)
        {
            var now = Time.time;
            var w = gait == SoundIds.RelayGait.Run ? .70f : gait == SoundIds.RelayGait.Drag ? .52f : .60f;
            w += foot == 1 ? .05f : -.03f;
            var g = 0f;
            for (var i = 0; i < 4; i++) g += (float)stepRandom.NextDouble();
            w += (g - 2f) * .16f;                                    // about +-0.1, bell-shaped
            if (stepRandom.NextDouble() < .12) w += .22f;
            if (now - lastStepAt > 1.2f && speed < .35f) w -= .12f;   // out of a stand, not every slow step
            if (speed < speedAtStep - .25f) w += .15f;
            var yaw = transform.eulerAngles.y;
            if (Mathf.Abs(Mathf.DeltaAngle(yaw, yawAtStep)) > 25f) w += .08f;
            lastStepAt = now;
            speedAtStep = speed;
            yawAtStep = yaw;
            return Mathf.Clamp01(w);
        }

        static float WeightDb(float w) => w < .62f ? -7f * (.62f - w) / .62f : 2.5f * (w - .62f) / .38f;

        /// <summary>Where a step is heard: at its foot in sight, else at the entry of its path into the player's room set, gliding
        /// to the foot as the body comes within EntryNear + EntryGlide metres of that point (the foot's own side kept).</summary>
        Vector3 HeardAt(Vector3 foot)
        {
            if (seenNow || hunter == null || !hunter.TryPathEntryToPlayer(out var entry)) return foot;
            var body = transform.position;
            var side = foot - body;
            side.y = 0f;
            var flat = new Vector3(body.x - entry.x, 0f, body.z - entry.z);
            var u = Mathf.Clamp01((flat.magnitude - EntryNear) / EntryGlide);
            return Vector3.Lerp(foot, new Vector3(entry.x, foot.y, entry.z) + side, u);
        }

        /// <summary>The steps' caption: far, coming at you, or near (muffled or clear). MUFFLED only for an opening on the way (ajar
        /// or worse), never for distance alone (audit truth-4); a wording is held at least StepWordsHold before it changes, so the
        /// steps take one line of the card, not three (audit a11y-3).</summary>
        string StepCaption()
        {
            string want;
            if (coming) want = "[HEAVY STEPS, COMING CLOSER]";
            else if (!audibleClose) want = "[DISTANT HEAVY STEPS]";
            else want = openingMuffle >= .3f ? "[MUFFLED HEAVY STEPS]" : "[HEAVY STEPS]";
            var now = Time.time;
            if (stepWords == null || (want != stepWords && now - stepWordsAt >= StepWordsHold)) { stepWords = want; stepWordsAt = now; }
            return stepWords;
        }

        const float StepWordsHold = 1.5f;
        string stepWords;
        float stepWordsAt;

        /// <summary>0 in front .. 1 straight behind the listener's view (flat angle), eased.</summary>
        float BehindOf(Vector3 at)
        {
            if (listener == null) return 0f;
            var forward = listener.forward;
            forward.y = 0f;
            var to = at - listener.position;
            to.y = 0f;
            if (forward.sqrMagnitude < 1e-4f || to.sqrMagnitude < 1e-4f) return 0f;
            return Mathf.SmoothStep(0f, 1f, Mathf.InverseLerp(BehindFrom, BehindFull, Vector3.Angle(forward, to)));
        }

        /// <summary>Coming at you: the path distance's fall rate over 0.25 s samples, smoothed; a jump (a door) starts it again.</summary>
        void UpdateComing(float f)
        {
            var now = Time.time;
            if (sampleAt < 0f || Mathf.Abs(f - sampleF) > JumpMetres)
            {
                sampleF = f;
                sampleAt = now;
                closing = 0f;
                return;
            }
            var dt = now - sampleAt;
            if (dt >= .25f)
            {
                closing = Mathf.Lerp(closing, (sampleF - f) / dt, Mathf.Clamp01(dt / .75f));
                sampleF = f;
                sampleAt = now;
            }
            var step = Time.deltaTime;
            if (closing >= ComingRate) { comingFor += step; calmFor = 0f; }
            else if (closing < ComingLetGo) { calmFor += step; comingFor = 0f; }
            if (!coming && comingFor >= ComingHold)
            {
                coming = true;
                FrontRoomsFmod.Note("relay coming (F falling " + closing.ToString("0.0", System.Globalization.CultureInfo.InvariantCulture) + " m/s)");
            }
            else if (coming && calmFor >= ComingHold)
            {
                coming = false;
                FrontRoomsFmod.Note("relay no longer coming");
            }
        }

        void ResetComing()
        {
            coming = false;
            sampleAt = -1f;
            closing = comingFor = calmFor = 0f;
        }

        /// <summary>W2: whether it is heard, how loud and how muffled, from the hunter's path fields (refreshed per cell).</summary>
        void UpdateHearing()
        {
            var seen = hunter != null && hunter.Released && hunter.PlayerSeesRelay;
            seenNow = seen;
            // L11 (the stairwell is a safe zone): from the chase's end at the door until it has walked off, its steps are
            // heard whatever the stage, so the player hears it come to the door, stop outside and go.
            var beat = hunter != null && hunter.Released && hunter.SafeDoorBeat;
            audibleClose = hunter != null && hunter.Released && (hunter.WarnStage >= 2 || seen || beat);
            var now = audibleClose || (hunter != null && hunter.Released && hunter.WarnStage >= 1);
            if (now != audible)
            {
                audible = now;
                FrontRoomsFmod.Note(audible ? "relay audible (stage " + hunter.WarnStage + (seen ? ", seen)" : beat ? ", safe door)" : ")") : "relay inaudible");
            }
            if (!audible) { gain = 0f; ResetComing(); return; }
            var f = hunter.PathDistanceToPlayer;
            // Past the path field's reach (45 m, shut doors at 9 m each) there is no path: the straight line only in sight or in the
            // stairwell (no map there), else past the exit band, silent, as a path over 45 m would be (audit truth-1). Audible stays.
            var past = false;
            if (float.IsInfinity(f) || float.IsNaN(f))
            {
                if (listener != null && (seen || ListenerInSafeZone)) f = Vector3.Distance(listener.position, transform.position);
                else { f = FarExit + 1f; past = true; }
            }
            float g;
            if (f <= NearBand) g = GainFloor + (1f - GainFloor) * (1f - f / NearBand);
            else if (f <= FarBand) g = FarGain + (GainFloor - FarGain) * (FarBand - f) / (FarBand - NearBand);
            else g = FarGain * Mathf.Clamp01((FarExit - f) / (FarExit - FarBand));
            if (seen && f > NearBand) g = Mathf.Max(g, GainFloor * NearBand / f);
            UpdateComing(f);
            if (coming) g += ComingGain;
            gain = past ? 0f : Mathf.Clamp01(g);
            float openings;
            if (seen) openings = LiteOcclusion();
            else if (ListenerInSafeZone)
            {
                // In the stairwell (X is no map, so no path reaches it) the EXIT door's state muffles the steps, and so do the
                // walls between while it still walks up round a corner (the v1 count, where an open leaf is no wall).
                UpdateWallOcclusion();
                openings = Mathf.Max(MuffleOf(map.ExitOpeningCost()), wallOcclusion);
            }
            else openings = MuffleOf(hunter.PathOpeningCost);
            // A peek has the head against the leaf, so the far side comes a little closer (door_vision/60_landing.md §7).
            if (FrontRoomsInspect.PeekActive) openings = Mathf.Max(0f, openings - PeekEar);
            openingMuffle = openings;
            muffle = Mathf.Max(openings, .5f * Mathf.Clamp01((f - 3f) / 21f));
            if (!seen && f > NearBand) muffle = Mathf.Max(muffle, FarMuffle);
            if (coming) muffle = Mathf.Max(0f, muffle - ComingMuffle);
        }

        /// <summary>TR14: the set piece's rig behind the glass: heard as seen, with the pane's muffle (one shut opening) or the distance's.</summary>
        void UpdateBehindGlass()
        {
            if (!audible)
            {
                audible = true;
                FrontRoomsFmod.Note("relay audible (the set piece, behind the glass)");
            }
            audibleClose = true;
            var f = listener != null ? Vector3.Distance(listener.position, transform.position) : NearBand;
            gain = Mathf.Clamp01(f <= NearBand ? GainFloor + (1f - GainFloor) * (1f - f / NearBand) : GainFloor * NearBand / f);
            openingMuffle = MuffleOf(ShutOpeningCost);
            muffle = Mathf.Max(openingMuffle, .5f * Mathf.Clamp01((f - 3f) / 21f));
        }

        /// <summary>Door vision: a Relay seen through a shut door's lite counts as seen, but the leaf still stands between them.
        /// Sight passes only a lited leaf, so the shut lited leaves on the line are what muffles it (0 for a clear view).</summary>
        float LiteOcclusion()
        {
            if (listener == null || Time.time < nextLiteCheck) return liteOcclusion;
            nextLiteCheck = Time.time + .1f;
            var dir = transform.position + Vector3.up * 1.4f - listener.position;
            var dist = dir.magnitude;
            if (dist < .01f) return liteOcclusion;
            var count = Physics.RaycastNonAlloc(listener.position, dir / dist, hits, dist, ~0, QueryTriggerInteraction.Ignore);
            var cost = 0f;
            for (var i = 0; i < count; i++)
            {
                var c = hits[i].collider;
                if (FrontRoomsDoorLite.OfCollider(c) != null && (map == null || !map.IsOpenDoorLeaf(c))) cost += ShutOpeningCost;
            }
            liteOcclusion = MuffleOf(cost);
            return liteOcclusion;
        }

        /// <summary>Path opening cost (FrontRoomsMapPathField: ajar 4, shut 9 per opening) to muffle: 0.3 ajar, 0.55 one shut, 0.85 two or more.</summary>
        static float MuffleOf(float cost)
        {
            if (float.IsInfinity(cost) || float.IsNaN(cost)) return .85f;
            if (cost <= 0f) return 0f;
            if (cost <= 4f) return .3f * cost / 4f;
            if (cost <= 9f) return .3f + .25f * (cost - 4f) / 5f;
            return Mathf.Min(.85f, .55f + .3f * (cost - 9f) / 9f);
        }

        /// <summary>C30 on: the low hum (Relay/Hum) only while the steps are audible, at their gain and muffle. Heard where the steps
        /// are (the entry of its path unseen), glided there so a cell change never jumps it, darker behind (audit space-1, truth-3,
        /// space-9); kept HumHold past the near half, so a flickering sight test never restarts it (lifecycle-1); its caption renewed
        /// while it plays, from where it is heard (a11y-1).</summary>
        const float HumHold = 2f, HumGlide = 6f, HumCaptionEvery = 4f;
        float humHoldUntil, humCaptionAt;
        Vector3 humAt;

        void UpdateHum(float dt)
        {
            if (!FrontRoomsFmod.Ready || listener == null) return;
            // The hum stays the near half's (stage 2, sight, the safe-door beat): far steps come alone.
            if (ListenerInSafeZone) { humHoldUntil = 0f; FrontRoomsFmod.Stop(ref presence); return; }   // never in the stairwell
            var now = Time.time;
            if (audibleClose) humHoldUntil = now + HumHold;
            if (now >= humHoldUntil) { FrontRoomsFmod.Stop(ref presence); return; }   // fades out (AHDSR release)
            var target = HeardAt(transform.position + Vector3.up * 1.2f);
            if (FrontRoomsFmod.Finished(ref presence))
            {
                humAt = target;
                presence = FrontRoomsFmod.Create(SoundIds.RelayHum, humAt);
                if (!presence.isValid()) return;
                if (!idsReady)
                {
                    occlusionId = FrontRoomsFmod.ParameterId(SoundIds.RelayHum, SoundIds.Param.Occlusion);
                    gainId = FrontRoomsFmod.ParameterId(SoundIds.RelayHum, SoundIds.Param.PathGain);
                    behindId = FrontRoomsFmod.ParameterId(SoundIds.RelayHum, SoundIds.Param.Behind);
                    idsReady = true;
                }
                humGain = gain;
                humMuffle = muffle;
                presence.start();
                humCaptionAt = float.NegativeInfinity;
            }
            // F moves a cell at a time: glide the continuous hum so a cell change never steps it.
            humAt = Vector3.MoveTowards(humAt, target, dt * HumGlide);
            humGain = Mathf.MoveTowards(humGain, gain, dt * 1.5f);
            humMuffle = Mathf.MoveTowards(humMuffle, muffle, dt * 2f);
            presence.setParameterByID(gainId, humGain);
            presence.setParameterByID(occlusionId, humMuffle);
            presence.setParameterByID(behindId, BehindOf(humAt));
            FrontRoomsFmod.Move(presence, humAt);
            if (humGain > .001f && now - humCaptionAt >= HumCaptionEvery)
            {
                humCaptionAt = now;
                FrontRoomsFmod.Caption("[LOW HUM]", humAt, HumCaptionEvery + .5f);
            }
        }

        // ------------------------------------------------------------ B3: the chase's start, from its body (2026-12-19)
        // Red 12-19 09:00 「全部按推荐」 (B3; Documentation/Course/CHASE_SIGNALS_RESEARCH.md 4.3-4.4). The lock-on chime still says
        // "seen"; the start of the chase is the Relay's own body, heard as its steps are: the path's level and muffle, darker
        // behind, from its chest in sight, else where its path enters the player's room set. Full: a coil's thump, a relay
        // slamming in, an arc (0.5-0.6 s, up in 10-30 ms); short: the thump and the slam, for a re-lock in the same encounter or
        // within FullCueEvery of the last full one. The S3 set piece may call it too (its rig behind the glass: the pane's muffle).
        public const float FullCueEvery = 30f, ChestHeight = 1.4f;
        static float lastFullCue = float.NegativeInfinity;

        /// <summary>Plays the chase's start from the body; returns whether it was the full one (false: short, or nothing heard).</summary>
        public bool ChaseStart(bool reacquired)
        {
            if (hushed || hunter == null || !(hunter.Released || BehindGlass) || !FrontRoomsFmod.Ready) return false;
            if (!BehindGlass && (!audible || gain <= .001f)) return false;   // never louder than its steps: a cue it could not make
            var full = !reacquired && Time.time - lastFullCue >= FullCueEvery;
            if (full) lastFullCue = Time.time;
            var body = transform.position + Vector3.up * ChestHeight;
            var at = BehindGlass ? body : HeardAt(body);
            FrontRoomsFmod.OneShot(SoundIds.RelayChaseStart, at,
                SoundIds.Param.ChaseCue, (float)(full ? SoundIds.ChaseCue.Full : SoundIds.ChaseCue.Short),
                SoundIds.Param.Occlusion, muffle, SoundIds.Param.PathGain, gain, p4: SoundIds.Param.Behind, v4: BehindOf(at));
            // 叙事设计's words (signed 2026-12-19, ten languages; the table rows land with this): through the pane or a shut door,
            // the muffled ones (S3 teaches the full one). The two with a colon are in Tools/localization/passed_keys.txt.
            var through = BehindGlass || openingMuffle >= MuffleOf(ShutOpeningCost) - .001f;   // a shut opening, not distance (audit truth-4)
            FrontRoomsFmod.Caption(full ? (through ? "[MUFFLED ELECTRIC CLANG: IT GIVES CHASE]" : "[ELECTRIC CLANG: IT GIVES CHASE]")
                                        : (through ? "[MUFFLED ELECTRIC CLANG]" : "[ELECTRIC CLANG]"), at, 2f);
            FrontRoomsFmod.Note("chase start, " + (full ? "full" : "short") + " cue at path gain " + gain.ToString("0.00") +
                                ", muffle " + muffle.ToString("0.00"));
            return full;
        }

        /// <summary>A new run or floor: the next chase's start is a full one again.</summary>
        public static void ResetChaseCue() => lastFullCue = float.NegativeInfinity;

        // ------------------------------------------------------------ W1: the wall giving way near it (2026-12-19)
        // Red 12-19 08:51 「墙面变化选 W1」, 09:13 「暗电路交给 W1 的痕迹」 (CHASE_SIGNALS_RESEARCH.md 3.2-3.3): 3D, heard only near,
        // about 15 m of path, muffled as its steps are; it replaces §9.7's relay clack, which was never built. Nothing raises it
        // yet: W1's look is 游戏视觉's, its triggers 关卡设计's; the director binds their hook when it lands.
        public const float WallNear = 3f, WallReach = 15f;

        /// <summary>Its caption only where it is heard over the room, as the scuff's: PathGain at least this, 12 m of path (NRT
        /// 12-19, laptop band: 12 m about level with the chase room, 14 m 10 dB under it; S3's stand trace seen from the reception,
        /// 14 m through the glass, 17 dB under the room, so none there; its glass stop, 1.5-3 m through the pane, 11-12 dB over).</summary>
        public const float WallHeardGain = .25f;

        /// <summary>The wall sound's level from its path: 1 within WallNear, 0 by WallReach (the bank shapes it in dB).</summary>
        public static float WallGain(float pathMetres) =>
            pathMetres <= WallNear ? 1f : pathMetres >= WallReach ? 0f : 1f - (pathMetres - WallNear) / (WallReach - WallNear);

        /// <summary>Crack: W1's live change beside the Relay; Settle: a trace left where it stayed. `at` is the wall's point. Behind
        /// the set piece's glass (S3) it is heard as its steps there are: the straight distance, the pane's muffle at least.</summary>
        public bool WallDamage(Vector3 at, SoundIds.WallKind kind)
        {
            if (hushed || hunter == null || !FrontRoomsFmod.Ready) return false;
            float g, m;
            if (BehindGlass)
            {
                g = WallGain(listener != null ? Vector3.Distance(listener.position, at) : WallReach);
                m = Mathf.Max(MuffleOf(ShutOpeningCost), muffle);
            }
            else
            {
                if (!hunter.Released) return false;
                var f = hunter.PathDistanceToPlayer;
                if (float.IsInfinity(f) || float.IsNaN(f)) return false;   // past the path field: no path brings it (audit truth-1)
                g = WallGain(f + Vector3.Distance(at, transform.position));   // the wall is beside it: its path, then the step across
                m = audible ? muffle : MuffleOf(hunter.PathOpeningCost);
                at = HeardAt(at);   // where its steps are heard (audit space-1)
            }
            if (g <= .001f) return false;
            FrontRoomsFmod.OneShot(SoundIds.RelayWallDamage, at, SoundIds.Param.WallKind, (float)kind,
                SoundIds.Param.Occlusion, m, SoundIds.Param.PathGain, g);
            if (g >= WallHeardGain)   // 叙事设计's words, signed 12-19 11:51 (painted peel); never for a sound under the room
                FrontRoomsFmod.Caption(kind == SoundIds.WallKind.Settle ? "[CHIPS FALL]" : "[WALL TEARS]", at, 1.5f);
            return true;
        }

        /// <summary>One dragged step where it stands, at the steps' level and muffle: L11's stop at the stairwell door, RELAY 9.4's scuff-and-turn. False if it could not be heard.</summary>
        public bool Scuff(Vector3 feet, string note) => Scuff(feet, note, out _);

        /// <summary>As Scuff; `heard` is where it was heard (the entry of its path unseen, audit space-1), for the caller's caption.</summary>
        public bool Scuff(Vector3 feet, string note, out Vector3 heard)
        {
            heard = feet;
            if (hushed || hunter == null || !hunter.Released || !audible || gain <= .001f) return false;
            var damp = dampnessAt != null ? dampnessAt(feet) : .4f;
            heard = HeardAt(feet);
            FrontRoomsFmod.OneShot(SoundIds.RelayFootstep, heard,
                SoundIds.Param.RelayGait, (float)SoundIds.RelayGait.Drag, SoundIds.Param.Occlusion, muffle, SoundIds.Param.Dampness, damp,
                p4: SoundIds.Param.PathGain, v4: gain, p5: SoundIds.Param.Behind, v5: BehindOf(heard));
            FrontRoomsFmod.Note(note);
            return true;
        }

        // ------------------------------------------------------------ its body besides the steps (Red's mix, 2026-12-19 22:52)
        // The load on its back on the ceiling grid, a door frame taking its weight, the wood under its hand at a shut door it
        // listens at. All three are heard exactly as its steps are (audible, PathGain, muffle, the entry of its path), so none of
        // them says "near" through a wall. The rig raises a brush every half second while it is pinned, and a squeeze several
        // times a crossing: one in BrushEvery, and one a crossing, are enough to be noticed and not a machine's rattle.
        const float BrushEvery = 3f, SqueezeEvery = 2.5f, LeanWithin = 1.8f, LeanWait = 8f, LeanAgain = 1.15f;
        float nextBrush, nextSqueeze, leanUntil, leanAt;
        bool leaning;
        int leans;
        Vector3 leanDoor;

        void OnCeilingBrush(Vector3 at)
        {
            if (Time.time < nextBrush || !BodySound(SoundIds.RelayCeilingBrush, at, "[CEILING RATTLES]")) return;
            nextBrush = Time.time + BrushEvery * Random.Range(1f, 1.6f);
        }

        void OnSqueeze(Vector3 at, float squeeze)
        {
            if (Time.time < nextSqueeze || !BodySound(SoundIds.RelayDoorSqueeze, at, "[DOOR CREAKS]")) return;
            nextSqueeze = Time.time + SqueezeEvery;
        }

        /// <summary>RELAY 10: it has come to a shut door it may not open (FrontRoomsMapHunter.DoorWalled, raised as it turns to walk up
        /// to it). The wood creaks once it stands there, and once more while it listens (WallListenSeconds, 2 s).</summary>
        public void ListenAt(Vector3 door)
        {
            leaning = true;
            leans = 0;
            leanDoor = door;
            leanUntil = Time.time + LeanWait;
            leanAt = 0f;
        }

        void UpdateLean()
        {
            if (!leaning) return;
            var now = Time.time;
            if (now > leanUntil || hunter == null || !hunter.Released) { leaning = false; return; }
            var to = leanDoor - transform.position;
            to.y = 0f;
            if (leanAt <= 0f)
            {
                if (to.magnitude > LeanWithin || speed > .35f) return;   // still walking up to it
                leanAt = now + .25f;
                leanUntil = now + 2f;
                return;
            }
            if (to.magnitude > LeanWithin) { leaning = false; return; }   // it has gone
            if (now < leanAt) return;
            BodySound(SoundIds.RelayDoorLean, new Vector3(leanDoor.x, transform.position.y + 1.2f, leanDoor.z), "[DOOR CREAKS]");
            leanAt = now + LeanAgain;
            if (++leans >= 2) leaning = false;
        }

        /// <summary>RELAY 5 / C12: its frame step over a window, heard as its steps are, words only in the near half (audit space-2, relay-2).</summary>
        public void WindowStep(Vector3 crossing) => BodySound(SoundIds.RelayWindowStep, crossing + Vector3.up * .9f, "[IT CLIMBS THROUGH A WINDOW]");

        /// <summary>A sound it makes in the world where it stands (a door it strikes or breaks), heard by its path as its steps are
        /// (audit space-2, space-3, truth-5): at the entry of its path into the player's room set unless seen; muffled by the shut
        /// openings on that path, leaving out `ownCost` (the struck leaf sounds on both of its sides); quieter by the path's extra
        /// length over the straight line to where it is heard (inverse distance, levelDb at most 0, so the near loudness is the
        /// event's own). False while hushed or past the path field's reach unseen (no path brings it). pathMetres: for its words.</summary>
        public bool HeardWorld(Vector3 at, float ownCost, out Vector3 heard, out float occlusion, out float levelDb, out float behind, out float pathMetres)
        {
            heard = at;
            occlusion = levelDb = behind = 0f;
            pathMetres = 0f;
            if (hushed || hunter == null || !hunter.Released || listener == null) return false;
            var f = hunter.PathDistanceToPlayer;
            var cost = hunter.PathOpeningCost;
            if (hunter.PlayerSeesRelay) f = -1f;   // seen: from where it is, the straight line
            else if (float.IsInfinity(f) || float.IsNaN(f))
            {
                if (!ListenerInSafeZone) return false;
                UpdateWallOcclusion();
                occlusion = Mathf.Max(MuffleOf(map.ExitOpeningCost()), wallOcclusion);
                f = -1f;
            }
            else
            {
                heard = HeardAt(at);
                occlusion = MuffleOf(float.IsInfinity(cost) || float.IsNaN(cost) ? cost : Mathf.Max(0f, cost - ownCost));
            }
            var straight = Vector3.Distance(listener.position, heard);
            pathMetres = Mathf.Max(straight, f - ownCost);
            levelDb = Mathf.Clamp(20f * Mathf.Log10(Mathf.Max(straight, 1f) / Mathf.Max(pathMetres, 1f)), -40f, 0f);
            behind = BehindOf(heard);
            return true;
        }

        /// <summary>FrontRoomsMapPathField's cost of one shut opening (a struck leaf, for HeardWorld).</summary>
        public const float ShutLeafCost = ShutOpeningCost;

        /// <summary>FrontRoomsCasterChair.Pushed, RelayShove: its boot sweeps a chair out of the way (FrontRoomsChairSound).</summary>
        public void ChairShove(Vector3 at) => BodySound(SoundIds.RelayChairShove, at, "[CHAIR SHOVED ASIDE]");

        /// <summary>A sound of its body at a point, at the steps' level and muffle. False when its steps could not be heard either.</summary>
        bool BodySound(string path, Vector3 at, string caption)
        {
            if (hushed || hunter == null || !(hunter.Released || BehindGlass) || !audible || gain <= .001f || !FrontRoomsFmod.Ready) return false;
            var heard = BehindGlass ? at : HeardAt(at);
            FrontRoomsFmod.OneShot(path, heard, SoundIds.Param.Occlusion, muffle, SoundIds.Param.PathGain, gain, SoundIds.Param.Behind, BehindOf(heard));
            // Words only where it stands out from the steps: in the near half (stage 2, sight), its own gain at least the near band's floor.
            if (audibleClose && gain >= GainFloor) FrontRoomsFmod.Caption(caption, heard, 1.5f);
            return true;
        }

        // ------------------------------------------------------------ C30 off: the v1 presence drone, unchanged
        void UpdateWallOcclusion()
        {
            if (listener == null || Time.time < nextOcclusionCheck) return;
            nextOcclusionCheck = Time.time + .1f;
            var from = listener.position;
            var to = transform.position + Vector3.up * 1.4f;
            var dir = to - from;
            var dist = dir.magnitude;
            if (dist < .01f) return;
            var count = Physics.RaycastNonAlloc(from, dir / dist, hits, dist, ~0, QueryTriggerInteraction.Ignore);
            var walls = 0;
            for (var i = 0; i < count; i++)
            {
                var c = hits[i].collider;
                if (c.transform.IsChildOf(transform)) continue;
                // Count only the map's walls, doors and windows, and not an open door's leaf (the hunter's own test).
                if (map != null ? !map.IsArchitecture(c) || map.IsOpenDoorLeaf(c) : c.transform.IsChildOf(listener)) continue;
                walls++;
            }
            var target = walls == 0 ? 0f : walls == 1 ? .55f : .85f;
            wallOcclusion = Mathf.MoveTowards(wallOcclusion, target, .35f);
        }

        void UpdatePresenceV1(bool released)
        {
            if (!FrontRoomsFmod.Ready || listener == null) return;
            if (!released) { FrontRoomsFmod.Stop(ref presence); return; }
            if (FrontRoomsFmod.Finished(ref presence))
            {
                presence = FrontRoomsFmod.Create(SoundIds.RelayPresence, transform.position);
                FrontRoomsFmod.Caption("[LOW DRONE]", null, 3f);
                if (!presence.isValid()) return;
                if (!idsReady)
                {
                    proximityId = FrontRoomsFmod.ParameterId(SoundIds.RelayPresence, SoundIds.Param.Proximity);
                    occlusionId = FrontRoomsFmod.ParameterId(SoundIds.RelayPresence, SoundIds.Param.Occlusion);
                    idsReady = true;
                }
                presence.start();
            }
            var proximity = 1f - Mathf.Clamp01(Vector3.Distance(listener.position, transform.position) / 30f);
            presence.setParameterByID(proximityId, proximity);
            presence.setParameterByID(occlusionId, wallOcclusion);
            FrontRoomsFmod.Move(presence, transform.position + Vector3.up * 1.2f);
        }
    }
}
