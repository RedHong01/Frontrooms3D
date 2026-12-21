using System.Collections.Generic;
using FMOD.Studio;
using FMODUnity;
using FrontRooms.Map;
using UnityEngine;
using UnityEngine.SceneManagement;

namespace FrontRooms.Audio
{
    /// <summary>
    /// Owns the FMOD side of the game without editing gameplay code:
    /// - starts the room tone (hum + air) and keeps the listener on the camera;
    /// - finds doors, lamps, the player and the Relay rig and attaches sound to them;
    /// - subscribes to the game's events (map run, doors, glass, keys, the Relay);
    /// - drives the global mix parameters (Tension, Zone) and the subjective layer.
    /// While FMOD is ready it mutes the legacy Unity audio; if FMOD is missing or
    /// fails, it stays inert and the legacy audio keeps playing.
    /// </summary>
    public sealed class FrontRoomsSoundDirector : MonoBehaviour
    {
        public static FrontRoomsSoundDirector Instance { get; private set; }

        // C30 (asked of Red through 系统设计, 2026-10-22): RELAY §13 items 3 and 5 now, or with v2. Off is the v1
        // behaviour, unchanged. HumByStage: the Relay's low hum only at warning stage 2 or in sight (Relay/Hum), in place
        // of the always-on Relay/Presence drone. TensionByStage: Tension from the warning stage, in place of the state
        // weight x straight-line proximity.
        public static readonly bool HumByStage = true, TensionByStage = true;

        [SerializeField] bool muteLegacyUnityAudio = true;
        [SerializeField] int fixtureVoices = 4;
        // Every fixture voice plays the same recorded loop. Started in the same frame they stay
        // sample-locked and add up in phase (6 lamps measured +12 dB over one, louder than the
        // player's steps). Starting them a non-multiple of the 4 s loop apart de-phases them.
        const float FixtureStagger = .53f;
        // FrontRoomsRoomStream names its double door's pivots so (read-only to the audio layer).
        const string StreamLeftHinge = "double door left hinge", StreamRightHinge = "double door right hinge";
        [SerializeField] float fixtureRadius = 9f;   // Ambience/Fixture's max: no voice on a lamp it cannot sound (audit space-8)

        bool started, legacyRestored;
#if UNITY_WEBGL && !UNITY_EDITOR
        bool webUnlocked;
#endif
        float nextDiscover, nextFixtureUpdate, tension;
        EventInstance humBed, airBed, breath, heartbeat, windowStress, sashStrain;
        PARAMETER_ID staminaId, arousalId, stressProgressId, sashProgressId, groanId;
        bool groanIdReady;
        float groan, groanSent, lastChase = float.NegativeInfinity;
        // RELAY §9.4: the heartbeat comes from exertion and the chase only, and fades over 3 s after a chase.
        const float ChaseFade = 3f;
        bool runIdsReady;

        FrontRoomsMapWorld map;
        FrontRoomsMapHunter relay;
        bool caught;
        bool keyInLock;   // the unlock shot's key, from its insert to its withdraw
        FrontRoomsMapWorld.Door unlockExit;   // the unlock shot's door when it is the EXIT: its knob beat is the crash bar
        FrontRoomsExitChain exitChain;        // the map's A13 dresser: its unlock cut carries the EXIT's padlock and chain
        float pinTicksAt = -1f;               // the cut's last pin tick (game time): the five are one take
        Vector3 sashAt;                       // the latch being pried (it is gone by the time the sash gives)
        float railFirstAt = -1f, railLastAt = -1f;   // a shatter's meeting rails landing on the sill (game time)
        Vector3 railAt;
        float magnetLandAt = -1f;             // V7a: a foil's reed magnet sheared off by the pry lands on the sill (game time)
        Vector3 magnetAt;
        int chainRuns;                        // the cut's Exit.ChainRun since the release: the second is the haul through the staple
        readonly HashSet<FrontRoomsRunRig> runRigs = new HashSet<FrontRoomsRunRig>();
        // A Run! B room's fluorescent wraparounds (游戏视觉's rig, CR-S4): they hum while armed and go dark at MainsDropped.
        const string RunWrapLight = "run b wrap light";
        float nextBedCheck;
        Transform listener;
        FrontRoomsPlayerFootsteps player;
        FrontRoomsRelaySound relayBody;
        readonly HashSet<FrontRoomsStairwell> stairwells = new HashSet<FrontRoomsStairwell>();
        // The stairwell's own Foley: a private generator, so a sound never moves the game's random sequence.
        readonly System.Random stairRandom = new System.Random();
        EventInstance northLeak;
        GridCoord farDoorCell;
        bool farDoorCellSet;
        float farSlamAt = -1f, nextWhistle;
        bool exitShutting;
        const float FarSlamChance = .6f;
        Vector3 lastBlowDoor;
        int blowCount;
        float stopLimitAt = -1f;   // the leaf reaches the wall (OnDoorBroken); game time, so a pause holds it
        Vector3 stopLimitPosition;
        float lastStressProgress;

        readonly HashSet<Transform> seen = new HashSet<Transform>();   // cleared per scene; no global id table grows (audit cost-2)
        readonly List<GameObject> roots = new List<GameObject>(32);
        readonly List<Transform> scan = new List<Transform>(4096);

        // Lamps: discovered Light components, read-only.
        readonly List<Light> lamps = new List<Light>(256);
        readonly List<float> lampMax = new List<float>(256);
        readonly List<float> lampPrev = new List<float>(256);
        readonly List<float> lampNextEvent = new List<float>(256);
        readonly List<bool> lampRun = new List<bool>(256);      // a Run! B wraparound (RunWrapLight): its own re-strike reading
        readonly List<float> lampUpAt = new List<float>(256);   // Run! wraps: -2 dark (armed), the time it came up, -1 lit
        EventInstance[] fixtureVoice;
        int[] fixtureLamp;
        float[] fixtureStartAt;
        bool[] fixtureStarted;
        int[] nearest;
        float[] nearestDistance;
        PARAMETER_ID fixtureLevelId;
        bool fixtureIdReady;

        [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.AfterSceneLoad)]
        static void Boot()
        {
            var tracing = System.Array.IndexOf(System.Environment.GetCommandLineArgs(), "-audioTrace") >= 0;
            if (Instance != null || (Application.isBatchMode && !tracing)) return;
            FrontRoomsFmod.Tracing = tracing;
            var go = new GameObject("FrontRooms Sound Director");
            DontDestroyOnLoad(go);
            go.AddComponent<FrontRoomsSoundDirector>();
            if (FrontRoomsAudioCapture.Requested) go.AddComponent<FrontRoomsAudioCapture>();
        }

        void Awake()
        {
            Instance = this;
            fixtureVoice = new EventInstance[fixtureVoices];
            fixtureLamp = new int[fixtureVoices];
            fixtureStartAt = new float[fixtureVoices];
            fixtureStarted = new bool[fixtureVoices];
            nearest = new int[fixtureVoices];
            nearestDistance = new float[fixtureVoices];
            for (var i = 0; i < fixtureVoices; i++) fixtureLamp[i] = -1;
            // The in-game phone's sounds (交互设计's FrontRoomsPhone events): its own component, beside the director.
            gameObject.AddComponent<FrontRoomsPhoneSound>();
            // Hiding's sounds (交互设计's hide events, 游戏视觉's supply closet; Red's 12-18 round): their own component too.
            gameObject.AddComponent<FrontRoomsHideSound>();
            // The office terminals' boot (游戏视觉's BootSound; Red's mix of 2026-12-19): their own component too.
            gameObject.AddComponent<FrontRoomsTerminalSound>();
            // Office chairs on casters and the pull-out's beats (游戏视觉's hooks; Red 2026-12-19): the same.
            chairs = gameObject.AddComponent<FrontRoomsChairSound>();
            // The black and white round the Relay (游戏视觉's FrontRoomsWarnLook; Red 2026-12-20): the same.
            gameObject.AddComponent<FrontRoomsWarnSound>();
            // The building's air: ceiling diffusers, a far air handler, a pipe in the wall (Red 2026-12-20, the lamps step back): the same.
            gameObject.AddComponent<FrontRoomsVentSound>();
        }

        /// <summary>The ears (the camera's listener), for sounds placed by the player (FrontRoomsPhoneSound).</summary>
        internal Transform Ears => listener;

        FrontRoomsChairSound chairs;
        /// <summary>The Relay's own sounds, while it is in the scene (the chair it shoves).</summary>
        internal FrontRoomsRelaySound RelayBody => relayBody;

        /// <summary>The Relay caught the player: everything has been cut to silence.</summary>
        internal bool Caught => caught;

        /// <summary>The run's map, while there is one (FrontRoomsWarnSound reads its ways).</summary>
        internal FrontRoomsMapWorld Map => map;

        /// <summary>The listener stands in the stairwell, where nothing warns.</summary>
        internal bool InSafeZone => ListenerInSafeZone();

        void OnEnable()
        {
            FrontRooms3DGame.MapRunStarted += OnMapRunStarted;
            FrontRooms3DGame.MapRunEnded += OnMapRunEnded;
            FrontRooms3DGame.PlayerClimbed += OnPlayerClimbed;
            FrontRooms3DGame.Paused += OnPaused;
            FrontRooms3DGame.Inspecting += OnInspecting;
            FrontRooms3DGame.ReaderHolding += OnReaderHolding;
            FrontRooms3DGame.WarnBurst += OnWarnBurst;
            FrontRooms3DGame.SetPieceChargeStarted += OnSetPieceCharge;
            FrontRoomsRelayTraces.WallMarked += OnWallMarked;
            FrontRoomsWarnLamps.WarnPhase += OnWarnPhase;
            FrontRoomsDoorShot.Beat += OnDoorShotBeat;
            FrontRoomsExitUnlockCut.Cue += OnExitUnlockCue;
            FrontRoomsRunRigBinder.RigBuilt += OnRunRigBuilt;
            FrontRoomsWindowSash.RailsDropped += OnSashRailsDropped;
            FrontRoomsWindowFoil.PartDropped += OnFoilPartDropped;
            FrontRoomsRunRigBinder.RigDropped += OnRunRigDropped;
            FrontRoomsDoorBreakVisual.DoorStageChanged += OnDoorStageChanged;
            FrontRoomsKeyHud.SoundCue += OnHudSoundCue;
#if FRONTROOMS_RELAY_V2
            FrontRooms3DGame.RelayCallTick += OnRelayCallTick;
            FrontRooms3DGame.RelayHumReturns += OnRelayHumReturns;
#endif
            SceneManager.sceneLoaded += OnSceneLoaded;
        }

        void OnDisable()
        {
            FrontRooms3DGame.MapRunStarted -= OnMapRunStarted;
            FrontRooms3DGame.MapRunEnded -= OnMapRunEnded;
            FrontRooms3DGame.PlayerClimbed -= OnPlayerClimbed;
            FrontRooms3DGame.Paused -= OnPaused;
            FrontRooms3DGame.Inspecting -= OnInspecting;
            FrontRooms3DGame.ReaderHolding -= OnReaderHolding;
            FrontRooms3DGame.WarnBurst -= OnWarnBurst;
            FrontRooms3DGame.SetPieceChargeStarted -= OnSetPieceCharge;
            FrontRoomsRelayTraces.WallMarked -= OnWallMarked;
            FrontRoomsWarnLamps.WarnPhase -= OnWarnPhase;
            EndEpisode();
            FrontRoomsDoorShot.Beat -= OnDoorShotBeat;
            FrontRoomsExitUnlockCut.Cue -= OnExitUnlockCue;
            FrontRoomsRunRigBinder.RigBuilt -= OnRunRigBuilt;
            FrontRoomsWindowSash.RailsDropped -= OnSashRailsDropped;
            FrontRoomsWindowFoil.PartDropped -= OnFoilPartDropped;
            FrontRoomsRunRigBinder.RigDropped -= OnRunRigDropped;
            foreach (var r in runRigs) if (r != null) Unhook(r);
            runRigs.Clear();
            FrontRoomsDoorBreakVisual.DoorStageChanged -= OnDoorStageChanged;
            FrontRoomsKeyHud.SoundCue -= OnHudSoundCue;
#if FRONTROOMS_RELAY_V2
            FrontRooms3DGame.RelayCallTick -= OnRelayCallTick;
            FrontRooms3DGame.RelayHumReturns -= OnRelayHumReturns;
#endif
            foreach (var s in stairwells) if (s != null) { s.NorthDoorLatched -= OnNorthDoorLatched; s.NorthDoorMoved -= OnNorthDoorMoved; }
            stairwells.Clear();
            phoneReading = false;
            OnPaused(false);
            OnInspecting(false);
            SceneManager.sceneLoaded -= OnSceneLoaded;
            OnMapRunEnded();
            StopRoomTone(true);
            if (fixtureVoice != null) for (var i = 0; i < fixtureVoices; i++) FrontRoomsFmod.Stop(ref fixtureVoice[i], true);
            if (muteLegacyUnityAudio) AudioListener.volume = 1f;
            if (FrontRoomsFmod.Tracing)
            {
                var args = System.Environment.GetCommandLineArgs();
                var seed = System.Array.IndexOf(args, "-autopilotSeed");
                var name = seed >= 0 && seed + 1 < args.Length ? "trace_seed" + args[seed + 1] + ".txt" : "trace.txt";
                FrontRoomsFmod.WriteTrace(System.IO.Path.Combine(System.IO.Directory.GetParent(Application.dataPath).FullName,
                    "Verification", "audio", name));
            }
        }

        void OnSceneLoaded(Scene scene, LoadSceneMode mode)
        {
            seen.Clear();
            lamps.Clear(); lampMax.Clear(); lampPrev.Clear(); lampNextEvent.Clear(); lampRun.Clear(); lampUpAt.Clear();
            lampCell.Clear(); lampVoicedPass.Clear(); lampCellMap = null;
            for (var i = 0; i < fixtureVoices; i++) fixtureLamp[i] = -1;
            listener = null;
            player = null;
            relayBody = null;
            nextDiscover = 0f;
            if (started) StartRoomTone();
            if (FrontRoomsFmod.Ready)
            {
                try { RuntimeManager.GetBus(SoundIds.BusReverb).setMute(false); }   // a catch muted it (audit mix-4)
                catch (System.Exception e) { Debug.LogWarning("[FrontRoomsAudio] reverb unmute: " + e.Message); }
            }
        }

        void Update()
        {
            UnlockWebAudio();
            FrontRoomsFmod.EnsureStarted();
            if (FrontRoomsFmod.Failed)
            {
                // FMOD broke mid-session: the sound is off from here (Unity's own audio is disabled in AudioManager; audit robust-1).
                if (started && muteLegacyUnityAudio && !legacyRestored) { AudioListener.volume = 1f; legacyRestored = true; }
                return;
            }
            var now = Time.unscaledTime;
            if (now >= nextDiscover) { nextDiscover = now + 1f; Discover(); }   // attach to the scene before FMOD is ready
            if (!FrontRoomsFmod.Ready) return;
            if (!started)
            {
                started = true;
                if (muteLegacyUnityAudio) AudioListener.volume = 0f;
                StartRoomTone();
                var stamp = FrontRoomsFmod.SoundSetStamp();
                FrontRoomsFmod.Note("ready; sound set " + stamp);
                Debug.Log("[FrontRoomsAudio] FMOD ready: " + stamp + ". Room tone on; Unity audio is off, so everything heard is FMOD.");
            }
            if (!caught && now >= nextBedCheck) { nextBedCheck = now + 1f; StartRoomTone(); }   // restarts a bed FMOD finished
            EnsureRunVoices();
            // Caught cuts everything to silence: the lamps must not come back under the tinnitus.
            if (!caught && now >= nextFixtureUpdate) { nextFixtureUpdate = now + .2f; UpdateFixtures(); }
            // EXAMINE (S1): a pausing close-up holds the director's tension slide and the subjective layer where they were.
            if (!InspectFrozen)
            {
                UpdateGlobals(Time.unscaledDeltaTime);
                UpdateSubjective();
            }
            UpdateGroan();
            UpdateChaseBed();
            UpdateSetPieceWall();
#if FRONTROOMS_RELAY_V2
            UpdateHumStrain();
#endif
            // The pause screen holds the stairwell's clocks: no whistles queued on the paused AMB bus to burst at resume (audit lifecycle-4).
            if (pausedNow) { if (stairPausedAt < 0f) stairPausedAt = now; }
            else
            {
                if (stairPausedAt >= 0f)
                {
                    var held = now - stairPausedAt;
                    nextWhistle += held;
                    if (farSlamAt >= 0f) farSlamAt += held;
                    stairPausedAt = -1f;
                }
                UpdateStairwell(now);
            }
            UpdateExitCloser();
            if (stopLimitAt >= 0f && Time.time >= stopLimitAt)
            {
                stopLimitAt = -1f;
                if (!caught) FrontRoomsFmod.OneShot(SoundIds.DoorStopLimit, stopLimitPosition, SoundIds.Param.Impact, 1f);
            }
            if (railFirstAt >= 0f && Time.time >= railFirstAt)
            {
                railFirstAt = -1f;
                if (!caught) FrontRoomsFmod.OneShot(SoundIds.WindowSashRailLand, railAt);
            }
            if (railLastAt >= 0f && Time.time >= railLastAt)
            {
                railLastAt = -1f;
                if (!caught) FrontRoomsFmod.OneShot(SoundIds.WindowSashRailLand, railAt);
            }
            if (magnetLandAt >= 0f && Time.time >= magnetLandAt)
            {
                magnetLandAt = -1f;
                if (!caught) FrontRoomsFmod.OneShot(SoundIds.WindowFoilMagnet, magnetAt);
            }
        }

        // ------------------------------------------------------------ room tone
        void StartRoomTone()
        {
            if (FrontRoomsFmod.Finished(ref humBed))
            {
                humBed = FrontRoomsFmod.Create2D(SoundIds.HumBed);
                if (humBed.isValid()) humBed.start();
#if FRONTROOMS_RELAY_V2
                strainSent = -1f;   // a new voice: UpdateHumStrain sets its volume and pitch again
#endif
            }
            if (FrontRoomsFmod.Finished(ref airBed)) { airBed = FrontRoomsFmod.Create2D(SoundIds.AirBed); if (airBed.isValid()) airBed.start(); }
        }

        void StopRoomTone(bool immediate)
        {
            FrontRoomsFmod.Stop(ref humBed, immediate);
            FrontRoomsFmod.Stop(ref airBed, immediate);
        }

        // ------------------------------------------------------------ discovery
        void Discover()
        {
            if (listener == null)
            {
                // The ears are the camera. FMOD's setup wizard can replace the scene's Unity
                // AudioListener with a StudioListener, so accept either, and add the FMOD one only if missing.
                var unityListener = FindAnyObjectByType<AudioListener>();
                var fmodListener = FindAnyObjectByType<StudioListener>();
                var ears = unityListener != null ? unityListener.transform : fmodListener != null ? fmodListener.transform : null;
                if (ears != null)
                {
                    listener = ears;
                    if (!FrontRoomsFmod.Failed && listener.GetComponent<StudioListener>() == null)
                        listener.gameObject.AddComponent<StudioListener>();
                }
            }
            // Exactly one FMOD listener: two would make FMOD blend 3D positions between two pairs of ears.
            if (listener != null)
                foreach (var extra in FindObjectsByType<StudioListener>(FindObjectsSortMode.None))
                    if (extra.enabled && extra.transform != listener)
                    {
                        extra.enabled = false;
                        FrontRoomsFmod.Note("disabled extra FMOD listener on " + extra.gameObject.name);
                    }

            if (player == null)
            {
                var body = FindAnyObjectByType<CharacterController>();
                if (body != null)
                {
                    player = body.GetComponent<FrontRoomsPlayerFootsteps>();
                    if (player == null) player = body.gameObject.AddComponent<FrontRoomsPlayerFootsteps>();
                    player.surfaceAt = SurfaceAt;
                    player.dampnessAt = DampnessAt;
                }
            }

            if (relayBody == null)
            {
                var rig = FindAnyObjectByType<FrontRoomsRelayRig>();
                if (rig != null)
                {
                    relayBody = rig.GetComponent<FrontRoomsRelaySound>();
                    if (relayBody == null) relayBody = rig.gameObject.AddComponent<FrontRoomsRelaySound>();
                }
            }
            if (relayBody != null) { relayBody.hunter = relay; relayBody.map = map; relayBody.listener = listener; relayBody.dampnessAt = DampnessAt; }

            // Sounding screens (tutorial T6 / S1-S5): a screen's SoundRole is set by its owner when it is attached, so
            // look for them on every pass rather than once per transform.
            foreach (var screen in FindObjectsByType<FrontRoomsScreenVideo>(FindObjectsSortMode.None))
            {
                if (screen.SoundRole == FrontRoomsScreenSoundRole.None) continue;
                var sound = screen.GetComponent<FrontRoomsScreenSound>();
                if (sound == null) { sound = screen.gameObject.AddComponent<FrontRoomsScreenSound>(); sound.screen = screen; }
                sound.listener = listener;
                sound.map = map;
            }

            // A run has two stairwells at once, the one it started in and the EXIT's, and they outlive each floor.
            foreach (var s in FindObjectsByType<FrontRoomsStairwell>(FindObjectsSortMode.None))
                if (stairwells.Add(s)) { s.NorthDoorLatched += OnNorthDoorLatched; s.NorthDoorMoved += OnNorthDoorMoved; }

            // Doors and lamps are built at runtime (chunks, pooled rooms): attach once per new transform.
            var scene = SceneManager.GetActiveScene();
            scene.GetRootGameObjects(roots);
            for (var r = 0; r < roots.Count; r++)
            {
                roots[r].GetComponentsInChildren(true, scan);
                for (var i = 0; i < scan.Count; i++)
                {
                    var t = scan[i];
                    if (!seen.Add(t)) continue;
                    var name = t.name;
                    if (name.StartsWith("Door hinge"))
                        Attach(t, FrontRoomsDoorSound.Mode.Manual, 95f);
                    else if (name == StreamLeftHinge || name == StreamRightHinge)
                    {
                        // The stream's double door swings on a script, both leaves at once: one recorded swing
                        // per leaf. The left leaf leads, the right follows (other takes, 28 ms later), so a pair
                        // is two leaves, never one sound doubled.
                        var door = Attach(t, FrontRoomsDoorSound.Mode.Stream, 88f);
                        if (door == null) continue;
                        var left = name == StreamLeftHinge;
                        door.pairedHinge = t.parent != null ? t.parent.Find(left ? StreamRightHinge : StreamLeftHinge) : null;
                        door.leaf = left || door.pairedHinge == null ? SoundIds.Leaf.Lead : SoundIds.Leaf.Follow;
                    }
                    else if (name == "Light" || name.StartsWith("fluorescent light") || name.StartsWith(RunWrapLight))
                    {
                        var light = t.GetComponent<Light>();
                        if (light != null)
                        {
                            lamps.Add(light); lampMax.Add(Mathf.Max(.01f, light.intensity)); lampPrev.Add(-1f); lampNextEvent.Add(0f);
                            lampRun.Add(name.StartsWith(RunWrapLight)); lampUpAt.Add(-1f);
                        }
                    }
                }
            }
        }

        static FrontRoomsDoorSound Attach(Transform hinge, FrontRoomsDoorSound.Mode mode, float limit)
        {
            if (hinge.GetComponent<FrontRoomsDoorSound>() != null) return null;
            var door = hinge.gameObject.AddComponent<FrontRoomsDoorSound>();
            door.mode = mode;
            door.openLimit = limit;
            return door;
        }

        SoundIds.Surface SurfaceAt(Vector3 feet)
        {
            if (map == null) return SoundIds.Surface.Carpet;
            var cell = map.CellOf(feet);
            if (map.InStairwell(cell)) return SoundIds.Surface.Metal;             // C22's steel pan stairs
            if (map.InStation(cell)) return SoundIds.Surface.VCT;                 // the station's hard floor
            if (map.RunRoomAt(cell) != null) return SoundIds.Surface.VCT;         // CR-S1: a Run! room's glossy VCT
            if (map.InStartArea(cell)) return SoundIds.Surface.Carpet;            // the title's stream rooms: Level 0
            var zone = map.ZoneOf(cell);
            return zone.theme == ZoneTheme.Office ? SoundIds.Surface.CarpetTile : SoundIds.Surface.Carpet;
        }

        /// <summary>
        /// How wet the floor is underfoot. The map has no water data yet, so the
        /// zone stands in: low ceilings hold the deep, sticky carpet; offices are
        /// glue-down tile and nearly dry. Puddles would return 0.8-1 here.
        /// </summary>
        float DampnessAt(Vector3 feet)
        {
            if (map == null) return .4f;
            var cell = map.CellOf(feet);
            if (map.InStartArea(cell)) return .4f;
            var zone = map.ZoneOf(cell);
            if (zone.theme == ZoneTheme.Office) return .15f;
            return zone.height == ZoneHeight.Low ? .55f : zone.height == ZoneHeight.Tall ? .3f : .4f;
        }

        // ------------------------------------------------------------ lamps
        // Scripts reloaded during Play (Unity's "Recompile And Continue Playing"): FMOD's EventInstance is not serialisable, so
        // the voice array comes back null while the plain arrays survive, and UpdateFixtures threw every frame (Red's Editor
        // 2026-12-05). The fixture voices start afresh; the old instances end with Play.
        void EnsureFixtureArrays()
        {
            if (fixtureVoice != null && fixtureLamp != null && fixtureStartAt != null && fixtureStarted != null && nearest != null && nearestDistance != null) return;
            fixtureVoice = new EventInstance[fixtureVoices];
            fixtureLamp = new int[fixtureVoices];
            fixtureStartAt = new float[fixtureVoices];
            fixtureStarted = new bool[fixtureVoices];
            nearest = new int[fixtureVoices];
            nearestDistance = new float[fixtureVoices];
            for (var i = 0; i < fixtureVoices; i++) fixtureLamp[i] = -1;
            if (Instance == null) Instance = this;
        }

        // The lamps' voices (audit space-8, truth-6, lifecycle-3): only lamps in the listener's room set (the straight line alone when
        // it stands where no room set is built: the start, X), each voice kept on its lamp while that lamp stays among the nearest, a lamp
        // newly voiced starting from no reading (no phantom tick or strike), the level glided.
        readonly List<GridCoord> lampCell = new List<GridCoord>(256);
        readonly List<int> lampVoicedPass = new List<int>(256);
        readonly List<GridCoord> roomCells = new List<GridCoord>(16);
        readonly HashSet<GridCoord> roomSet = new HashSet<GridCoord>();
        FrontRoomsMapWorld lampCellMap, roomMap;
        GridCoord roomRoot;
        int roomRevision = -1, fixturePass;
        int[] voiceTarget;
        bool[] nearestTaken;
        float[] fixtureLevel;
        const float FixtureLevelStep = .5f;   // per 0.2 s pass

        bool InListenerRoom(int index)
        {
            if (map == null || roomSet.Count == 0) return true;
            if (lampCellMap != map) { lampCell.Clear(); lampCellMap = map; }
            while (lampCell.Count <= index) lampCell.Add(map.CellOf(lamps[lampCell.Count] != null ? lamps[lampCell.Count].transform.position : Vector3.zero));
            return roomSet.Contains(lampCell[index]);
        }

        void RefreshRoomSet()
        {
            if (map == null || listener == null) { roomSet.Clear(); return; }
            var root = map.CellOf(listener.position);
            if (map == roomMap && root.x == roomRoot.x && root.y == roomRoot.y && map.PassageRevision == roomRevision) return;
            roomMap = map;
            roomRoot = root;
            roomRevision = map.PassageRevision;
            FrontRoomsWayfinding.RoomSet(map, root, roomCells);
            roomSet.Clear();
            foreach (var c in roomCells) roomSet.Add(c);
        }

        void UpdateFixtures()
        {
            if (listener == null) return;
            EnsureFixtureArrays();
            var origin = listener.position;
            var found = 0;
            var r2 = fixtureRadius * fixtureRadius;
            RefreshRoomSet();
            fixturePass++;
            if (voiceTarget == null || voiceTarget.Length != fixtureVoices)
            {
                voiceTarget = new int[fixtureVoices];
                nearestTaken = new bool[fixtureVoices];
                fixtureLevel = new float[fixtureVoices];
            }
            while (lampVoicedPass.Count < lamps.Count) lampVoicedPass.Add(int.MinValue);
            for (var i = 0; i < lamps.Count; i++)
            {
                var lamp = lamps[i];
                if (lamp == null) continue;
                var d = (lamp.transform.position - origin).sqrMagnitude;
                if (d > r2 || !InListenerRoom(i)) continue;
                // insertion into the fixed-size nearest list
                var slot = found < nearest.Length ? found++ : nearest.Length;
                if (slot == nearest.Length)
                {
                    if (d >= nearestDistance[nearest.Length - 1]) continue;
                    slot = nearest.Length - 1;
                }
                while (slot > 0 && nearestDistance[slot - 1] > d)
                {
                    nearest[slot] = nearest[slot - 1];
                    nearestDistance[slot] = nearestDistance[slot - 1];
                    slot--;
                }
                nearest[slot] = i;
                nearestDistance[slot] = d;
            }

            // A voice keeps its lamp while that lamp is still among the nearest; a freed voice takes a lamp newly among them.
            for (var n = 0; n < fixtureVoices; n++) { voiceTarget[n] = -1; nearestTaken[n] = false; }
            for (var v = 0; v < fixtureVoices; v++)
                for (var n = 0; n < found; n++)
                    if (!nearestTaken[n] && fixtureLamp[v] >= 0 && nearest[n] == fixtureLamp[v]) { voiceTarget[v] = nearest[n]; nearestTaken[n] = true; break; }
            for (int v = 0, n = 0; v < fixtureVoices; v++)
            {
                if (voiceTarget[v] >= 0) continue;
                while (n < found && nearestTaken[n]) n++;
                if (n < found) { voiceTarget[v] = nearest[n]; nearestTaken[n] = true; }
            }

            for (var v = 0; v < fixtureVoices; v++)
            {
                if (voiceTarget[v] < 0) { FrontRoomsFmod.Stop(ref fixtureVoice[v]); fixtureLamp[v] = -1; continue; }
                var index = voiceTarget[v];
                var lamp = lamps[index];
                if (fixtureLamp[v] >= 0 && fixtureLamp[v] != index) { FrontRoomsFmod.Stop(ref fixtureVoice[v]); fixtureLevel[v] = 0f; }   // to another lamp: fade there, no jump
                var on = lamp.enabled && lamp.gameObject.activeInHierarchy;
                var raw = on ? lamp.intensity : 0f;
                if (raw > lampMax[index]) lampMax[index] = raw;
                var level = Mathf.Clamp01(raw / lampMax[index]);
                if (lampVoicedPass[index] != fixturePass - 1) lampPrev[index] = -1f;   // newly voiced: nothing from a stale reading (audit truth-6)
                lampVoicedPass[index] = fixturePass;
                LampEvents(index, lamp.transform.position, level);
                if (fixtureStarted[v] && FrontRoomsFmod.Finished(ref fixtureVoice[v])) fixtureStarted[v] = false;
                if (!fixtureVoice[v].isValid())
                {
                    fixtureVoice[v] = FrontRoomsFmod.Create(SoundIds.Fixture, lamp.transform.position);
                    if (!fixtureVoice[v].isValid()) continue;
                    if (!fixtureIdReady) { fixtureLevelId = FrontRoomsFmod.ParameterId(SoundIds.Fixture, SoundIds.Param.Level); fixtureIdReady = true; }
                    fixtureStartAt[v] = Time.unscaledTime + v * FixtureStagger;
                    fixtureStarted[v] = false;
                    fixtureLevel[v] = 0f;
                }
                if (!fixtureStarted[v] && Time.unscaledTime >= fixtureStartAt[v])
                {
                    fixtureVoice[v].start();
                    fixtureStarted[v] = true;
                }
                fixtureLamp[v] = index;
                fixtureLevel[v] = Mathf.MoveTowards(fixtureLevel[v], level, FixtureLevelStep);
                fixtureVoice[v].setParameterByID(fixtureLevelId, fixtureLevel[v]);
                FrontRoomsFmod.Move(fixtureVoice[v], lamp.transform.position);
            }
        }

        void LampEvents(int index, Vector3 position, float level)
        {
            var previous = lampPrev[index];
            lampPrev[index] = level;
            if (phaseEpisode) return;   // a warning's first burst: its dropout and restrike are WarnPhase's, never a tick or a strike here
            if (previous < 0f)                                          // first sight of this lamp: no event
            {
                if (lampRun[index]) lampUpAt[index] = level < .15f ? -2f : -1f;
                return;
            }
            if (lampRun[index])
            {
                RunWrapEvents(index, position, level);
                return;
            }
            var now = Time.time;
            if (now < lampNextEvent[index]) return;
            if (previous < .15f && level > .6f)
            {
                FrontRoomsFmod.OneShot(SoundIds.FixtureEvent, position, SoundIds.Param.FixtureEvent, (float)SoundIds.FixtureKind.Strike);
                lampNextEvent[index] = now + 1.2f;
            }
            else if (previous > .6f && level < .15f)
            {
                FrontRoomsFmod.OneShot(SoundIds.FixtureEvent, position, SoundIds.Param.FixtureEvent, (float)SoundIds.FixtureKind.Tick);
                lampNextEvent[index] = now + .3f;
            }
        }

        // A Run! B wraparound (游戏视觉's F3 re-strike, run_b_fix): one flick to 0.55 for 0.08 s, dark, then a rise from 0.35 over
        // 0.4 s (REDUCE FLASHING: a 0.5 s rise, no flick), so it never jumps to full in one frame. Coming up from dark is the
        // starter's tick; still lit 0.1 s later (past the flick) the tube strikes. Its fade at the mains drop stays silent.
        void RunWrapEvents(int index, Vector3 position, float level)
        {
            var upAt = lampUpAt[index];
            if (level < .15f) { lampUpAt[index] = -2f; return; }
            if (level < .3f) return;
            var now = Time.time;
            if (upAt == -2f)
            {
                FrontRoomsFmod.OneShot(SoundIds.FixtureEvent, position, SoundIds.Param.FixtureEvent, (float)SoundIds.FixtureKind.Tick);
                lampUpAt[index] = now;
            }
            else if (upAt >= 0f && now - upAt >= .1f)
            {
                FrontRoomsFmod.OneShot(SoundIds.FixtureEvent, position, SoundIds.Param.FixtureEvent, (float)SoundIds.FixtureKind.Strike);
                lampUpAt[index] = -1f;
            }
        }

        // ------------------------------------------------------------ globals
        void UpdateGlobals(float dt)
        {
            var target = .05f;
            float rate;
            // The stairwell is a safe zone (Red, 2026-10-22): inside it Tension settles to its floor, whatever the Relay does.
            var safe = ListenerInSafeZone();
            // S3 (tutorial 10_proposal §4.5): the station TV never masks a warning. It ducks 6 dB under the W1 groan and
            // the W2 steps and hum, 12 dB in a chase.
            var chase = relay != null && relay.Released && !safe && relay.InChase;
            var warned = relay != null && relay.Released && !safe && (relay.WarnStage >= 2 || FrontRooms3DGame.WarnBursting);
            FrontRoomsScreenSound.DuckDb = chase ? -12f : warned ? -6f : 0f;
            if (TensionByStage)
            {
                // RELAY §9.4 (C30): Tension follows the warning stage only (0.05 / 0.2 / 0.4, 1.0 in a chase), never the
                // straight-line distance through walls. Rise 1/s, fall 0.25/s.
                if (relay != null && relay.Released && !safe)
                    target = RelayStage3 ? 1f : relay.WarnStage >= 2 ? .4f : relay.WarnStage == 1 ? .2f : .05f;
                rate = target > tension ? 1f : .25f;
            }
            else
            {
                if (relay != null && relay.Released && listener != null && !safe)
                {
                    var proximity = 1f - Mathf.Clamp01(Vector3.Distance(listener.position, relay.Position) / 30f);
                    float stateWeight;
                    switch (relay.State)
                    {
                        case HunterState.Chase: stateWeight = 1f; break;
                        case HunterState.BreakDoor: stateWeight = .8f; break;
                        case HunterState.Search: stateWeight = .55f; break;
                        case HunterState.Hunt: stateWeight = .45f; break;
                        case HunterState.Wander: stateWeight = .2f; break;   // roaming, not tracking you
                        default: stateWeight = .25f; break;
                    }
                    target = stateWeight * Mathf.Lerp(.5f, 1f, proximity);
                }
                rate = target > tension ? 2f : .5f;                      // rise fast, settle slowly
            }
            tension = Mathf.MoveTowards(tension, target, rate * dt);
            FrontRoomsFmod.SetGlobal(SoundIds.Param.Tension, tension);

            var zone = SoundIds.Zone.Standard;
            if (map != null && listener != null)
            {
                var cell = map.CellOf(listener.position);
                if (map.InStairwell(cell)) zone = SoundIds.Zone.Stair;     // C22's stairwells: this floor's X and the one it started in
                else if (map.RunRoomAt(cell) != null) zone = SoundIds.Zone.Corridor;   // CR-S2: a Run! room's hard corridor
                else if (!map.InStartArea(cell))
                {
                    var info = map.ZoneOf(cell);
                    zone = info.theme == ZoneTheme.Office ? SoundIds.Zone.Office
                        : info.height == ZoneHeight.Low ? SoundIds.Zone.Low
                        : info.height == ZoneHeight.Tall ? SoundIds.Zone.Tall : SoundIds.Zone.Standard;
                }
            }
            FrontRoomsFmod.SetGlobal(SoundIds.Param.Zone, (float)zone);
        }

#if FRONTROOMS_RELAY_V2
        bool RelayStage3 => relay.LockedOn;                             // RELAY 9.1: from TargetAcquired to the end of the chase
        bool RelayChasing => relay.InChase;                             // a door break counts only if a chase began it
#else
        bool RelayStage3 => relay.State == HunterState.Chase;
        bool RelayChasing => relay.State == HunterState.Chase;
#endif

        /// <summary>The listener is in the stairwell (the map's exit area X): the safe zone (Red, 2026-10-22).</summary>
        bool ListenerInSafeZone() => map != null && listener != null && map.InExitArea(map.CellOf(listener.position));

        void UpdateSubjective()
        {
            if (map == null || caught) return;
            if (breath.isValid() && player != null) breath.setParameterByID(staminaId, player.Stamina01);
            // RELAY §9.4 / C10: the heartbeat comes from exertion (winded: the slow beat) and the chase (the fast beat,
            // fading over 3 s after it), never from the straight-line distance to an unseen Relay.
            var now = Time.time;
            if (relay != null && relay.Released && RelayChasing) lastChase = now;
            var chase = Mathf.Clamp01(1f - (now - lastChase) / ChaseFade);
            var exertion = FrontRooms3DGame.PlayerWinded ? .5f : .4f * Mathf.Clamp01(1f - FrontRooms3DGame.PlayerStamina01 / .25f);
            if (FrontRoomsFmod.Finished(ref heartbeat))
            {
                heartbeat = FrontRoomsFmod.Create2D(SoundIds.Heartbeat);
                if (heartbeat.isValid()) heartbeat.start();
            }
            heartbeat.setParameterByID(arousalId, Mathf.Max(chase, exertion));
        }

        // ------------------------------------------------------------ W1 ballast groan (RELAY §9.2)
        /// <summary>A warning burst began in the player's room: the room-tone hum sags with the lamps (driven by WarnBurst only).</summary>
        void OnWarnBurst(Vector3 roomCentre, int lamps)
        {
            // While the black and white round the Relay holds the lamps (FrontRoomsWarnLamps.LampsTaken, 12-20) a burst dips none: it counts as
            // an audio-only burst here ([HUM DROPS], no starved ballast, the lamps' own ticks and strikes keep following their flicker). The
            // count itself stays true for the game (its "brownout" reads lamps > 0).
            if (FrontRoomsWarnLamps.LampsTaken) lamps = 0;
            burstLamps = lamps;   // before any return: WarnPhase's first-burst extras read it (the lamps raise WarnBurst first, then the phases)
            if (!FrontRoomsFmod.Ready || map == null || caught || ListenerInSafeZone()) return;   // no warning in the stairwell
            FrontRoomsFmod.Note("warn burst, " + lamps + " lamps");
            FrontRoomsFmod.Caption(lamps > 0 ? "[LIGHTS DIP]" : "[HUM DROPS]", null, 2f);
        }

        /// <summary>The groan follows the burst: in over 0.05 s while its sag holds, out over 0.3 s (scaled time, so a pause holds it).
        /// M6 (50_lamp_territory.md 2.8; Red's 12-18 round, A + B): the bank makes Groan 1 the hum 15 dB down and 150 cents flat,
        /// audible on a phone's speaker; Groan 2 (-30 dB) is a warning episode's first-burst dropout (WarnPhase).</summary>
        void UpdateGroan()
        {
            var live = map != null && !caught && !ListenerInSafeZone();
            var target = !live ? 0f : phaseDropout ? 2f : FrontRooms3DGame.WarnBursting ? 1f : 0f;
            var dt = Time.deltaTime;
            groan = Mathf.MoveTowards(groan, target, dt / (target > groan ? .05f : .30f));
            // A Home that never came (a burst cut short, a floor change): the episode ends with the burst, 6 s on at the latest.
            if (phaseEpisode && !FrontRooms3DGame.WarnBursting && Time.time - episodeSince > EpisodeLongest) EndEpisode();
            if (!humBed.isValid() || (groan <= 0f && groanSent <= 0f)) return;
            if (!groanIdReady) { groanId = FrontRoomsFmod.ParameterId(SoundIds.HumBed, SoundIds.Param.Groan); groanIdReady = true; }
            humBed.setParameterByID(groanId, groan);
            groanSent = groan;
        }

        // ------------------------------------------------------------ a warning's first burst (WarnPhase)
        // Red's 12-18 round, item 7 (关卡设计's FrontRoomsWarnLamps.WarnPhase; 游戏视觉's 12-18 envelope adds the dropout and the
        // restrike): the dropout cuts the room hum out (Groan 2, about -30 dB) until the sag; from the sag a starved ballast buzzes
        // at the two nearest voiced lamps (Ambience/BallastStarve, never 2D) until home; the restrike is the fixture's own strike
        // there. LampEvents keeps quiet through the episode, so the dropout never ticks and the restrike never strikes twice.
        // Only when the burst drives lamps (A103: the extras hold only while W1's bursts drive the lamps): an audio-only first burst
        // (WarnBurst's 0 lamps: the Relay stands in the set, or no lamp there is lit) keeps the plain groan, and no lamp that stays
        // full buzzes as if starved, nor a dark room from its centre.
        const float EpisodeLongest = 6f;
        bool phaseDropout, phaseEpisode;
        float episodeSince;
        int burstLamps = -1;   // the last WarnBurst's lamp count; -1 = none heard yet
        readonly EventInstance[] ballast = new EventInstance[2];

        void OnWarnPhase(Vector3 centre, int phase)
        {
            if (phase == FrontRoomsWarnLamps.PhaseHome) { EndEpisode(); return; }
            if (!FrontRoomsFmod.Ready || map == null || caught || ListenerInSafeZone()) return;
            if (burstLamps == 0) { FrontRoomsFmod.Note("warn phase " + phase + ", audio-only burst: no extras"); return; }
            switch (phase)
            {
                case FrontRoomsWarnLamps.PhaseDropout:
                    phaseDropout = phaseEpisode = true;
                    episodeSince = Time.time;
                    FrontRoomsFmod.Note("warn phase dropout");
                    break;
                case FrontRoomsWarnLamps.PhaseSag:
                    phaseDropout = false;
                    phaseEpisode = true;
                    episodeSince = Time.time;
                    StartBallast(centre);
                    FrontRoomsFmod.Note("warn phase sag");
                    break;
                case FrontRoomsWarnLamps.PhaseRestrike:
                    for (var k = 0; k < 2; k++)
                        if (NearLamp(k, centre, out var at)) FrontRoomsFmod.OneShot(SoundIds.FixtureEvent, at, SoundIds.Param.FixtureEvent, (float)SoundIds.FixtureKind.Strike);
                    FrontRoomsFmod.Note("warn phase restrike");
                    break;
            }
        }

        /// <summary>The k-th lit lamp nearest the burst's centre, from all lamps within the fixtures' reach of it (the burst's own
        /// lamps, not the four voiced ones; audit space-8); the centre stands in for the first when none is lit there.</summary>
        bool NearLamp(int k, Vector3 centre, out Vector3 at)
        {
            at = centre;
            int best0 = -1, best1 = -1;
            float d0 = float.MaxValue, d1 = float.MaxValue, r2 = fixtureRadius * fixtureRadius;
            for (var i = 0; i < lamps.Count; i++)
            {
                var lamp = lamps[i];
                if (lamp == null || !lamp.enabled || !lamp.gameObject.activeInHierarchy) continue;
                var d = (lamp.transform.position - centre).sqrMagnitude;
                if (d > r2) continue;
                if (d < d0) { best1 = best0; d1 = d0; best0 = i; d0 = d; }
                else if (d < d1) { best1 = i; d1 = d; }
            }
            var pick = k == 0 ? best0 : k == 1 ? best1 : -1;
            if (pick >= 0) { at = lamps[pick].transform.position; return true; }
            return k == 0;
        }

        void StartBallast(Vector3 centre)
        {
            for (var k = 0; k < ballast.Length; k++)
            {
                FrontRoomsFmod.Stop(ref ballast[k]);
                if (!NearLamp(k, centre, out var at)) continue;
                ballast[k] = FrontRoomsFmod.Create(SoundIds.BallastStarve, at);
                if (ballast[k].isValid()) ballast[k].start();
            }
        }

        /// <summary>Home (or the run, a catch, a lost Home): the buzz fades (its own release), the hum comes back with the burst.</summary>
        void EndEpisode()
        {
            if (phaseEpisode) FrontRoomsFmod.Note("warn phase home");
            phaseDropout = phaseEpisode = false;
            for (var k = 0; k < ballast.Length; k++) FrontRoomsFmod.Stop(ref ballast[k]);
        }

        // ------------------------------------------------------------ game events
        void OnMapRunStarted(FrontRoomsMapWorld world, FrontRoomsMapHunter hunter)
        {
            OnMapRunEnded();
            map = world;
            relay = hunter;
            lastChase = float.NegativeInfinity;
            caught = false;
            wasChasing = false;
            FrontRoomsRelaySound.ResetChaseCue();
            FrontRoomsFmod.Note("map run started");
            // Hook the run first: whether FMOD has finished loading must never decide whether a run is heard.
            if (started) StartRoomTone();
            map.GlassHold += OnGlassHold;
            map.GlassCracked += OnGlassCracked;
            map.GlassHoldReleased += OnGlassHoldReleased;
            map.SashPryProgress += OnSashPryProgress;
            map.SashPryReleased += OnSashPryReleased;
            map.SashPried += OnSashPried;
            map.GlassBroken += OnGlassBroken;
            map.DoorBroken += OnDoorBroken;
            map.DoorBrokenTried += OnDoorBrokenTried;
            map.DoorLocked += OnDoorLocked;
            map.ExitLockChanged += OnExitLockChanged;
            map.DoorHandleTurned += OnDoorHandleTurned;
            map.DoorLatched += OnDoorLatched;
            map.DoorLatchBurst += OnBodyDoorBurst;
            map.DoorBodyBlocked += OnBodyDoorImpact;
            map.DoorSlammedInto += OnBodyDoorImpact;
            map.DeviceTripped += OnDeviceTripped;
#if FRONTROOMS_RELAY_V2
            map.DoorSwingStarted += OnDoorSwingStarted;
#endif
            map.KeyTaken += OnKeyTaken;
            relay.StateChanged += OnRelayState;
            relay.DoorBlow += OnDoorBlow;
            relay.Caught += OnCaught;
            relay.StoppedAtSafeDoor += OnRelayStoppedAtSafeDoor;
            relay.WindowStepped += OnRelayWindowStepped;
#if FRONTROOMS_RELAY_V2
            relay.TargetAcquired += OnRelayLockOn;
            relay.AlmostSeen += OnRelayAlmostSeen;
            relay.DoorWalled += OnRelayDoorWalled;
#endif
            if (relayBody != null) { relayBody.hunter = relay; relayBody.map = map; relayBody.Unhush(); }
            ResetTension();
            if (FrontRoomsFmod.Ready)
            {
                try { RuntimeManager.GetBus(SoundIds.BusReverb).setMute(false); }   // muted by the last catch (audit mix-4)
                catch (System.Exception e) { Debug.LogWarning("[FrontRoomsAudio] reverb unmute: " + e.Message); }
            }
        }

        /// <summary>A catch or a new run: no danger beat carried into the next try (audit lifecycle-2).</summary>
        void ResetTension()
        {
            tension = .05f;
            FrontRoomsFmod.SetGlobal(SoundIds.Param.Tension, tension);
            groan = groanSent = 0f;
#if FRONTROOMS_RELAY_V2
            strain = 0f;
            strainSent = -1f;
#endif
        }

        /// <summary>Run voices and parameter ids, created once FMOD is ready (and again after a catch).</summary>
        void EnsureRunVoices()
        {
            if (map == null) return;
            if (!runIdsReady)
            {
                staminaId = FrontRoomsFmod.ParameterId(SoundIds.Breath, SoundIds.Param.Stamina);
                arousalId = FrontRoomsFmod.ParameterId(SoundIds.Heartbeat, SoundIds.Param.Arousal);
                stressProgressId = FrontRoomsFmod.ParameterId(SoundIds.WindowStress, SoundIds.Param.Progress);
                sashProgressId = FrontRoomsFmod.ParameterId(SoundIds.WindowSashStrain, SoundIds.Param.Progress);
                runIdsReady = true;
            }
            if (!caught && FrontRoomsFmod.Finished(ref breath))
            {
                breath = FrontRoomsFmod.Create2D(SoundIds.Breath);
                if (breath.isValid()) breath.start();
            }
        }

        void OnMapRunEnded()
        {
            EndEpisode();
            FrontRoomsFmod.Stop(ref chaseBed, true);
            wasChasing = false;
            if (map != null)
            {
                map.GlassHold -= OnGlassHold;
                map.GlassCracked -= OnGlassCracked;
                map.GlassHoldReleased -= OnGlassHoldReleased;
                map.SashPryProgress -= OnSashPryProgress;
                map.SashPryReleased -= OnSashPryReleased;
                map.SashPried -= OnSashPried;
                map.GlassBroken -= OnGlassBroken;
                map.DoorBroken -= OnDoorBroken;
                map.DoorBrokenTried -= OnDoorBrokenTried;
                map.DoorLocked -= OnDoorLocked;
                map.ExitLockChanged -= OnExitLockChanged;
                map.DoorHandleTurned -= OnDoorHandleTurned;
                map.DoorLatched -= OnDoorLatched;
                map.DoorLatchBurst -= OnBodyDoorBurst;
                map.DoorBodyBlocked -= OnBodyDoorImpact;
                map.DoorSlammedInto -= OnBodyDoorImpact;
                map.DeviceTripped -= OnDeviceTripped;
#if FRONTROOMS_RELAY_V2
                map.DoorSwingStarted -= OnDoorSwingStarted;
#endif
                map.KeyTaken -= OnKeyTaken;
            }
            if (relay != null)
            {
                relay.StateChanged -= OnRelayState;
                relay.DoorBlow -= OnDoorBlow;
                relay.Caught -= OnCaught;
                relay.StoppedAtSafeDoor -= OnRelayStoppedAtSafeDoor;
                relay.WindowStepped -= OnRelayWindowStepped;
#if FRONTROOMS_RELAY_V2
                relay.TargetAcquired -= OnRelayLockOn;
                relay.AlmostSeen -= OnRelayAlmostSeen;
                relay.DoorWalled -= OnRelayDoorWalled;
#endif
            }
            map = null;
            relay = null;
            stopLimitAt = -1f;
            railFirstAt = railLastAt = -1f;
            magnetLandAt = -1f;
            FrontRoomsFmod.Stop(ref breath, true);
            FrontRoomsFmod.Stop(ref heartbeat, true);
            FrontRoomsFmod.Stop(ref windowStress, true);
            FrontRoomsFmod.Stop(ref sashStrain, true);
            FrontRoomsFmod.Stop(ref northLeak, true);
            farSlamAt = -1f;
            farDoorCellSet = false;
        }

        void OnGlassHold(Vector3 position, float progress)
        {
            if (!windowStress.isValid())
            {
                windowStress = FrontRoomsFmod.Create(SoundIds.WindowStress, position);
                if (windowStress.isValid()) windowStress.start();
                if (progress < lastStressProgress) lastStressProgress = 0f;   // a resumed tap keeps its progress: no repeated cracks
            }
            if (windowStress.isValid()) windowStress.setParameterByID(stressProgressId, progress);
            // Cracks come from map.GlassCracked (once per stage per pane, never replayed on a resumed hold or a
            // rebuilt cracked pane); the hold only drives the stress loop.
            lastStressProgress = progress;
        }

        void OnGlassHoldReleased(Vector3 position) => FrontRoomsFmod.Stop(ref windowStress);

        // C12 (关卡设计's V6, inert until the profile's sashPry is on): E held on a sash latch drives the strain and the lock's
        // rattle; a release lets them fade, the give cuts them for the keeper tearing and the sashes going up. The game makes its
        // own 8 m noise; a pried window is open for good.
        void OnSashPryProgress(FrontRoomsMapWorld.Window window, float progress)
        {
            if (window.latch != null) sashAt = window.latch.bounds.center;
            if (!sashStrain.isValid())
            {
                sashStrain = FrontRoomsFmod.Create(SoundIds.WindowSashStrain, sashAt);
                if (sashStrain.isValid()) sashStrain.start();
            }
            if (sashStrain.isValid()) sashStrain.setParameterByID(sashProgressId, progress);
        }

        void OnSashPryReleased(FrontRoomsMapWorld.Window window) => FrontRoomsFmod.Stop(ref sashStrain);

        // 游戏视觉's sash (sashPry on): a shatter broke the two meeting rails out; each lands on the sill at its own time (game time,
        // so a pause holds it), with its 0.1 s bounce in the take.
        void OnSashRailsDropped(FrontRoomsWindowSash sash, Vector3 at, float first, float last)
        {
            railAt = at;
            railFirstAt = Time.time + Mathf.Max(0f, first);
            railLastAt = Time.time + Mathf.Max(first, last);
        }

        void OnSashPried(FrontRoomsMapWorld.Window window)
        {
            FrontRoomsFmod.Stop(ref sashStrain, true);
            FrontRoomsFmod.OneShot(SoundIds.WindowSashGive, sashAt);
            Cap("[SASH SLIDES UP]", sashAt, 16f);
        }

        // RELAY 5 / C12: the Relay's 0.6 s frame step over a broken or pried window, the player's climb in time.
        void OnRelayWindowStepped(Vector3 crossing)
        {
            if (!FrontRoomsFmod.Ready || caught || relayBody == null) return;
            relayBody.WindowStep(crossing);   // heard as its steps are, words in the near half (audit space-2, relay-2)
        }

        // Run! B rooms (游戏视觉's FrontRoomsRunRig, CR-S3; inert until runRooms is on): each built rig's devices, at their own
        // positions. The map's RoomTriggered and RoomReset are left alone: the rig's events are the same moments, device by device.
        void OnRunRigBuilt(FrontRoomsRunRoom room, FrontRoomsRunRig rig)
        {
            if (rig == null || !runRigs.Add(rig)) return;
            rig.MainsDropped += OnRunMainsDropped;
            rig.TransferRelay += OnRunTransferRelay;
            rig.ResetStarted += OnRunResetStarted;
        }

        void OnRunRigDropped(FrontRoomsRunRoom room, FrontRoomsRunRig rig)
        {
            if (rig != null && runRigs.Remove(rig)) Unhook(rig);
        }

        void Unhook(FrontRoomsRunRig rig)
        {
            rig.MainsDropped -= OnRunMainsDropped;
            rig.TransferRelay -= OnRunTransferRelay;
            rig.ResetStarted -= OnRunResetStarted;
        }

        void OnRunMainsDropped(Vector3 centre)
        {
            if (FrontRoomsFmod.Ready && !caught) FrontRoomsFmod.OneShot(SoundIds.RunMainsDrop, centre);
        }

        void OnRunTransferRelay(int head, Vector3 position)
        {
            if (FrontRoomsFmod.Ready && !caught) FrontRoomsFmod.OneShot(SoundIds.RunTransferRelay, position);
        }

        void OnRunResetStarted(Vector3 centre)
        {
            if (FrontRoomsFmod.Ready && !caught) FrontRoomsFmod.OneShot(SoundIds.RunReset, centre);
        }

        void OnGlassBroken(Vector3 position)
        {
            FrontRoomsFmod.Stop(ref windowStress, true);
            FrontRoomsFmod.OneShot(SoundIds.WindowShatter, position);
            Cap("[GLASS SHATTERS]", position, 50f);
        }

        void OnDoorBroken(Vector3 position)
        {
            // The leaf is off its hinges now: its motion is the break, not a door being opened.
            FrontRoomsDoorSound.MarkBroken(position);
            if (RelayHeard(position, out var heard, out var occlusion, out var db, out var behind, out var metres))
            {
                FrontRoomsFmod.OneShot(SoundIds.DoorBreak, heard, SoundIds.Param.Occlusion, occlusion, SoundIds.Param.Behind, behind, volumeDb: db);
                if (metres <= 40f) FrontRoomsFmod.Caption("[DOOR BREAKS]", heard);
            }
            // The pivots shear now (Door/Break); the leaf reaches the wall after the throw.
            stopLimitPosition = position;
            stopLimitAt = Time.time + FrontRoomsShotTimings.DoorBreak.ThrowSeconds;
            blowCount = 0;
        }

        // The hanging leaf grinds on its bottom pivot with the rig's BeatWobble. The map spaces tries by BrokenDoor.Duration.
        void OnDoorBrokenTried(FrontRoomsMapWorld.Door door, Vector3 point)
        {
            if (door != null) FrontRoomsFmod.OneShot(SoundIds.DoorBrokenGrind, door.position);
        }

        /// <summary>Caption a sound only if the listener is within its audible range (captions follow what is heard).</summary>
        void Cap(string text, Vector3 position, float range)
        {
            if (listener != null && Vector3.Distance(listener.position, position) <= range) FrontRoomsFmod.Caption(text, position);
        }

        void OnGlassCracked(FrontRoomsMapWorld.Window window, int stage)
        {
            if (window == null) return;
            FrontRoomsFmod.OneShot(SoundIds.WindowCrack, window.position);
            Cap("[GLASS CRACKS]", window.position, 22f);
        }

        static readonly string[] PausedBuses = { SoundIds.BusSfx, SoundIds.BusAmbience, SoundIds.BusMusic, SoundIds.BusSubjective };

        /// <summary>The pause screen freezes the game: everything heard freezes with it, and resumes where it was.</summary>
        void OnPaused(bool paused)
        {
            pausedNow = paused;
            if (!FrontRoomsFmod.Ready) return;
            foreach (var path in PausedBuses)
            {
                try { Check(RuntimeManager.GetBus(path).setPaused(paused), "pause " + path); }
                catch (System.Exception e) { Debug.LogWarning("[FrontRoomsAudio] pause " + path + ": " + e.Message); }
            }
            FrontRoomsFmod.Note(paused ? "paused" : "resumed");
            // S2: a focus loss inside a close-up pauses everything; the resume goes back to the close-up's mix, or to
            // the open mix if the close-up ended under the pause screen.
            if (!paused) ApplyInspect(inspecting);
        }

        // ------------------------------------------------------------ EXAMINE (research/inspect/10_design.md §4.3, S1-S4)
        // Keyed on FrontRooms3DGame.Inspecting only: true at the E press, false as control returns (and on teardown).
        // The world is paused (timeScale 0), so the mix freezes with it: Foley, mechanisms, stingers and the subjective
        // layer pause where they are; the Relay bus holds its voices (the presence drone, the warning coil) 6 dB down
        // with no new steps; the room tone stays, 10 dB down, so the pause still sounds like the place (SOMA's Safe
        // Mode). The 3D voices that keep playing are attenuated from the body, not the travelling close-up camera.
        // Sounding screens hold with their pictures (游戏视觉's C26 world hold), all but the one being inspected: R3
        // (Red 10-29), the close-up of the playing station TV keeps its broadcast running, as its picture does.
        // The phone's reader (A67) holds the world as a reading close-up does (FrontRooms3DGame.ReaderHolding, 关卡设计's
        // hold: timeScale 0, the doors, the Relay), so it takes the same mix; the handset's own bus (Phone: its keys) is not
        // in the list and stays live. The camera does not move, and screens keep their pictures (no C26 hold for the phone
        // yet), so neither the ears nor the screens change for it.
        static readonly string[] InspectPausedBuses = { SoundIds.BusFoley, SoundIds.BusMechanism, SoundIds.BusMusic, SoundIds.BusSubjective };
        const float InspectRelayVolume = .501f, InspectAmbienceVolume = .316f;   // -6 dB, -10 dB
        bool inspecting, pausedNow, phoneReading;

        /// <summary>A43: a reading close-up stops the world and takes the EXAMINE mix; a looking one runs live, so nothing here
        /// holds or ducks (the Relay can end the shot, and the player has to hear it coming). A67: so does the phone's reader.</summary>
        bool InspectFrozen => (inspecting && FrontRoomsInspect.CurrentPauses) || phoneReading;

        void OnInspecting(bool on)
        {
            if (inspecting == on) return;
            inspecting = on;
            ApplyInspect(on);
            FrontRoomsFmod.Note(on ? "inspect on" : "inspect off");
        }

        /// <summary>FrontRooms3DGame.ReaderHolding (关卡设计): the phone's reader holds the world or lets it go (A67, the reading
        /// pause). The game lets the hold go under a pause and takes it again on resume.</summary>
        void OnReaderHolding(bool on)
        {
            if (phoneReading == on) return;
            phoneReading = on;
            ApplyInspect(inspecting);
            FrontRoomsFmod.Note(on ? "phone reading on" : "phone reading off");
        }

        void ApplyInspect(bool on)
        {
            if (!FrontRoomsFmod.Ready) return;
            var closeUp = on && FrontRoomsInspect.CurrentPauses;
            var frozen = closeUp || phoneReading;
            foreach (var path in InspectPausedBuses)
            {
                // Under the pause screen these stay paused: a close-up that ends there (an R restart) must not bring the
                // stingers or the heartbeat back over the menu. OnPaused(false) re-applies the mix on resume.
                try { Check(RuntimeManager.GetBus(path).setPaused(frozen || pausedNow), "inspect " + path); }
                catch (System.Exception e) { Debug.LogWarning("[FrontRoomsAudio] inspect " + path + ": " + e.Message); }
            }
            try { RuntimeManager.GetBus(SoundIds.BusRelay).setVolume(frozen ? InspectRelayVolume : 1f); }
            catch (System.Exception e) { Debug.LogWarning("[FrontRoomsAudio] inspect " + SoundIds.BusRelay + ": " + e.Message); }
            try { RuntimeManager.GetBus(SoundIds.BusAmbience).setVolume(frozen ? InspectAmbienceVolume : 1f); }
            catch (System.Exception e) { Debug.LogWarning("[FrontRoomsAudio] inspect " + SoundIds.BusAmbience + ": " + e.Message); }
            // FrontRoomsInspect.Open sets Current before Inspecting(true) fires; the TV's inspectable sits on its
            // FrontRoomsScreenVideo or under it (游戏视觉, research/inspect/NOTE_1029_R3_station_tv.md).
            var inspected = closeUp && FrontRoomsInspect.Current != null ? FrontRoomsInspect.Current.GetComponentInParent<FrontRoomsScreenVideo>() : null;
            FrontRoomsScreenSound.HoldForInspect(closeUp, inspected);
            // S4: the ears stay on the camera (panning follows the view); distance attenuation stays at the body's eye,
            // the camera's parent under the rig (FrontRoomsCameraRig parents the camera to its eye).
            var ears = listener != null ? listener.GetComponent<StudioListener>() : null;
            if (ears != null) ears.AttenuationObject = on && listener.parent != null ? listener.parent.gameObject : null;
        }

        /// <summary>An FMOD call that returned an error: logged and traced, never thrown into gameplay.</summary>
        static void Check(FMOD.RESULT result, string what)
        {
            if (result == FMOD.RESULT.OK) return;
            FrontRoomsFmod.Note(what + " " + result);
            Debug.LogWarning("[FrontRoomsAudio] " + what + ": " + result);
        }

        // Map doors (A12, double-acting): the lever 0.10 s before the leaf, at the handle on the opener's side; the close
        // compound as the leaf latches. FrontRoomsDoorSound (hinge-driven) plays the breakaway and the swing between.
        // A key unlock that drew the latch raises no DoorHandleTurned: its knob beat was the handle.
        // The stairwell EXIT door (C22) is steel: its maze face carries a crash bar that draws the latch itself, and it
        // shuts on a closer with the steel close. Its stair face has no bar, so an open from inside X keeps the lever.
        // An alarm door (C16, V7b; only with the profile's alarmDoor) opens by its bar on both faces.
        void OnDoorHandleTurned(FrontRoomsMapWorld.Door door, Vector3 lockPoint)
        {
            if (map != null && (door != null && door.alarm || map.IsExitDoor(door) && listener != null && !map.InExitArea(map.CellOf(listener.position))))
            {
                FrontRoomsFmod.OneShot(SoundIds.DoorExitBar, lockPoint);
                FrontRoomsDoorSound.BarPushed(door.position);
                return;
            }
            FrontRoomsFmod.OneShot(SoundIds.DoorHandle, lockPoint);
        }

        void OnBodyDoorBurst(FrontRoomsMapWorld.Door door)
        {
            if (map == null || !map.BodyDoors || door == null) return;
            if (door.alarm || map.IsExitDoor(door))
            {
                if (!door.alarm) FrontRoomsFmod.OneShot(SoundIds.DoorHandle, door.position);
                FrontRoomsFmod.OneShot(SoundIds.DoorExitBar, door.position);
                FrontRoomsDoorSound.BarPushed(door.position);
                return;
            }
            FrontRoomsFmod.OneShot(SoundIds.DoorHandle, door.position);
        }

        void OnBodyDoorImpact(FrontRoomsMapWorld.Door door)
        {
            if (door != null && map != null && map.BodyDoors)
                FrontRoomsFmod.OneShot(SoundIds.DoorStopLimit, door.position, SoundIds.Param.Impact, .65f);
        }

        // V5 (RELAY 10, only under the define: without it every move reads Ease): a SLAM's frame bang in place of the latch, an
        // EASE's soft click; a barge, an unlock, the world's and the Relay's shuts keep the strike. The steel EXIT keeps its close.
        void OnDoorLatched(FrontRoomsMapWorld.Door door, Vector3 centre)
        {
            var close = SoundIds.DoorLatchStrike;
            if (map != null && map.IsExitDoor(door)) close = SoundIds.DoorExitClose;
#if FRONTROOMS_RELAY_V2
            else if (door != null && door.swingKind == FrontRoomsMapWorld.DoorSwingKind.Slam) close = SoundIds.DoorSlamBang;
            else if (door != null && door.swingKind == FrontRoomsMapWorld.DoorSwingKind.Ease) close = SoundIds.DoorEaseClick;
#endif
            FrontRoomsDoorSound.Latched(centre, close);
        }

#if FRONTROOMS_RELAY_V2
        // V5: a BARGE or a SLAM swings its leaf in 0.3 s (FrontRoomsShotTimings.FastSwing): the fast swing at the door, raised as
        // the leaf leaves the frame (an open, after the lever) or at once (a shut). The hinge Foley still plays under it.
        void OnDoorSwingStarted(FrontRoomsMapWorld.Door door, FrontRoomsMapWorld.DoorSwingKind kind)
        {
            if (!FrontRoomsFmod.Ready || caught || door == null) return;
            if (kind == FrontRoomsMapWorld.DoorSwingKind.Barge || kind == FrontRoomsMapWorld.DoorSwingKind.Slam)
                FrontRoomsFmod.OneShot(SoundIds.DoorFastSwing, door.position + Vector3.up * 1f);
        }
#endif

        /// <summary>
        /// A device tripped (map.DeviceTripped, Relay v2 V7a/V7b; never raised with the profile's foil / alarmDoor off): the
        /// device's own sound where it is (RELAY 9.4's Device row). A foiled window ("foil:"): the panel's local bell, a short
        /// ring, at the window. An alarm door ("alarmdoor:", once per door and floor, before the open): the exit alarm's horn,
        /// at the horn over the door (游戏视觉's "Alarm horn", 2.242 m up); the bar and the door's own Foley follow as usual.
        /// The game makes the call (the director's DeviceTriggered); this is only what the player hears.
        /// </summary>
        void OnDeviceTripped(Vector3 point, string id)
        {
            if (!FrontRoomsFmod.Ready || caught || id == null) return;
            if (id.StartsWith("alarmdoor:", System.StringComparison.Ordinal))
            {
                var horn = AlarmHornPoint(point);
                FrontRoomsFmod.OneShot(SoundIds.AlarmDoorHorn, horn);
                Cap("[DOOR ALARM]", horn, 45f);
            }
            else if (id.StartsWith("foil:", System.StringComparison.Ordinal))
            {
                FrontRoomsFmod.OneShot(SoundIds.AlarmFoilBell, point);
                Cap("[WINDOW ALARM]", point, 40f);
            }
        }

        // The horn 游戏视觉's alarm look hangs on the door's frame (FrontRoomsAlarmDoorLook.HornLabel), else 2.242 m over the opening.
        static Vector3 AlarmHornPoint(Vector3 opening)
        {
            var best = opening + Vector3.up * FrontRoomsAlarmDoorLook.HornY;
            var bestDistance = 4f;
            foreach (var look in FindObjectsByType<FrontRoomsAlarmDoorLook>(FindObjectsSortMode.None))
            {
                if (look == null || look.Door == null || (look.Door.position - opening).sqrMagnitude > 1f) continue;
                var root = look.transform;
                for (var up = 0; up < 3 && root.parent != null; up++) root = root.parent;
                foreach (var t in root.GetComponentsInChildren<Transform>(true))
                {
                    if (t.name != FrontRoomsAlarmDoorLook.HornLabel) continue;
                    var d = (t.position - best).sqrMagnitude;
                    if (d < bestDistance) { bestDistance = d; best = t.position; }
                }
            }
            return best;
        }

        // 游戏视觉's foil (V7a): the pry shears the reed magnet, which lands on the room's sill `seconds` later (game time); a
        // takeoff block pops off the shattered glass at once and swings on its lead.
        void OnFoilPartDropped(FrontRoomsWindowFoil foil, string part, Vector3 at, float seconds)
        {
            if (!FrontRoomsFmod.Ready || caught) return;
            if (part == "magnet")
            {
                magnetAt = at;
                magnetLandAt = Time.time + Mathf.Max(0f, seconds);
            }
            else if (part == "block") FrontRoomsFmod.OneShot(SoundIds.WindowFoilBlock, at);
        }

        // The stairwell (C22) outlives each floor: its north door latches on its own event.
        void OnNorthDoorLatched(Vector3 point) => FrontRoomsDoorSound.Latched(point, SoundIds.DoorExitClose);

        void OnNorthDoorMoved(Vector3 point)
        {
            foreach (var s in stairwells)
                if (s != null && s.NorthDoorClosing && (s.NorthDoorPoint - point).sqrMagnitude < .25f)
                {
                    FrontRoomsFmod.OneShot(SoundIds.DoorExitCloser, point + Vector3.up * 1f);
                    return;
                }
            FrontRoomsFmod.OneShot(SoundIds.DoorNorthOpen, point + Vector3.up * 1f);
        }

        /// <summary>The stairwell while the listener is in X: air through the far door's gap, now and then a whistle at it, and at
        /// most once per stairwell a door shutting far below (research: the sound picks audit, sections 07, 08).</summary>
        float stairPausedAt = -1f;

        void UpdateStairwell(float now)
        {
            var inside = !caught && ListenerInSafeZone();
            if (inside && !northLeak.isValid())
            {
                northLeak = FrontRoomsFmod.Create(SoundIds.NorthDoorLeak, NorthDoorPoint());
                if (northLeak.isValid()) northLeak.start();
                nextWhistle = now + 9f + (float)stairRandom.NextDouble() * 11f;
            }
            else if (!inside && northLeak.isValid()) FrontRoomsFmod.Stop(ref northLeak);
            if (inside && now >= nextWhistle)
            {
                nextWhistle = now + 9f + (float)stairRandom.NextDouble() * 11f;
                FrontRoomsFmod.OneShot(SoundIds.NorthDoorWhistle, NorthDoorPoint());
            }
            if (inside && (!farDoorCellSet || farDoorCell.x != map.ExitCell.x || farDoorCell.y != map.ExitCell.y))
            {
                farDoorCell = map.ExitCell;
                farDoorCellSet = true;
                farSlamAt = stairRandom.NextDouble() < FarSlamChance ? now + 5f + (float)stairRandom.NextDouble() * 7f : -1f;
            }
            if (farSlamAt >= 0f && now >= farSlamAt)
            {
                farSlamAt = -1f;
                if (!inside) return;
                FrontRoomsFmod.OneShot2D(SoundIds.FarDoorSlam);
                FrontRoomsFmod.Caption("[FAR DOOR SLAMS]", null, 2.5f);
            }
        }

        // The EXIT is the one door in the maze with a closer: from the start of its shut up to the latch (ExitClose). The take is
        // 0.55 s, the whole shut from wide open, so a leaf only just ajar skips it. The map raises nothing for the start of a shut.
        void UpdateExitCloser()
        {
            var door = map != null ? map.ExitDoor : null;
            var shutting = door != null && door.motion == FrontRoomsMapWorld.DoorMotion.Shut;
            if (shutting && !exitShutting && door.shutPhase >= .6f) FrontRoomsFmod.OneShot(SoundIds.DoorExitCloser, door.position);
            exitShutting = shutting;
        }

        Vector3 NorthDoorPoint()
        {
            var x = map.ExitCell;
            return map.CrossingPoint(x, new GridCoord(x.x, x.y + 1)) + Vector3.up * 1.2f;
        }

        void OnDoorLocked(Vector3 position)
        {
            // A13: the chain round the EXIT's crossbar takes the push; any other locked door is its handle against the bolt.
            var exit = map != null && map.ExitLocked ? map.ExitDoor : null;
            var chained = exit != null && (exit.position - position).sqrMagnitude < .25f;
            FrontRoomsFmod.OneShot(chained ? SoundIds.DoorExitChainTug : SoundIds.DoorLocked, position);
        }

        // The floor key turned: from this frame the chain lies on the floor (FrontRoomsExitChain). While the unlock cut
        // plays, its own cues drop the chain (OnExitUnlockCue).
        void OnExitLockChanged(FrontRoomsMapWorld.Door door, bool locked)
        {
            if (!locked && door != null && ExitCut == null) FrontRoomsFmod.OneShot(SoundIds.DoorExitChainDrop, door.position);
        }

        void OnKeyTaken(GridCoord zone) => FrontRoomsFmod.OneShot2D(SoundIds.KeyPickup);

        void OnDoorBlow(Vector3 position)
        {
            if ((position - lastBlowDoor).sqrMagnitude > .25f) blowCount = 0;
            lastBlowDoor = position;
            blowCount++;
            // The hunter numbers its blows (BlowIndex 0..BlowCount-1, the last one breaks through);
            // BlowCount shrinks at higher tiers, so the strength is the share of the way through.
            var damage = relay != null && relay.BlowIndex >= 0 && relay.BlowCount > 0
                ? (relay.BlowIndex + 1f) / relay.BlowCount
                : Mathf.Clamp01(blowCount / 5f);
            // A struck leaf jolts on its hinge: that is not someone opening the door.
            FrontRoomsDoorSound.Suppress(position, 1f);
            // DoorBlowStruck reached the door break's visual just before this event, so it has taken the hit: its Stage is what
            // the picture shows (kept damage never goes back), Steel is the door. No visual, no stage event: the crack comes here.
            var rig = FrontRoomsDoorBreakDriver.RigAt(map, position);
            var shown = rig != null ? rig.GetComponent<FrontRoomsDoorBreakVisual>() : null;
            var stage = shown != null ? Mathf.Clamp(shown.Stage, 0, 4)
                : relay != null && relay.BlowIndex >= 0 && relay.BlowCount > 0 ? FrontRoomsDoorBreakVisual.StageOf(relay.BlowIndex, relay.BlowCount)
                : Mathf.Clamp(blowCount - 1, 0, 4);
            var type = shown != null && shown.Steel ? 1f : 0f;
            if (!RelayHeard(position, out var heard, out var occlusion, out var db, out var behind, out var metres)) return;
            FrontRoomsFmod.OneShot(SoundIds.DoorBlow, heard, SoundIds.Param.Damage, damage, SoundIds.Param.Stage, stage, SoundIds.Param.DoorType, type,
                volumeDb: db, p4: SoundIds.Param.Occlusion, v4: occlusion, p5: SoundIds.Param.Behind, v5: behind);
            if (shown == null && stage >= 2)
                FrontRoomsFmod.OneShot(SoundIds.DoorBlowCrack, heard, SoundIds.Param.Stage, stage, SoundIds.Param.DoorType, type,
                    SoundIds.Param.Occlusion, occlusion, volumeDb: db, p4: SoundIds.Param.Behind, v4: behind);
            if (metres <= 36f) FrontRoomsFmod.Caption("[DOOR BLOWS]", heard);   // by the path heard, not straight metres
        }

        // The picture's new stage, on its swap frame (the hit-stop of D1, D2 and FINAL). 5 is the break, which has its own event.
        void OnDoorStageChanged(FrontRoomsMapWorld.Door door, int stage, bool steel)
        {
            if (door == null || stage < 2 || stage > 4) return;
            if (!RelayHeard(door.position, out var heard, out var occlusion, out var db, out var behind, out _)) return;
            FrontRoomsFmod.OneShot(SoundIds.DoorBlowCrack, heard, SoundIds.Param.Stage, stage, SoundIds.Param.DoorType, steel ? 1f : 0f,
                SoundIds.Param.Occlusion, occlusion, volumeDb: db, p4: SoundIds.Param.Behind, v4: behind);
        }

        /// <summary>A door the Relay strikes or breaks, heard by its path (FrontRoomsRelaySound.HeardWorld; audit truth-5, space-2,
        /// space-3, space-9): the struck leaf itself is left out of the muffle. No Relay sound component: where it is, as before.</summary>
        bool RelayHeard(Vector3 at, out Vector3 heard, out float occlusion, out float db, out float behind, out float metres)
        {
            if (relayBody == null)
            {
                heard = at;
                occlusion = db = behind = 0f;
                metres = listener != null ? Vector3.Distance(listener.position, at) : 0f;
                return true;
            }
            return relayBody.HeardWorld(at, FrontRoomsRelaySound.ShutLeafCost, out heard, out occlusion, out db, out behind, out metres);
        }

        // C10 (RELAY §13 items 1 and 2): no 2D Hunt/Search/Chase/Lost stingers and no release clicks. They said
        // "near" at any range; the Relay is now heard only through its own 3D steps and hum (W2, FrontRoomsRelaySound).
        // L11: it stopped outside the stairwell door; its body sound marks the stop (heard only if its steps are).
        void OnRelayStoppedAtSafeDoor(Vector3 feet)
        {
            if (FrontRoomsFmod.Ready && relayBody != null) relayBody.Scuff(feet, "relay stopped at the safe door");
        }

#if FRONTROOMS_RELAY_V2
        const float CeilingOverEar = 1.2f;

        /// <summary>RELAY 9.4: the only stage-3 signal, from the ceiling over the player, never from OnRelayState. A re-acquisition is the thunk alone (RELAY 8).</summary>
        void OnRelayLockOn(Vector3 feet)
        {
            if (!FrontRoomsFmod.Ready || caught || relay == null) return;
            var ear = listener != null ? listener.position : feet + Vector3.up * 1.6f;
            FrontRoomsFmod.OneShot(relay.LastLockOnReacquired ? SoundIds.RelayLockOnShort : SoundIds.RelayLockOn, ear + Vector3.up * CeilingOverEar);
            FrontRoomsFmod.Note("relay lock-on, " + (relay.LastLockOnReacquired ? "short" : "full") + " cue");
            FrontRoomsFmod.Caption("[ALARM CHIME: YOU ARE SEEN]", null, 2f);
        }

        /// <summary>RELAY 10: it stops at a shut door it may not open and listens; what is heard is its hand on the wood (Red's mix, 2026-12-19).</summary>
        void OnRelayDoorWalled(Vector3 door)
        {
            if (!caught && relayBody != null) relayBody.ListenAt(door);
        }

        /// <summary>RELAY 9.4: it nearly saw the player. One foot scuff from where it stands, under the steps' own rules, so no caption for what cannot be heard.</summary>
        void OnRelayAlmostSeen(Vector3 position)
        {
            if (!FrontRoomsFmod.Ready || caught || relayBody == null) return;
            if (relayBody.Scuff(position, "relay almost saw the player", out var heard)) FrontRoomsFmod.Caption("[IT STOPS AND TURNS]", heard);   // where it was heard (audit space-1)
        }

        /// <summary>
        /// TR19 / TR1 (C07; RELAY 6's CALLED, 总控 12-17): the alarm panel's dry, non-tonal tick (Relay/Clicks, its 2-3 latch ticks)
        /// from the ceiling of the player's room, where the lock-on cue plays: a call the player caused went out, or the stair key's
        /// take signalled the panel (FrontRooms3DGame.RelayCallTick). Never in the stairwell (no warning there). The first three
        /// calls' annunciator buzz (RELAY 6) waits for a recording.
        /// </summary>
        void OnRelayCallTick(FrontRooms3DGame.RelayTickKind kind, Vector3 point)
        {
            if (!FrontRoomsFmod.Ready || caught || map == null || ListenerInSafeZone()) return;
            var ear = listener != null ? listener.position : point + Vector3.up * 1.6f;
            FrontRoomsFmod.OneShot(SoundIds.RelayClicks, ear + Vector3.up * CeilingOverEar);
            FrontRoomsFmod.Note("relay called, panel tick (" + kind + ")");
            FrontRoomsFmod.Caption("[ALARM PANEL CLICKS]", null, 2f);
        }

        // TR19 / TR1 (RELAY 9.4's RESTORE: "the HumBed returns to normal pitch and +3 dB over 1.5 s"): from an encounter's first felt
        // warning (FrontRooms3DGame.RelayWarningHeld) the room hum holds 3 dB down and 40 cents flat, eased in over 2 s under the
        // bursts' own groan (the Groan parameter stays WarnBurst's: this is the voice's own volume and pitch), and when it truly
        // leaves the hum comes back over 1.5 s. Out of the stairwell only; a catch, a floor change and the run's end let it go.
        const float StrainDb = -3f, StrainCents = -40f, StrainInSeconds = 2f, HumReturnSeconds = 1.5f;
        float strain, strainSent = -1f;

        void UpdateHumStrain()
        {
            var target = FrontRooms3DGame.RelayWarningHeld && map != null && !caught && !ListenerInSafeZone() ? 1f : 0f;
            strain = Mathf.MoveTowards(strain, target, Time.deltaTime / (target > strain ? StrainInSeconds : HumReturnSeconds));
            if (!humBed.isValid() || strain == strainSent) return;
            humBed.setVolume(Mathf.Pow(10f, StrainDb * strain / 20f));
            humBed.setPitch(Mathf.Pow(2f, StrainCents * strain / 1200f));
            strainSent = strain;
        }

        /// <summary>TR19 / TR1: RESTORE (FrontRooms3DGame.RelayHumReturns): the held hum comes back, [HUM RETURNS]; with nothing held down (the stairwell, a warning felt a moment before it left) nothing returns.</summary>
        void OnRelayHumReturns()
        {
            if (!FrontRoomsFmod.Ready || caught || strain < .05f) return;
            FrontRoomsFmod.Note("relay restore, the hum returns from " + (StrainDb * strain).ToString("0.0", System.Globalization.CultureInfo.InvariantCulture) + " dB");
            FrontRoomsFmod.Caption("[HUM RETURNS]", null, 2.5f);
        }
#endif

        void OnRelayState(HunterState state)
        {
            FrontRoomsFmod.Note("relay " + state);
            // B3: a chase starts only from no chase (a door broken inside a chase keeps it); Hunt, Search, Lost and Withdraw
            // never sound (C10).
            var chasing = relay != null && relay.Released && RelayChasing;
            if (chasing && !wasChasing) OnChaseStart();
            wasChasing = chasing;
        }

        // ------------------------------------------------------------ B3: the chase's start and its bed (2026-12-19)
        // Red 12-19 09:00 「全部按推荐」 (Documentation/Course/CHASE_SIGNALS_RESEARCH.md 4.3-4.4). At StateChanged(Chase), from no
        // chase: the Relay's body (FrontRoomsRelaySound.ChaseStart: full, or short for a re-lock in the same encounter or within
        // 30 s of a full one) and the 2D bed, in over 0.5 s; the fast heartbeat is UpdateSubjective's. When the chase ends the bed
        // goes out over 3 s with the heartbeat, and nothing plays for losing it (no fake sting, G7).
        EventInstance chaseBed;
        bool wasChasing;

        void OnChaseStart()
        {
            if (!FrontRoomsFmod.Ready || caught || relay == null || ListenerInSafeZone()) return;
#if FRONTROOMS_RELAY_V2
            var reacquired = relay.LastLockOnReacquired;
#else
            var reacquired = false;
#endif
            if (relayBody != null) relayBody.ChaseStart(reacquired);
            if (chaseBed.isValid()) return;
            chaseBed = FrontRoomsFmod.Create2D(SoundIds.RelayChaseBed);
            if (chaseBed.isValid()) chaseBed.start();
        }

        // ------------------------------------------------------------ S3: the set piece's charge (2026-12-19)
        // 教程设计's CS3 (research/tutorial/20_requests.md), 一楼遭遇's CS1 (FrontRooms3DGame.SetPiece.cs): the chase's start is
        // first heard once, safely, behind the reception's sealed glass (CHASE_SIGNALS_RESEARCH.md 3.4). The charge's first frame:
        // the body sound (ChaseStart(false): the rig is behind the glass, so the pane's muffle and the muffled caption), and a beat
        // later W1's wall giving way round it, also through the glass. A trace left where it stood is W1's own (关卡设计 · 追逐信号's
        // WallMarked, raised only when a trace is really left), never a sound of the set piece's.
        const float SetPieceWallAfter = .35f, SetPieceWallHeight = 1.2f;
        float setPieceWallAt = -1f;
        Vector3 setPieceWallPoint;

        void OnSetPieceCharge(Vector3 feet)
        {
            if (!FrontRoomsFmod.Ready || caught || relayBody == null) return;
            relayBody.ChaseStart(false);
            setPieceWallPoint = feet + Vector3.up * SetPieceWallHeight;
            setPieceWallAt = Time.time + SetPieceWallAfter;
        }

        // ------------------------------------------------------------ W1: the wall giving way near it (2026-12-19)
        // Red 12-19 08:51 「墙面变化选 W1」, 09:13 「暗电路交给 W1 的痕迹」, 09:28 「改，用 W1」 (CHASE_SIGNALS_RESEARCH.md 3.2-3.3).
        // 关卡设计 · 追逐信号's FrontRoomsRelayTraces.WallMarked, once per change: MarkLive, a wall near the Relay begins to change
        // (in the open with the player within 12 m): a crack, at most every WallCrackEvery so a walk does not rattle; MarkTrace, a
        // fresh trace where it stayed: a settle. FrontRoomsRelaySound.WallDamage gives the reach (1 within 3 m of path, nothing by
        // 15 m) and the muffle, as its steps have them.
        const float WallCrackEvery = 2.5f;
        float lastWallCrack = float.NegativeInfinity;

        void OnWallMarked(Vector3 at, int kind)
        {
            if (!FrontRoomsFmod.Ready || caught || relayBody == null) return;
            if (kind == FrontRoomsRelayTraces.MarkTrace) { relayBody.WallDamage(at, SoundIds.WallKind.Settle); return; }
            if (kind != FrontRoomsRelayTraces.MarkLive || Time.time - lastWallCrack < WallCrackEvery) return;
            if (relayBody.WallDamage(at, SoundIds.WallKind.Crack)) lastWallCrack = Time.time;
        }

        void UpdateSetPieceWall()
        {
            if (setPieceWallAt < 0f || Time.time < setPieceWallAt) return;
            setPieceWallAt = -1f;
            if (FrontRoomsFmod.Ready && !caught && relayBody != null) relayBody.WallDamage(setPieceWallPoint, SoundIds.WallKind.Crack);
        }

        /// <summary>The bed holds while the chase does (a door break inside it included); it fades over its 3 s release.</summary>
        void UpdateChaseBed()
        {
            if (!chaseBed.isValid()) return;
            if (relay != null && relay.Released && RelayChasing && !caught && !ListenerInSafeZone()) return;
            FrontRoomsFmod.Stop(ref chaseBed);
            FrontRoomsFmod.Note("chase bed out over 3 s");
        }

        void OnCaught()
        {
            caught = true;
            EndEpisode();
            if (!FrontRoomsFmod.Ready) return;
            // Hard cut to silence, then a single ringing tone. The Relay first, so its hum does not start again (B3's fix).
            if (relayBody != null) relayBody.Hush();
            StopRoomTone(true);
            FrontRoomsFmod.Stop(ref chaseBed, true);
            for (var i = 0; i < fixtureVoices; i++) { FrontRoomsFmod.Stop(ref fixtureVoice[i], true); fixtureLamp[i] = -1; }
            FrontRoomsFmod.Stop(ref breath, true);
            FrontRoomsFmod.Stop(ref heartbeat, true);
            FrontRoomsFmod.Stop(ref windowStress, true);
            FrontRoomsFmod.Stop(ref sashStrain, true);
            try
            {
                RuntimeManager.GetBus(SoundIds.BusSfx).stopAllEvents(STOP_MODE.IMMEDIATE);
                RuntimeManager.GetBus(SoundIds.BusAmbience).stopAllEvents(STOP_MODE.IMMEDIATE);
                RuntimeManager.GetBus(SoundIds.BusMusic).stopAllEvents(STOP_MODE.IMMEDIATE);
                RuntimeManager.GetBus(SoundIds.BusReverb).setMute(true);   // the tails stop with the cut (audit mix-4)
            }
            catch (System.Exception e) { Debug.LogWarning("[FrontRoomsAudio] catch cut: " + e.Message); }   // audit robust-1
            ResetTension();
            // Under the ring, the catch itself (Red's mix, 2026-12-19): a contactor and a hand on the coat, on the one bus the cut leaves.
            // A broken door thrown at the player is no hand (CaughtHow DoorThrown).
            if (relay == null || relay.CaughtHow != FrontRoomsCaughtHow.DoorThrown) 
                FrontRoomsFmod.OneShot2D(SoundIds.CaughtGrab, SoundIds.Param.Pulled, chairs != null && chairs.JustPulled ? 1f : 0f);
            FrontRoomsFmod.OneShot2D(SoundIds.Tinnitus);
        }

        /// <summary>
        /// The unlock shot's lock, beat by beat at the keyhole (FrontRoomsDoorShot.Beat; door_shots_plan §3.2): the key in at
        /// 0.55 s, turned at 0.68, the bolt drawn at 0.86 (the commit, DoorUnlocked's frame), the key out at 0.90 or on a
        /// cancel, and on a push the knob at 0.92 and its spring-back at 1.20. KeyPickup's Pocket stays unbound.
        /// A cancel raises the withdraw even before the key reached the keyway: then nothing comes out, so it is silent.
        /// On the dressed EXIT the unlock cut's cues carry the padlock from the insert to the key out (OnExitUnlockCue); only a
        /// cancel's withdraw stays here. The EXIT's knob is its crash bar: the bar clacks home and draws the latch, no spring-back.
        /// </summary>
        void OnDoorShotBeat(ShotKind shot, DoorBeat beat, Vector3 at)
        {
            if (shot != ShotKind.Unlock) return;
            var wasIn = keyInLock;
            if (beat == DoorBeat.KeyApproach || beat == DoorBeat.KeyWithdraw) keyInLock = false;
            else if (beat == DoorBeat.KeyInsert) keyInLock = true;
            if (beat == DoorBeat.KeyApproach || beat == DoorBeat.KeyInsert) unlockExit = ShotExitDoor();
            if (!FrontRoomsFmod.Ready || map == null || caught) return;
            var cut = ExitCut;
            if (cut != null && (beat == DoorBeat.KeyInsert || beat == DoorBeat.KeyTurn || beat == DoorBeat.BoltRetract
                                || (beat == DoorBeat.KeyWithdraw && cut.Committed))) return;
            string id;
            switch (beat)
            {
                case DoorBeat.KeyInsert: id = SoundIds.LockKeyInsert; break;
                case DoorBeat.KeyTurn: id = SoundIds.LockKeyTurn; break;
                case DoorBeat.BoltRetract: id = SoundIds.LockBoltRetract; break;
                case DoorBeat.KeyWithdraw: if (!wasIn) return; id = SoundIds.LockKeyWithdraw; break;
                case DoorBeat.KnobTurn:
                    if (unlockExit != null)
                    {
                        FrontRoomsFmod.OneShot(SoundIds.DoorExitBar, at);
                        FrontRoomsDoorSound.BarPushed(unlockExit.position);
                        return;
                    }
                    id = SoundIds.LockKnobTurn;
                    break;
                case DoorBeat.KnobReturn: if (unlockExit != null) return; id = SoundIds.LockKnobReturn; break;
                default: return;
            }
            FrontRoomsFmod.OneShot(id, at);
        }

        // The unlock shot's door when it is the EXIT (the map's KeyTurnOwner while the shot runs), else null.
        FrontRoomsMapWorld.Door ShotExitDoor()
        {
            var s = map != null ? map.KeyTurnOwner as FrontRoomsDoorShot : null;
            return s != null && s.Door != null && map.IsExitDoor(s.Door) ? s.Door : null;
        }

        // The EXIT's unlock micro cut scene playing now (FrontRoomsExitChain on the map), else null.
        FrontRoomsExitUnlockCut ExitCut
        {
            get
            {
                if (map == null) return null;
                if (exitChain == null || exitChain.Map != map) exitChain = map.GetComponent<FrontRoomsExitChain>();
                return exitChain != null ? exitChain.Cut : null;
            }
        }

        /// <summary>
        /// The EXIT's unlock micro cut scene (FrontRoomsExitUnlockCut.Cue; research/unlock/20_design.md §7), on the unlock
        /// shot's clock at the padlock, from the haul at the staple: the five pin ticks (0.57-0.65) are one take from the
        /// first, since a frame can hold two of them; the seat and the turn at 0.68; the shackle's release at 0.86 is the
        /// commit; then the swivel, the key out, the end link's slip. From the slip the U1 fall (FrontRoomsExitChainFall, §11.8)
        /// raises its own: the chain off the bar (0.97), the open padlock's tap on the wall (1.28), the long side hauling the
        /// chain through the staple (the second ChainRun, 1.27-1.67), the knock on the staple with the sway and the tail on the
        /// carpet (all 1.67), and a link on the wall if one knocks it. A cancel before the release raises none.
        /// </summary>
        void OnExitUnlockCue(string cue, Vector3 at)
        {
            if (!FrontRoomsFmod.Ready || caught) return;
            string id;
            switch (cue)
            {
                case FrontRoomsExitUnlockCut.Cues.PinTick:
                    var first = Time.time - pinTicksAt > .25f;
                    pinTicksAt = Time.time;
                    if (!first) return;
                    id = SoundIds.PadlockKeyIn;
                    break;
                case FrontRoomsExitUnlockCut.Cues.KeySeat: id = SoundIds.PadlockKeySeat; break;
                case FrontRoomsExitUnlockCut.Cues.KeyTurn: id = SoundIds.PadlockKeyTurn; break;
                case FrontRoomsExitUnlockCut.Cues.ShackleRelease: id = SoundIds.PadlockRelease; chainRuns = 0; break;
                case FrontRoomsExitUnlockCut.Cues.ShackleSwivel: id = SoundIds.PadlockSwivel; break;
                case FrontRoomsExitUnlockCut.Cues.KeyOut: id = SoundIds.LockKeyWithdraw; break;
                case FrontRoomsExitUnlockCut.Cues.ChainSlip: id = SoundIds.DoorExitChainSlip; break;
                case FrontRoomsExitUnlockCut.Cues.ChainRun: id = ++chainRuns >= 2 ? SoundIds.DoorExitChainHaul : SoundIds.DoorExitChainRun; break;
                case FrontRoomsExitUnlockCut.Cues.PadlockTap: id = SoundIds.PadlockTap; break;
                case FrontRoomsExitUnlockCut.Cues.PadlockKnock: id = SoundIds.PadlockKnock; break;
                case FrontRoomsExitUnlockCut.Cues.ChainSway: id = SoundIds.DoorExitChainSway; break;
                case FrontRoomsExitUnlockCut.Cues.ChainFloor: id = SoundIds.DoorExitChainFloor; break;
                case FrontRoomsExitUnlockCut.Cues.ChainClink: id = SoundIds.DoorExitChainClink; break;
                default: return;
            }
            FrontRoomsFmod.OneShot(id, at);
        }

        /// <summary>
        /// HUD B's cues (FrontRoomsKeyHud.SoundCue), raised on the HUD's own clock at the start of each motion: 2D, on the
        /// UI bus, so they follow the panel, not the world. The unlock's push and click are left to the 3D lock beats.
        /// </summary>
        void OnHudSoundCue(FrontRoomsHudSoundCue cue)
        {
            if (!FrontRoomsFmod.Ready || caught) return;
            string id;
            switch (cue)
            {
                case FrontRoomsHudSoundCue.PickupFlight: id = SoundIds.HudKeyFlight; break;
                case FrontRoomsHudSoundCue.PickupLand: id = SoundIds.HudKeyLand; break;
                case FrontRoomsHudSoundCue.LockTug: id = SoundIds.HudLockTug; break;
                case FrontRoomsHudSoundCue.UnlockDrop: id = SoundIds.HudUnlockDrop; break;
                case FrontRoomsHudSoundCue.BrokenBuild: id = SoundIds.HudBrokenBuild; break;
                case FrontRoomsHudSoundCue.BrokenKnock: id = SoundIds.HudBrokenKnock; break;
                default: return;
            }
            FrontRoomsFmod.OneShot2D(id);
        }

        void OnPlayerClimbed(Vector3 position) => FrontRoomsFmod.OneShot(SoundIds.Cloth, position);

        // ------------------------------------------------------------ web audio
        void UnlockWebAudio()
        {
#if UNITY_WEBGL && !UNITY_EDITOR
            if (webUnlocked || !RuntimeManager.IsInitialized) return;
            if (Input.anyKeyDown || Input.GetMouseButtonDown(0))
            {
                RuntimeManager.CoreSystem.mixerSuspend();
                RuntimeManager.CoreSystem.mixerResume();
                webUnlocked = true;
            }
#endif
        }
    }
}
