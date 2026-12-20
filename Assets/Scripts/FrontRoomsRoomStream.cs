using System;
using UnityEngine;

/// <summary>
/// The bounded, first-person room stream: the title corridor and the whole
/// playable level. The component owns five reusable room roots: the rooms
/// behind the player, the current room and at least two dressed rooms waiting
/// behind closed doors. The oldest room is recycled to the front only once the
/// door behind the player has shut.
/// </summary>
public sealed partial class FrontRoomsRoomStream : MonoBehaviour
{
    // Up to two rooms behind, the current room, and two or three prepared
    // rooms ahead. A room only changes profile while it is out of sight.
    public const int MaxRooms = 5;
    public const float RoomWidth = 11.5f;
    public const float RoomHeight = 2.9f;
    public const float RoomLength = 12f;
    const float DoorWidth = 2.4f;
    // Keep the threshold return almost flush with the door plane. A deep
    // return leaves a dark inner side visible when the leaf is open, which
    // reads as looking into a hollow model instead of a normal doorway.
    const float DoorWallDepth = .04f;
    // The header bottom (2.66 m) is the frame's head: the opening stays
    // 2.4 m between the jamb linings and 2.66 m under the head lining.
    const float DoorHeaderHeight = .24f;
    // stream_door_frame (2026-10-29, Red: the leaves hung in the air with a
    // slit at both jambs): the door is a 1990 commercial double-acting pair in
    // a cased walnut frame, built by FrontRoomsDoubleDoorKit (shared with the
    // station's static entrance). The reveals and the Exit room's wall sign
    // read its lining and casing.
    const float DoorHeadBottom = RoomHeight - DoorHeaderHeight;
    const float DoorLiningThickness = FrontRoomsDoubleDoorKit.LiningThickness;
    const float DoorCasingProud = FrontRoomsDoubleDoorKit.CasingProud;
    const float WallThickness = .26f;
    // The rear seal belongs to the room behind a threshold. Keep it just
    // inside the next room so it cannot sit on the same plane as the door
    // leaves when a pooled room is recycled onto that threshold.
    const float RearSealOffset = .24f;
    const float BoundaryMargin = .34f;
    /// <summary>The title camera's crawl, metres per second. The game eases it out when the player takes over.</summary>
    public const float TitleSpeed = 1.15f;
    // The title crawl is intentionally slow, but the start trigger should
    // feel like a handoff into play rather than another title beat. Accelerate
    // over a short ramp, then settle precisely on the next room's authored
    // Entry / 2m inside anchor.
    const float TransitionSpeed = 6.2f;
    const float TransitionFinalSpeed = 1.2f;
    const float TransitionAccelerationSeconds = .36f;
    public const float DoorOpenSeconds = .9f;
    const float RecycleDistance = 8f;
    // A multiple of every world-projected period (0.75, 1, 1.2, 8, 12.8 m).
    const float RebaseThreshold = 192f;
    const float LogoDelay = .7f;
    const float LogoFadeSeconds = 4f;
    const float LogoExitSeconds = .55f;
    // Drop-ceiling grid in world space: 2' across X, 4' along Z. Both divide
    // the 192 m rebase, so fixtures stay in their grid cells after a rebase.
    const float GridX = .6f;   // ceiling grid (metric module, LEVEL_MODULE_SPEC)
    const float GridZ = 1.2f;
    const float TrofferWidth = GridX;
    const float TrofferLength = GridZ;
    static readonly float[] FixtureZ = { 1.7f, 4.55f, 7.4f, 10.25f };
    // Troffer columns in 2' grid cells from the room's centreline. The centre
    // column comes first so fixtures 0..3 are the shadow casters; the side
    // columns light the walls the way a real drop-ceiling grid does.
    static readonly int[] FixtureColumns = { 0, -6, 6 };
    /// <summary>Q2 (A111): the second L11 of a lamp channel is named "fluorescent diffuser N" + this (CacheRoomLightVisuals).</summary>
    public const string SecondDiffuserSuffix = " b";
    static int FixtureCount => FixtureColumns.Length * FixtureZ.Length;
    // Room-stream lights use a deterministic variation per sequence rather
    // than one global flash cue. The sequence is hashed, so recycling a pool
    // slot never repeats the same behaviour simply because it is the same
    // GameObject.
    const int LightRandomSeed = 24017;
    // Door culling (技术美术调研 row 1, research/tech_art/20_ranked_changes.md 3.1; Red 2026-11-04 12:49 in its chat,
    // "全部按推荐"): a room is drawn while the camera can see any of it: its own room, every room reached from there
    // through doors that are open, moving or broken, or whose lite is LIVE, and the room just past the first shut door in
    // sight (round its lites and between its leaves a shut door still shows slivers of that room). A room that nothing
    // shows keeps its colliders, audio, doors and lamp clocks; only its drawing and its lamps' light stop.
    /// <summary>Lab switch (tech_art measurements): false draws and lights every loaded room, as before row 1.</summary>
    public static bool PortalCulling = true;
    // A door the camera is about to unlatch counts as open this far before its reach, so the room it will show past the
    // next shut door is drawn before the leaves part.
    const float PortalWakeMargin = .75f;
    // The lamps of a room going out of sight fade over the door lite's own LIVE / DARK time (FrontRoomsDoorLite.FadeSeconds).
    const float PortalFadeSeconds = .4f;

    [Tooltip("Optional room authoring template. A copy is placed inside each streamed room root.")]
    public GameObject roomTemplate;

    [SerializeField, Tooltip("Keep the title and arrival stream on authored Level 0 Lobby replicas. Player control is handed off separately after arrival.")]
    bool lobbyOnlyTitle = true;

    [SerializeField, Tooltip("Empty Lobby rooms after the handoff room before the first furnished profile.")]
    int emptyLeadRooms = 2;

    [Header("Practical light response")]
    [SerializeField, Range(0f, 1f), Tooltip("Scales the diffuse contribution of each fluorescent practical. The same coefficient drives point-light output and bounceIntensity.")]
    float diffuseCoefficient = .82f;

    // Corridor beams (技术美术调研 row 9, research/tech_art/20_ranked_changes.md 3.9; Red 2026-11-04 12:49 in its chat,
    // "全部按推荐"): the 12 additive VolumetricBeam renderers a room had (an MPB each, about 1 % of the lamp colour at their
    // peak) are gone from every room. Visible dust in lamp light comes back only where a room family asks for it
    // (SetRoomDust, FrontRoomsDustShaft): one shared material, no MPB, faded at the scene's depth and edge-on.

    sealed class RoomSlot
    {
        public GameObject root;
        public Transform entry;
        public Transform leftDoor;
        public Transform rightDoor;
        // The leaves under their pivots, the frame, and each leaf's moving
        // hinge half (the swing-side barrels and the centre channels): it
        // stays on the frame while the leaf turns on those barrels, and goes
        // with the leaf when it turns on the other face's barrels.
        public Transform leftLeaf, rightLeaf, doorFrame, leftHingeBody, rightHingeBody;
        public int hingeSide;
        // Zone doors (FrontRoomsDoubleDoorKit.Zones; research/double_doors/20_design.md A2-A3): the far door as the kit's pair
        // (the transforms above are filled from it) and the look it wears (Level0 at build; TitleRooms.DressSlotDoor).
        public FrontRoomsDoubleDoorKit.Pair door;
        public FrontRoomsDoubleDoorKit.Zone doorZone;
        public int doorFamilySide;
        // The analytical mover normally avoids physics queries. Keep the
        // doorway colliders explicitly so a player cannot step into a swung
        // leaf or the thin wall returns and then see their internal faces.
        public BoxCollider[] doorwayColliders;
        public GameObject rearSeal;
        public int sequence;
        public RoomRule rule;
        public float startZ;
        public float endZ;
        public float doorProgress;
        public bool doorOpening;
        public bool doorOpen;
        // The terminal door swinging shut for good (CloseTerminalDoor). The
        // title's doors snap shut instead: its camera never looks back.
        public bool doorClosing;
        // +1: the leaves swing into the next room (+Z); -1: back into this one,
        // when an ended stream's door is opened from its far side.
        public float doorSwing = 1f;
        // Natural swing (game visual, 2026-11-12; Red 18:21:55, research/double_doors/30_build.md "Natural door swing"): an
        // opening that left a shut frame follows FrontRoomsDoorSwing per leaf (a push, a coast, the stops, the bounces) on the
        // opening's own clock (doorProgress x DoorOpenSeconds), then doorSettle seconds past it until both leaves rest. An
        // opening from part-way and an instant one keep the smoothstep (nothing jumps).
        public bool doorNatural;
        public float doorSettle;
        // A closing's start (CloseTerminalDoor): each leaf's angle then (degrees, unsigned) and the progress it left from.
        public float closeFromLeft, closeFromRight, closeFromProgress;
        // Broken by the Relay: the door stays open and never auto-closes.
        public bool doorBroken;
        public bool connected;
        public bool doorSoundPlayed;
        public AudioSource doorAudio;
        public Light[] roomLights;
        public float[] lightBaseIntensity;
        public bool[] lightWasEnabled;
        // Every fixture is its own ballast: it strikes after its own delay,
        // flickers its own count, rises at its own rate, and may be failing
        // (sways forever) or dead (never lights). Nothing waits for the room.
        public LampState[] lampState;
        public float[] lampDelay;
        public int[] lampFlickerCount;
        public float[] lampFlickerElapsed;
        public float[] lampFlickerPeriod;
        public float[] lampFlickerOnFraction;
        public float[] lampFlickerPhase;
        public float[] lampRevealSeconds;
        public float[] lampRevealProgress;
        public float[] lampRiseFrom;
        public bool[] lampUnstable;
        public bool[] lampDead;
        public float[] lampUnstableElapsed;
        public float[] lampNoisePhase;
        public Transform[] fixtures;
        public Renderer[] lightDiffusers;
        // The lens is the troffer kit's (FrontRoomsTrofferKit): it keeps the kit's material and tops out at its LensPeak.
        public bool[] lightDiffuserKit;
        public MaterialPropertyBlock[] lightDiffuserBlocks;
        // Q2 (A111, FrontRoomsLampKit.SquarePairOffset): the room hangs a pair of L11 where it hung each L03 (SquareLamps when it
        // was built): each lamp channel's second lens ("fluorescent diffuser N b", driven with the first), which channels hang
        // L11 (their lenses keep their own materials as built: the desktop lens's second slot is the depth lens), and those.
        public bool squareLamps;
        public Renderer[] lightDiffusersB;
        public bool[] lightDiffuserSquare;
        public Material[][] lightDiffuserMaterials;
        public MaterialPropertyBlock[] lightDiffuserBlocksB;
        // Dust in lamp light (row 9, SetRoomDust): 0 = clear air (every room today). The shafts, one under each troffer's
        // lens, are built the first time the room's air is dusty and follow its lamps from then on.
        public float dust;
        public MeshRenderer[] dustShafts;
        public Light[] dustLights;
        public uint[] dustValues;
        // Q2: the shaft under each lamp's second L11 (one under each lens, at L11's size).
        public MeshRenderer[] dustShaftsB;
        public uint[] dustValuesB;
        public float[] lightOutputLevel;
        public bool[] lightOutputEnabled;
        public GameObject[] profileVariants;
        // EXIT signs per profile variant (index = RoomRule; null where a profile has none).
        // Only the room's own rule's signs are configured and ticked.
        public FrontRoomsExitSign[][] exitSigns;
        // Set once the room's lamps are cued (ScheduleRoomLight / ActivateRoomLightImmediately):
        // a loose exit-sign lamp only plays its drop-outs while someone can be there.
        public bool lampsScheduled;
        // Title rooms (FrontRoomsRoomStream.TitleRooms; only with a programme other than Today): the family this slot stands
        // for, its vignette while it is here, lights off behind a shut title door, Descent's WAKE room, the slot's own L03
        // channel targets (handed back when a vignette with lamps of its own leaves), a family lamp's second renderer and
        // halo, and the shell pieces a vignette may put away.
        public TitleFamily family;
        public FrontRoomsTitleVignette vignette;
        public bool lightsDimmed, wakeLit;
        public Light[] ownLights;
        public float[] ownBaseIntensity;
        public bool[] ownWasEnabled, ownDiffuserKit, ownDiffuserSquare;
        public Renderer[] ownDiffusersB;
        public Renderer[] ownDiffusers, lightSecond, lightHalo;
        public MaterialPropertyBlock[] lightSecondBlocks, lightHaloBlocks;
        public GameObject shellFloor;
        public GameObject[] shellBaseboards;
        // Door culling (row 1, UpdatePortals): whether the camera can see any of this room. Not seen, nothing of it is
        // drawn (forceRenderingOff; its outlet sets off) while its colliders, audio, doors and lamp clocks run on as before;
        // portalGain fades its lamps' light (1 = what their own clocks say, 0 = off).
        public bool portalSeen = true;
        public bool portalDrawn = true;
        public float portalGain = 1f;
        public readonly System.Collections.Generic.List<Renderer> portalRenderers = new System.Collections.Generic.List<Renderer>(160);
        public readonly System.Collections.Generic.List<FrontRoomsWallFixtureSet> portalFixtureSets = new System.Collections.Generic.List<FrontRoomsWallFixtureSet>(8);
        // stream_feedback (TitleRooms, OpenSeam): the far door is the Run! room's seam, put away and open for good (no swing, no
        // sound, never shut behind the camera); its objects, gathered once, come back when the head leaves (CloseSeam).
        public bool seamOpen;
        public GameObject[] seamParts;
    }

    enum LampState { Off, Waiting, Striking, Rising, Steady, Unstable, Dead }

    Camera streamCamera;
    Material wallMaterial;
    Material floorMaterial;
    Material ceilingMaterial;
    Material trimMaterial;
    Material fixtureMaterial;
    Material doorMaterial;
    Material[] profileWallMaterials;
    Material[] profileFloorMaterials;
    Material[] profileCeilingMaterials;
    Material officeMetalMaterial;
    Material officeDarkMaterial;
    Material runChromeMaterial;
    Material runVinylMaterial;
    Material runBedMaterial;
    Material runRailMaterial;
    Material doorHardwareMaterial;
    AudioClip doorCreakClip;
    AudioClip doorLatchClip;
    AudioClip doorTravelClip;
    readonly RoomSlot[] pool = new RoomSlot[MaxRooms];
    readonly Vector3[] movementScratch = new Vector3[1];
    int currentPoolIndex;
    int currentSequence;
    int transitionPoolIndex = -1;
    float centerX;
    float titleElapsed;
    float transitionElapsed;
    float transitionStartZ;
    float pendingTargetZ;
    float logoVisibility;
    float firstDoorMotionProgress;
    int recycledCount;
    int rebaseCount;
    float maxExposure;
    bool initialized;
    bool startRequested;
    bool hasControl;
    bool isEntering;
    int firstPlayableSequence = -1;
    // Ended for play (EndStreamAt): nothing recycles or rebases, rooms past
    // the terminal room are put away, and the terminal door is the game's.
    bool frozen;
    int terminalSequence = int.MaxValue;
    bool terminalLocked;
    // The next room's rear seal, kept standing behind the shut terminal door
    // (its own room is put away) so the leaves' slits show a wall, not the void.
    GameObject terminalSeal;

    // stream_feedback (Red, 2026-11-12 18:19:31 in the game visual chat, with a picture of the title TV: "then remove the small TV
    // from the infinite-stream rooms; the stream no longer needs one"): the title corridor's TV (title_tv, tutorial T6 of
    // 2026-10-22: Kit_CRTTV on Kit_TVWallBracket on the second room's end wall, the TitleTV sound role) is gone, with its build,
    // recycle and teardown steps. The waiting room's dark wall TV went too (FrontRoomsTitleVignettes.Waiting). The station's
    // own TV (FrontRoomsStationDress, the game's Floor 1 and floor stations) is not the stream's and stays.

    /// <summary>Raised once per door, when its latch first releases.</summary>
    public event Action<int, Vector3> DoorOpeningStarted;

    public bool HasControl => hasControl;
    public bool IsEntering => isEntering;
    public float LogoVisibility => logoVisibility;
    /// <summary>
    /// Progress of the first visible door. The title mark uses this as its
    /// motion clock, so the two trailing S forms move only when the physical
    /// door begins to open instead of after an arbitrary title delay.
    /// </summary>
    public float FirstDoorProgress => firstDoorMotionProgress;
    public int RoomCount => initialized ? MaxRooms : 0;
    public int RecycledCount => recycledCount;
    public int RebaseCount => rebaseCount;
    public int CurrentRoomNumber => currentSequence;
    public bool LobbyOnlyTitle => lobbyOnlyTitle;
    public RoomRule CurrentRule
    {
        get
        {
            var current = FindSequence(currentSequence);
            return current == null ? RoomRule.Lobby : current.rule;
        }
    }
    public float CameraZ => streamCamera == null ? 0f : streamCamera.transform.position.z;
    public Vector3 PendingAnchorPosition { get; private set; }
    public float MaxExposure => maxExposure;
    public float MaxExposureDistance => RoomLength * MaxRooms;
    public int MaxExposedRooms => MaxRooms;
    public float CenterX => centerX;
    /// <summary>Sum of every floating-origin shift, so callers can move their own world positions with the rooms.</summary>
    public float TotalRebaseShift { get; private set; }
    public bool IsPlayable => !lobbyOnlyTitle && firstPlayableSequence >= 0;
    /// <summary>Sequence of the first furnished room after the empty lead rooms, or -1 before the handoff.</summary>
    public int FirstProfileSequence => IsPlayable ? firstPlayableSequence + LeadRooms + 1 : -1;
    int LeadRooms => Mathf.Max(0, emptyLeadRooms);
    /// <summary>True once EndStreamAt has handed the remaining rooms to play.</summary>
    public bool IsEnded => frozen;
    /// <summary>The room whose far door leads out of the ended stream, or -1.</summary>
    public int TerminalSequence => frozen ? terminalSequence : -1;
    /// <summary>The oldest room still loaded: the far end of the corridor behind the camera.</summary>
    public int OldestSequence => initialized ? FindOldestRoom()?.sequence ?? 0 : 0;
    /// <summary>While true the terminal door stays shut even when the player walks up to it.</summary>
    public bool TerminalDoorHeld { get; set; }
    /// <summary>The terminal door has opened at least part way and has not been shut for good.</summary>
    public bool TerminalDoorOpen
    {
        get
        {
            var room = frozen ? FindSequence(terminalSequence) : null;
            return room != null && !terminalLocked && room.doorProgress > 0f;
        }
    }
    /// <summary>CloseTerminalDoor was called and the leaves are back in the frame: the stream rooms can no longer be seen.</summary>
    public bool TerminalDoorShut
    {
        get
        {
            var room = frozen ? FindSequence(terminalSequence) : null;
            return room != null && terminalLocked && !room.doorClosing && room.doorProgress <= 0f;
        }
    }

    /// <summary>Build the fixed room pool around the camera's current position.</summary>
    public void Initialize(Camera camera, Material wall, Material floor, Material ceiling,
        Material trim, Material fixture, Material door, AudioClip doorCreak = null,
        AudioClip doorLatch = null, AudioClip doorTravel = null,
        Material[] profileWalls = null, Material[] profileFloors = null, Material[] profileCeilings = null)
    {
        streamCamera = camera;
        wallMaterial = wall;
        floorMaterial = floor;
        ceilingMaterial = ceiling;
        trimMaterial = trim;
        fixtureMaterial = fixture;
        doorMaterial = door;
        profileWallMaterials = profileWalls;
        profileFloorMaterials = profileFloors;
        profileCeilingMaterials = profileCeilings;
        doorCreakClip = doorCreak;
        doorLatchClip = doorLatch;
        doorTravelClip = doorTravel;
        initialized = false;
        startRequested = false;
        hasControl = false;
        isEntering = false;
        titleElapsed = 0f;
        transitionElapsed = 0f;
        transitionPoolIndex = -1;
        recycledCount = 0;
        rebaseCount = 0;
        maxExposure = 0f;
        logoVisibility = 0f;
        firstDoorMotionProgress = 0f;
        lobbyOnlyTitle = true;
        firstPlayableSequence = -1;
        TotalRebaseShift = 0f;
        frozen = false;
        detailReleased = false;
        ClearTeardown();
        terminalSequence = int.MaxValue;
        terminalLocked = false;
        TerminalDoorHeld = false;

        // Title rooms: the programme and its bank of family vignettes (nothing with Today, the default).
        BeginTitleRooms(false);
        // Zone doors (D-3): this stream's terminal door takes station D's face when the run starts (OnMapRunStartedStationFace).
        stationFaceStream = this;

        var cameraZ = streamCamera == null ? 0f : streamCamera.transform.position.z;
        centerX = streamCamera == null ? 0f : streamCamera.transform.position.x;
        var firstStart = cameraZ - RoomLength * .5f;
        for (var i = 0; i < MaxRooms; i++)
        {
            var room = new RoomSlot();
            room.sequence = i;
            room.rule = RuleForStreamSequence(i);
            room.startZ = firstStart + i * RoomLength;
            room.endZ = room.startZ + RoomLength;
            room.root = new GameObject("Stream room / " + i.ToString("000"));
            room.root.transform.SetParent(transform, false);
            room.root.transform.position = new Vector3(centerX, 0f, room.startZ);
            BuildRoom(room, i);
            pool[i] = room;
            if (TitleRoomsOn)
            {
                AssignTitleFamily(room, i);
                ResetRoomLights(room);
                RefreshRoomMaterials(room);
            }
        }
        // The first title room is already occupied when the sequence begins.
        // Subsequent rooms receive their light cue from the door that connects
        // them, so the corridor can fall away into darkness beyond the first
        // threshold.
        ActivateRoomLightImmediately(pool[0]);
        currentPoolIndex = 0;
        currentSequence = 0;
        maxExposure = MaxRooms;
        initialized = true;
        // No pop-in (STREAM-LOD): every room as built keeps its detail at any distance (HoldDetail).
        for (var i = 0; i < MaxRooms; i++) if (pool[i] != null) HoldDetail(pool[i].root);
        UpdatePortals(0f);
        // GLASS G6 HOOK: no title-stream cubes yet, so the title rooms reflect the Level 0 cube, not Unity's default sky.
        if (Application.isPlaying) FrontRoomsLook.SetZoneReflection(FrontRoomsLook.ReflectionZone.Level0, 0f);
    }

    /// <summary>
    /// Edit-mode reference: one room per profile laid end to end with doors
    /// open and lights on, built by the same code as the runtime pool. It is
    /// a view of the generator, not a pool — nothing here ticks or recycles.
    /// </summary>
    public void BuildEditorPreview(Material wall, Material floor, Material ceiling,
        Material trim, Material fixture, Material door,
        Material[] profileWalls, Material[] profileFloors, Material[] profileCeilings)
    {
        wallMaterial = wall;
        floorMaterial = floor;
        ceilingMaterial = ceiling;
        trimMaterial = trim;
        fixtureMaterial = fixture;
        doorMaterial = door;
        profileWallMaterials = profileWalls;
        profileFloorMaterials = profileFloors;
        profileCeilingMaterials = profileCeilings;
        centerX = 0f;
        // Title rooms: with a programme other than Today the preview also shows every family vignette (BuildTitleFamilyPreview).
        BeginTitleRooms(true);
        var profiles = (RoomRule[])Enum.GetValues(typeof(RoomRule));
        for (var i = 0; i < profiles.Length; i++)
        {
            var room = new RoomSlot { sequence = i, rule = profiles[i], startZ = i * RoomLength };
            room.endZ = room.startZ + RoomLength;
            room.root = new GameObject("Profile " + i + " / " + profiles[i]);
            room.root.transform.SetParent(transform, false);
            room.root.transform.localPosition = new Vector3(0f, 0f, room.startZ);
            BuildRoom(room, i);
            room.doorProgress = 1f;
            ApplyDoorPose(room);
            ActivateRoomLightImmediately(room);
        }
        BuildTitleFamilyPreview(profiles.Length);
    }

    /// <summary>
    /// The playable cycle, counted from the first furnished room: Shift,
    /// Office, Run, Exit, then a Lobby breather. Later cycles repeat the same
    /// semantic beats while the light profile and door timing continue to vary
    /// by sequence number.
    /// </summary>
    public static RoomRule RuleForProfileIndex(int profileIndex)
    {
        switch (((profileIndex % 5) + 5) % 5)
        {
            case 0: return RoomRule.Shift;
            case 1: return RoomRule.Office;
            case 2: return RoomRule.Run;
            case 3: return RoomRule.Exit;
            default: return RoomRule.Lobby;
        }
    }

    RoomRule RuleForStreamSequence(int sequence)
    {
        // The title corridor and the first rooms after the handoff are empty
        // Lobby replicas. Furnished profiles start only beyond the rooms that
        // already exist at the handoff, so nothing is re-dressed in view.
        if (!IsPlayable) return RoomRule.Lobby;
        var profileIndex = sequence - FirstProfileSequence;
        return profileIndex < 0 ? RoomRule.Lobby : RuleForProfileIndex(profileIndex);
    }

    /// <summary>The profile of any sequence, loaded or not.</summary>
    public RoomRule RuleAt(int sequence)
    {
        var room = FindSequence(sequence);
        return room == null ? RuleForStreamSequence(sequence) : room.rule;
    }

    /// <summary>
    /// Advance the title, arrival transition, door animation and bounded pool.
    /// No room or mesh is allocated in this method after Initialize returns.
    /// </summary>
    public void Tick(float dt)
    {
        if (!initialized || streamCamera == null) return;
        // title_warm L2: while the start door swings shut, a few pieces of its release a frame (nothing queued before that).
        StepTeardown();
        dt = Mathf.Clamp(dt, 0f, .1f);
        titleElapsed += dt;
        if (!startRequested)
        {
            logoVisibility = Mathf.Clamp01(Mathf.Max(0f, titleElapsed - LogoDelay) / LogoFadeSeconds);
            MoveTitleCamera(dt);
        }
        else if (isEntering)
        {
            logoVisibility = Mathf.MoveTowards(logoVisibility, 0f, dt / LogoExitSeconds);
            TickArrival(dt);
        }
        TickNearbyDoors(dt);
        TickRoomLights(dt);
        var firstDoor = FindSequence(0);
        if (firstDoor != null) firstDoorMotionProgress = Mathf.Max(firstDoorMotionProgress, firstDoor.doorProgress);
        else firstDoorMotionProgress = 1f;
        MaintainPool();
        RebaseIfNeeded();
        if (TitleRoomsOn) UpdateTitleLook();
        UpdatePortals(dt);
    }

    /// <summary>
    /// Begin the next-door handoff. Repeated calls are intentionally harmless.
    /// </summary>
    public void RequestStart()
    {
        if (!initialized || hasControl || startRequested || frozen) return;
        var current = FindCurrentRoom();
        // stream_feedback: from the Run! room's head the next door is its tail's (the seam between them is no door).
        if (current.seamOpen && FindSequence(current.sequence + 1) != null) current = FindSequence(current.sequence + 1);
        var next = FindSequence(current.sequence + 1);
        if (next == null) return;
        startRequested = true;
        isEntering = true;
        transitionPoolIndex = PoolIndex(next);
        transitionElapsed = 0f;
        transitionStartZ = streamCamera.transform.position.z;
        var targetAnchor = next.entry == null
            ? new Vector3(centerX, streamCamera.transform.position.y, next.startZ + 2f)
            : next.entry.position;
        pendingTargetZ = targetAnchor.z;
        PendingAnchorPosition = new Vector3(targetAnchor.x, streamCamera.transform.position.y, targetAnchor.z);
        next.connected = false;
        // The next room stays closed until it reaches the normal proximity
        // trigger. Opening its animation here would make a distant door play
        // its creak before the player can see or hear the hinge move.
        next.doorOpening = false;
        BeginDoorOpening(current);
    }

    /// <summary>
    /// The first room, from the camera's room forward, whose far door is still
    /// shut and not moving: nothing beyond it has been seen yet. -1 when no
    /// such room is loaded.
    /// </summary>
    public int FirstClosedDoorSequence()
    {
        if (!initialized || streamCamera == null) return -1;
        for (var room = FindCurrentRoom(); room != null; room = FindSequence(room.sequence + 1))
            if (!room.doorOpen && !room.doorOpening && !room.doorBroken && room.doorProgress <= 0f) return AirlockTerminal(room);
        return -1;
    }

    /// <summary>
    /// Play starts where the camera is: the stream ends at room
    /// <paramref name="sequence"/>, whose shut far door the game connects to
    /// the generated map. Rooms beyond that door (sealed, never seen) are put
    /// away, the title crawl stops, and nothing recycles or rebases any more,
    /// so the rooms that are left stay where the map expects them. The
    /// room's end wall is carried out to <paramref name="facadeHalfWidth"/>
    /// either side of the centreline (outside its side walls), so from the map
    /// the door sits in one continuous wall. The terminal door then opens by
    /// proximity like every stream door, unless TerminalDoorHeld, and shuts
    /// for good on CloseTerminalDoor.
    /// </summary>
    public void EndStreamAt(int sequence, float facadeHalfWidth)
    {
        if (!initialized || frozen) return;
        var terminal = FindSequence(sequence);
        if (terminal == null) return;
        // Title rooms: a sealed family terminal (Descent) turns to Level 0, the rooms behind light up again.
        PrepareTitleHandoff(terminal);
        frozen = true;
        terminalSequence = sequence;
        terminalLocked = false;
        startRequested = true;
        isEntering = false;
        hasControl = true;
        transitionPoolIndex = -1;
        var next = FindSequence(sequence + 1);
        if (next?.rearSeal != null)
        {
            terminalSeal = next.rearSeal;
            terminalSeal.transform.SetParent(terminal.root.transform, true);
            terminalSeal.SetActive(true);
            next.rearSeal = null;
        }
        for (var i = 0; i < MaxRooms; i++)
        {
            var room = pool[i];
            if (room == null || room.sequence <= sequence) continue;
            room.connected = false;
            if (room.doorAudio != null) room.doorAudio.Stop();
            ResetRoomLights(room);
            room.root.SetActive(false);
        }
        BuildFacade(terminal, facadeHalfWidth);
        // The door's map-side reveals now meet the facade and the map's walls,
        // which take shadows: so do they.
        foreach (var renderer in terminal.root.GetComponentsInChildren<Renderer>(true))
            if (renderer.gameObject.name.EndsWith("/ far side", StringComparison.Ordinal)) renderer.receiveShadows = true;
        // Q16: the evacuation placard goes up on the map side of this door once the run starts
        // (research/placard/10_spec.md §4.6). The far-side reveal plane is the face it sits on.
        var roomRoot = terminal.root.transform;
        FrontRoomsPlacard.Prepare(roomRoot, roomRoot.TransformPoint(0f, 0f, RoomLength), roomRoot.TransformPoint(0f, 0f, RoomLength + DoorWallDepth * .5f + .002f).z);
        // Door culling (row 1): the player holds the camera now and may look anywhere, so every room the stream keeps is
        // drawn again with its lamps at full, before the first frame of play.
        UpdatePortals(0f);
        // No pop-in (STREAM-LOD): what the handoff added to the terminal room (facade, placard) keeps its detail too.
        HoldDetail(terminal.root);
    }

    /// <summary>
    /// Once the terminal door has shut for good: destroy one piece of the
    /// stream the map no longer needs. First the title bank's spare vignettes, then
    /// every room but the terminal one
    /// (whose end wall and door still face the map), then that room's unused
    /// profile variants. One per call, so the teardown is spread over frames.
    /// Before any of them, what is left of the start door's release (StepTeardown), a few pieces a call.
    /// False when nothing is left to remove. Tick must not run afterwards.
    /// </summary>
    public bool DisposeOneRoom()
    {
        if (!frozen || !terminalLocked) return false;
        // Close the terminal room off at the back before the rooms behind it go,
        // so the door's slits look into a shut room, not the void.
        var last = FindSequence(terminalSequence);
        if (last?.rearSeal != null && !last.rearSeal.activeSelf) last.rearSeal.SetActive(true);
        // title_warm L2: first what is left of the release (it all went before any room did, and still does), a few pieces a call.
        if (StepTeardown()) return true;
        // Title rooms: the bank's vignettes that stand in no room, one a call, then the bank.
        if (DisposeOneTitleBankPiece()) return true;
        for (var i = 0; i < MaxRooms; i++)
        {
            var room = pool[i];
            if (room == null || room.sequence == terminalSequence) continue;
            Destroy(room.root);
            pool[i] = null;
            return true;
        }
        var terminal = FindSequence(terminalSequence);
        if (terminal?.profileVariants == null) return false;
        for (var v = 0; v < terminal.profileVariants.Length; v++)
        {
            var variant = terminal.profileVariants[v];
            if (variant == null || variant.activeSelf) continue;
            Destroy(variant);
            terminal.profileVariants[v] = null;
            return true;
        }
        return false;
    }

    // Door vision (T-L1): a stream lite is LIVE once the room behind this door is connected (its rear seal down) or the door
    // is opening or open, so the seal never shows through and at most one connected room is seen through a lite.
    bool LiteReady(RoomSlot room)
    {
        if (room == null) return false;
        if (terminalLocked && room.sequence == terminalSequence) return false;
        if (room.doorOpening || room.doorOpen || room.doorProgress > 0f) return true;
        var next = FindSequence(room.sequence + 1);
        return next != null && next.connected && (next.rearSeal == null || !next.rearSeal.activeSelf);
    }

    /// <summary>Swing the terminal door shut and keep it shut: the way back to the stream rooms is gone.</summary>
    public void CloseTerminalDoor()
    {
        if (!frozen || terminalLocked) return;
        terminalLocked = true;
        // No pop-in (STREAM-LOD): the way back is gone, so every level the stream held goes back to the kit's own.
        // title_warm L2: queued here, given back a few groups a frame (BeginReleaseDetail, StepTeardown).
        BeginReleaseDetail();
        // stream_feedback (Red 2026-11-12 18:46:29: any door that does not open by default): from here the start door is locked for
        // good; tried from the map (E, the touch USE, the body) it rattles like the keyless basement door (FrontRoomsLockedDoor).
        var lockedRoom = FindSequence(terminalSequence);
        if (lockedRoom != null && !lockedRoom.doorBroken)
        {
            FrontRoomsLockedDoor.AttachPairLeaf(lockedRoom.leftLeaf, -1, "start door");
            FrontRoomsLockedDoor.AttachPairLeaf(lockedRoom.rightLeaf, 1, "start door");
        }
        // Title rooms: the family lamps' URP data goes before the game destroys the stream's Lights (ReleaseTitleLampData).
        ReleaseTitleLampData();
        var room = FindSequence(terminalSequence);
        // Door vision (T-L1): the terminal door's lites go DARK for good.
        if (room != null)
        {
            if (room.leftLeaf != null) foreach (var lite in room.leftLeaf.GetComponentsInChildren<FrontRoomsDoorLite>(true)) lite.SetDead();
            if (room.rightLeaf != null) foreach (var lite in room.rightLeaf.GetComponentsInChildren<FrontRoomsDoorLite>(true)) lite.SetDead();
        }
        if (room == null || room.doorProgress <= 0f) return;
        // Natural swing: the closing leaves from where each leaf stands (TitleLeafAngle), read before doorClosing is set.
        room.closeFromLeft = TitleLeafAngle(room, -1);
        room.closeFromRight = TitleLeafAngle(room, 1);
        room.closeFromProgress = Mathf.Clamp01(room.doorProgress);
        room.doorNatural = false;
        room.doorOpen = false;
        room.doorOpening = false;
        room.doorClosing = true;
        if (BodyDoors) BeginBodyTerminalSeal(room);
    }

    /// <summary>
    /// The terminal room's end wall carried out past its side walls. These
    /// strips stand in the gap between the room and the map's start-area
    /// walls, so only their map side is ever seen: flush with the door
    /// returns, in the room's own (world-projected) paper, so the print runs
    /// on across the joint.
    /// </summary>
    void BuildFacade(RoomSlot room, float halfWidth)
    {
        var inner = RoomWidth * .5f;
        var span = halfWidth - inner;
        if (span <= .01f) return;
        var wall = RoomWallMaterial(room);
        Box(room.root.transform, "door wall extension left", new Vector3(-(inner + span * .5f), RoomHeight * .5f, RoomLength), new Vector3(span, RoomHeight, DoorWallDepth), wall);
        Box(room.root.transform, "door wall extension right", new Vector3(inner + span * .5f, RoomHeight * .5f, RoomLength), new Vector3(span, RoomHeight, DoorWallDepth), wall);
    }

    /// <summary>
    /// Start counting the playable sequence from the room the player was just
    /// handed. The handoff room and the empty lead rooms keep their Lobby
    /// dressing. Rooms already prepared ahead are re-dressed only while they
    /// are still sealed behind the handoff room's closed door, so no room ever
    /// changes while it can be seen.
    /// </summary>
    public void BeginPlayableSequence()
    {
        if (!initialized || IsPlayable) return;
        lobbyOnlyTitle = false;
        firstPlayableSequence = currentSequence;
        for (var i = 0; i < MaxRooms; i++)
        {
            var room = pool[i];
            if (room == null || room.connected || room.sequence <= currentSequence) continue;
            var rule = RuleForStreamSequence(room.sequence);
            if (rule == room.rule) continue;
            room.rule = rule;
            if (room.profileVariants != null && room.profileVariants[(int)rule] == null) BuildProfileVariant(room, (int)rule);
            ResetRoomLights(room);
            RefreshRoomMaterials(room);
        }
    }

    /// <summary>
    /// Move the camera after handoff. The analytical bounds keep the stream
    /// editable without requiring physics colliders on every generated mesh.
    /// </summary>
    public Vector3 Move(Vector2 worldXZDelta)
    {
        if (!initialized || streamCamera == null) return streamCamera == null ? Vector3.zero : streamCamera.transform.position;
        if (!hasControl) return streamCamera.transform.position;
        var current = streamCamera.transform.position;
        var candidate = current + new Vector3(worldXZDelta.x, 0f, worldXZDelta.y);
        var room = FindCurrentRoom();
        var half = RoomWidth * .5f - BoundaryMargin;
        candidate.x = Mathf.Clamp(candidate.x, centerX - half, centerX + half);
        var rear = room.startZ + BoundaryMargin;
        if (candidate.z < rear) candidate.z = rear;
        // Tick opens a door whenever the camera is within 4 m of it, and a frame
        // step is at most 0.55 m, so the hinge always animates. Let the player
        // through once the leaves are most of the way open.
        var passable = BodyDoors && frozen && room.sequence == terminalSequence || room.doorOpen || (room.doorOpening && room.doorProgress > .65f);
        if (candidate.z > room.endZ - BoundaryMargin && !passable)
            candidate.z = room.endZ - BoundaryMargin;
        ResolveDoorwayOverlap(room, passable, ref candidate);
        if (BodyDoors && frozen && room.sequence == terminalSequence && bodyPairReady) ResolveBodyPairOverlap(room, ref candidate);
        streamCamera.transform.position = candidate;
        movementScratch[0] = candidate;
        return movementScratch[0];
    }

    public Transform EntryTransform(int poolIndex)
    {
        if (!initialized || poolIndex < 0 || poolIndex >= MaxRooms || pool[poolIndex] == null) return null;
        return pool[poolIndex].entry;
    }

    void MoveTitleCamera(float dt)
    {
        var current = streamCamera.transform.position;
        current.z += TitleSpeed * dt;
        streamCamera.transform.position = current;
    }

    void TickArrival(float dt)
    {
        var source = FindSequence(currentSequence);
        // stream_feedback: from the Run! room's head the door that opens is its tail's (RequestStart picked the room past it).
        if (source != null && source.seamOpen) source = FindSequence(source.sequence + 1) ?? source;
        var target = transitionPoolIndex < 0 ? null : pool[transitionPoolIndex];
        if (source == null || target == null) return;

        if (source.doorProgress < 1f)
        {
            BeginDoorOpening(source);
            source.doorProgress = Mathf.MoveTowards(source.doorProgress, 1f, dt / DoorOpenSeconds);
            ApplyDoorPose(source);
            if (source.doorProgress >= 1f)
            {
                // Stop treating the hinge as an active animation once it has
                // reached its target. Leaving this flag set makes the pool
                // revisit the finished door every frame and can make the
                // final frame look like a small hitch when the next room is
                // connected.
                source.doorOpening = false;
                source.doorOpen = true;
                target.connected = true;
                if (target.rearSeal != null) target.rearSeal.SetActive(false);
                ScheduleRoomLight(target);
            }
            return;
        }

        var currentPosition = streamCamera.transform.position;
        var remaining = pendingTargetZ - currentPosition.z;
        if (remaining > .001f)
        {
            // Accelerate after the start trigger, then ease only inside the
            // final metre and clamp the step. This keeps the handoff quick
            // without ever overshooting the authored anchor.
            var normalized = Mathf.Clamp01(remaining / 1f);
            transitionElapsed += dt;
            var acceleration = Mathf.SmoothStep(0f, 1f, Mathf.Clamp01(transitionElapsed / TransitionAccelerationSeconds));
            var cruiseSpeed = Mathf.Lerp(TitleSpeed, TransitionSpeed, acceleration);
            var speed = Mathf.Lerp(TransitionFinalSpeed, cruiseSpeed, normalized);
            currentPosition.z += Mathf.Min(remaining, speed * dt);
            streamCamera.transform.position = currentPosition;
            return;
        }

        currentPosition.x = PendingAnchorPosition.x;
        currentPosition.z = PendingAnchorPosition.z;
        streamCamera.transform.position = currentPosition;
        hasControl = true;
        isEntering = false;
        currentSequence = target.sequence;
        currentPoolIndex = transitionPoolIndex;
        transitionPoolIndex = -1;
        PendingAnchorPosition = currentPosition;
    }

    void TickNearbyDoors(float dt)
    {
        var cameraZ = streamCamera.transform.position.z;
        for (var i = 0; i < MaxRooms; i++)
        {
            var room = pool[i];
            if (room == null || room.sequence > terminalSequence) continue;
            // stream_feedback: the Run! room's seam is no door: open for good, it never swings, sounds, shuts or dims its room.
            if (room.seamOpen) continue;
            var distance = room.endZ - cameraZ;
            // The terminal door leads into the map: it waits while the game
            // holds it, and once shut for good it never opens again.
            var terminal = room.sequence == terminalSequence;
            var mayOpen = !terminal || (!TerminalDoorHeld && !terminalLocked);
            if (BodyDoors && frozen && terminal) mayOpen = false;
            // In play the player can come back to a door from its far side,
            // where the leaves swing: open it only while they are clear of the swing.
            var inReach = frozen ? distance > -4f && distance < 4f : distance < 4f && distance > -1f;
            if (!room.doorOpen && mayOpen && inReach)
            {
                // An ended stream's door opened from its far side swings back,
                // away from the player; it only turns while fully shut.
                if (frozen && room.doorProgress <= 0f) room.doorSwing = distance < 0f ? -1f : 1f;
                room.doorClosing = false;
                BeginDoorOpening(room);
                // The leaves swing through where the seal behind the terminal door stands.
                if (terminal && terminalSeal != null) terminalSeal.SetActive(false);
            }
            if (room.doorOpening && room.doorProgress < 1f && !(BodyDoors && frozen && terminal))
            {
                room.doorProgress = Mathf.MoveTowards(room.doorProgress, 1f, dt / DoorOpenSeconds);
                ApplyDoorPose(room);
                if (room.doorProgress >= 1f)
                {
                    room.doorOpening = false;
                    room.doorOpen = true;
                    // Nothing of the stream lies past the terminal door.
                    var next = terminal ? null : FindSequence(room.sequence + 1);
                    if (next != null)
                    {
                        next.connected = true;
                        if (next.rearSeal != null) next.rearSeal.SetActive(false);
                        ConnectTitleRoom(next);
                    }
                }
            }
            // Natural swing: past the opening's clock the pair goes on settling on its stops (doorSettle) until both rest.
            if (NaturalDoorSwing && room.doorNatural && room.doorOpen && !room.doorClosing && !room.doorBroken && !(BodyDoors && frozen && terminal)
                && room.doorSettle < StreamSettleSeconds(room.sequence))
            {
                room.doorSettle += dt;
                ApplyDoorPose(room);
            }
            // Doors behind the camera shut so their rooms can be recycled. An
            // ended stream recycles nothing, so in play they stay open; only
            // the terminal door shuts (CloseTerminalDoor).
            if (!frozen && room.doorOpen && !room.doorBroken && distance < -4f && room.sequence < currentSequence)
            {
                room.doorOpen = false;
                room.doorOpening = false;
                room.doorProgress = 0f;
                room.doorSoundPlayed = false;
                if (room.doorAudio != null) room.doorAudio.Stop();
                ApplyDoorPose(room);
                // Title rooms: the room behind the shut door goes dark (never seen again before it recycles, unless Space).
                DimRoom(room);
            }
            if (room.doorClosing && !(BodyDoors && frozen && terminal))
            {
                room.doorProgress = Mathf.MoveTowards(room.doorProgress, 0f, dt / DoorOpenSeconds);
                ApplyDoorPose(room);
                if (room.doorProgress <= 0f) room.doorClosing = false;
            }
        }
    }

    /// <summary>
    /// A door opening cues the room beyond it, but every fixture answers on its
    /// own: each ballast strikes after its own delay, flickers its own count,
    /// rises at its own rate and may keep failing or never light at all. The
    /// odds come from the room profile (Shift fails more, Run is mostly dark
    /// under its exit signs). The pool is fixed, so this stays allocation-free.
    /// </summary>
    void TickRoomLights(float dt)
    {
        // Once the terminal door is shut for good, FrontRooms3DGame fades every stream light out
        // (1.2 s) and then destroys it: from then on no EXIT sign may rewrite its light or its
        // lamps (exit_sign_fix1, critic issue 4). Read once a frame, after TickNearbyDoors.
        var signsLive = !TerminalDoorShut;
        for (var i = 0; i < MaxRooms; i++)
        {
            var room = pool[i];
            if (room == null || room.lampState == null || room.sequence > terminalSequence) continue;
            for (var lamp = 0; lamp < room.lampState.Length; lamp++)
                TickLamp(room, lamp, dt);
            if (room.lampsScheduled && signsLive) TickExitSigns(room, dt);
        }
    }

    /// <summary>The room's own EXIT signs: a static sign returns at once, a loose one plays its drop-outs.</summary>
    static void TickExitSigns(RoomSlot room, float dt)
    {
        var signs = ActiveExitSigns(room);
        if (signs == null) return;
        for (var i = 0; i < signs.Length; i++)
            if (signs[i] != null) signs[i].Tick(dt);
    }

    static FrontRoomsExitSign[] ActiveExitSigns(RoomSlot room)
    {
        var index = (int)room.rule;
        return room.exitSigns != null && index >= 0 && index < room.exitSigns.Length ? room.exitSigns[index] : null;
    }

    void TickLamp(RoomSlot room, int lamp, float dt)
    {
        switch (room.lampState[lamp])
        {
            case LampState.Waiting:
                room.lampDelay[lamp] -= dt;
                if (room.lampDelay[lamp] > 0f) return;
                if (room.lampDead[lamp])
                {
                    room.lampState[lamp] = LampState.Dead;
                    SetFixtureOutput(room, lamp, 0f, false);
                    return;
                }
                room.lampFlickerElapsed[lamp] = 0f;
                room.lampRevealProgress[lamp] = 0f;
                room.lampRiseFrom[lamp] = 0f;
                room.lampState[lamp] = room.lampFlickerCount[lamp] > 0 ? LampState.Striking : LampState.Rising;
                return;
            case LampState.Striking:
            {
                room.lampFlickerElapsed[lamp] += dt;
                var period = room.lampFlickerPeriod[lamp];
                if (room.lampFlickerElapsed[lamp] < room.lampFlickerCount[lamp] * period)
                {
                    var pulse = (room.lampFlickerElapsed[lamp] + room.lampFlickerPhase[lamp]) % period;
                    SetFixtureOutput(room, lamp, pulse < period * room.lampFlickerOnFraction[lamp] ? .92f : .035f, true);
                    return;
                }
                // A struck tube comes up from a dim warm-up glow, not from black.
                room.lampRiseFrom[lamp] = .35f;
                room.lampRevealProgress[lamp] = 0f;
                room.lampState[lamp] = LampState.Rising;
                return;
            }
            case LampState.Rising:
            {
                var progress = Mathf.MoveTowards(room.lampRevealProgress[lamp], 1f, dt / room.lampRevealSeconds[lamp]);
                room.lampRevealProgress[lamp] = progress;
                var eased = progress * progress * (3f - 2f * progress);
                var level = Mathf.Lerp(room.lampRiseFrom[lamp], 1f, eased);
                // A failing ballast never reaches full output.
                if (room.lampUnstable[lamp]) level *= Mathf.Lerp(.72f, .30f, progress);
                SetFixtureOutput(room, lamp, level, true);
                if (progress >= 1f) room.lampState[lamp] = room.lampUnstable[lamp] ? LampState.Unstable : LampState.Steady;
                return;
            }
            case LampState.Unstable:
                TickUnstableLamp(room, lamp, dt);
                return;
        }
    }

    void ScheduleRoomLight(RoomSlot room)
    {
        if (room == null || room.lampState == null) return;
        // Only dark lamps are cued; a lamp that is already on keeps its clock.
        for (var lamp = 0; lamp < room.lampState.Length; lamp++)
            if (room.lampState[lamp] == LampState.Off) room.lampState[lamp] = LampState.Waiting;
        room.lampsScheduled = true;
    }

    void TickUnstableLamp(RoomSlot room, int lamp, float dt)
    {
        room.lampUnstableElapsed[lamp] += dt;
        var t = room.lampUnstableElapsed[lamp] + room.lampNoisePhase[lamp];
        // Two incommensurate waves sway the ballast; Perlin dropouts cut it out
        // for a moment. Each lamp has its own phase, so no two drop together.
        var wave = .5f + .5f * Mathf.Sin(t * 3.7f) * (.68f + .32f * Mathf.Sin(t * 1.13f));
        var dropout = Mathf.PerlinNoise(t * .92f, room.lampNoisePhase[lamp] + lamp * 1.73f) > .77f ? .06f : 1f;
        SetFixtureOutput(room, lamp, (.16f + .30f * Mathf.Clamp01(wave)) * dropout, true);
    }

    void MaintainPool()
    {
        // The camera is allowed to move more than one floating-point frame
        // across a threshold. Looking only at FindCurrentRoom() here can skip
        // the exact endZ sample (for example 5.98 -> 6.10), leaving
        // currentSequence one room behind forever. Once that happens the pool
        // refuses to recycle and the title eventually runs past its last room.
        // Advance through every already-connected room whose boundary has been
        // crossed; the loop is bounded by the fixed pool size and performs no
        // allocation.
        AdvanceCurrentSequence();
        // An ended stream keeps the rooms it has: the map is built round them.
        if (frozen) return;

        var oldest = FindOldestRoom();
        if (oldest == null || oldest.sequence >= currentSequence - 1) return;
        if (streamCamera.transform.position.z - oldest.endZ < RecycleDistance) return;
        // The room that becomes the last one behind the player gets its rear
        // sealed below. Wait until the player can no longer look into it
        // through the door they just used, unless the Relay broke that door.
        var behind = FindSequence(oldest.sequence + 1);
        // stream_feedback: a Run! head's far door is its seam, open for good; the door the player just used is the head's entrance.
        if (behind != null && behind.doorOpen && !behind.doorBroken && !behind.seamOpen) return;
        var newest = FindNewestRoom();
        if (newest == null) return;
        var nextSequence = newest.sequence + 1;
        oldest.sequence = nextSequence;
        oldest.rule = RuleForStreamSequence(nextSequence);
        oldest.lightsDimmed = false;
        // Title rooms: the slot takes the programme's family for its new sequence while it is sealed (two shut doors away).
        AssignTitleFamily(oldest, nextSequence);
        oldest.startZ = newest.endZ;
        oldest.endZ = oldest.startZ + RoomLength;
        oldest.root.transform.position = new Vector3(centerX, 0f, oldest.startZ);
        AlignFixtures(oldest);
        oldest.doorProgress = 0f;
        oldest.doorSwing = 1f;
        oldest.doorOpening = false;
        oldest.doorOpen = false;
        oldest.doorBroken = false;
        oldest.connected = false;
        oldest.doorSoundPlayed = false;
        if (oldest.doorAudio != null) oldest.doorAudio.Stop();
        if (oldest.rearSeal != null) oldest.rearSeal.SetActive(true);
        if (behind != null && behind.rearSeal != null) behind.rearSeal.SetActive(true);
        // stream_feedback: a slot that has just become a Run! tail keeps its seal down behind its head's open seam.
        if (TitleRoomsOn) TailSeal(oldest);
        ResetRoomLights(oldest);
        RefreshRoomMaterials(oldest);
        ApplyDoorPose(oldest);
        HoldDetail(oldest.root);
        recycledCount++;
    }

    void AdvanceCurrentSequence()
    {
        var room = FindSequence(currentSequence);
        if (room == null) return;

        var cameraZ = streamCamera.transform.position.z;
        while (cameraZ >= room.endZ)
        {
            var next = FindSequence(room.sequence + 1);
            if (next == null || !next.connected) break;
            room = next;
            currentSequence = room.sequence;
        }
    }

    void RebaseIfNeeded()
    {
        // The camera belongs to the player once the stream has ended; the
        // rooms must stay put in the map's world.
        if (frozen) return;
        var z = streamCamera.transform.position.z;
        if (Mathf.Abs(z) <= RebaseThreshold) return;
        // Title rooms: only while nothing but a Level 0 room can be seen (a family print may not divide 192 m).
        if (TitleRoomsOn && !TitleRebaseAllowed()) return;
        var shift = Mathf.Floor(z / RebaseThreshold) * RebaseThreshold;
        if (Mathf.Abs(shift) < .01f) return;
        var cameraPosition = streamCamera.transform.position;
        cameraPosition.z -= shift;
        streamCamera.transform.position = cameraPosition;
        for (var i = 0; i < MaxRooms; i++)
        {
            var room = pool[i];
            if (room == null) continue;
            room.startZ -= shift;
            room.endZ -= shift;
            var root = room.root.transform.position;
            root.z -= shift;
            room.root.transform.position = root;
        }
        var anchor = PendingAnchorPosition;
        anchor.z -= shift;
        PendingAnchorPosition = anchor;
        pendingTargetZ -= shift;
        transitionStartZ -= shift;
        TotalRebaseShift += shift;
        rebaseCount++;
        if (TitleRoomsOn) RefreshSeenOnly();
    }

    /// <summary>Start Z of any sequence; rooms are contiguous, so unloaded ones are extrapolated.</summary>
    public float RoomStartZ(int sequence)
    {
        var reference = FindSequence(currentSequence) ?? pool[0];
        return reference.startZ + (sequence - reference.sequence) * RoomLength;
    }

    public int SequenceAtZ(float z)
    {
        var reference = FindSequence(currentSequence) ?? pool[0];
        return reference.sequence + Mathf.FloorToInt((z - reference.startZ) / RoomLength);
    }

    public bool IsLoaded(int sequence) => FindSequence(sequence) != null;

    /// <summary>
    /// Whether the door at the end of a room can be walked through. Doors of
    /// rooms that are no longer loaded are behind the player and therefore shut.
    /// </summary>
    public bool IsDoorPassable(int sequence)
    {
        var room = FindSequence(sequence);
        if (room == null) return false;
        return room.doorBroken || room.doorOpen || (room.doorOpening && room.doorProgress > .65f);
    }

    /// <summary>
    /// Force a door open from the hunter's side. Returns false when the room is
    /// not loaded, so the caller can remember the breach itself.
    /// </summary>
    public bool BreakDoor(int sequence)
    {
        var room = FindSequence(sequence);
        if (room == null) return false;
        if (room.seamOpen) return true;   // stream_feedback: the Run! room's seam has no door to break
        // stream_feedback: a broken start door is no locked door any more (its leaves hang open).
        FrontRoomsLockedDoor.Detach(room.leftLeaf);
        FrontRoomsLockedDoor.Detach(room.rightLeaf);
        room.doorBroken = true;
        room.doorOpening = false;
        room.doorOpen = true;
        room.doorProgress = 1f;
        room.doorSoundPlayed = true;
        ApplyDoorPose(room);
        var next = FindSequence(sequence + 1);
        if (next != null)
        {
            next.connected = true;
            if (next.rearSeal != null) next.rearSeal.SetActive(false);
            ScheduleRoomLight(next);
            ShowPortal(next);
        }
        return true;
    }

    RoomSlot FindCurrentRoom()
    {
        var z = streamCamera.transform.position.z;
        for (var i = 0; i < MaxRooms; i++)
        {
            var room = pool[i];
            if (room != null && z >= room.startZ && z <= room.endZ) return room;
        }
        return FindSequence(currentSequence) ?? pool[currentPoolIndex];
    }

    RoomSlot FindSequence(int sequence)
    {
        for (var i = 0; i < MaxRooms; i++)
            if (pool[i] != null && pool[i].sequence == sequence) return pool[i];
        return null;
    }

    int PoolIndex(RoomSlot target)
    {
        for (var i = 0; i < MaxRooms; i++) if (pool[i] == target) return i;
        return -1;
    }

    RoomSlot FindOldestRoom()
    {
        RoomSlot oldest = null;
        for (var i = 0; i < MaxRooms; i++) if (pool[i] != null && (oldest == null || pool[i].sequence < oldest.sequence)) oldest = pool[i];
        return oldest;
    }

    RoomSlot FindNewestRoom()
    {
        RoomSlot newest = null;
        for (var i = 0; i < MaxRooms; i++) if (pool[i] != null && (newest == null || pool[i].sequence > newest.sequence)) newest = pool[i];
        return newest;
    }

    void BuildRoom(RoomSlot room, int index)
    {
        if (roomTemplate != null)
        {
            var copy = Instantiate(roomTemplate, room.root.transform);
            copy.name = "Editable room template";
            copy.transform.localPosition = Vector3.zero;
            room.entry = copy.transform.Find("Entry") ?? CreateEntry(room.root.transform);
        }
        else
        {
            var roomWall = ProfileMaterial(profileWallMaterials, room.rule, wallMaterial);
            var roomFloor = ProfileMaterial(profileFloorMaterials, room.rule, floorMaterial);
            var roomCeiling = ProfileMaterial(profileCeilingMaterials, room.rule, ceilingMaterial);
            Box(room.root.transform, "carpet floor", new Vector3(0f, -.12f, RoomLength * .5f), new Vector3(RoomWidth, .24f, RoomLength + .04f), roomFloor);
            Box(room.root.transform, "ceiling", new Vector3(0f, RoomHeight + .1f, RoomLength * .5f), new Vector3(RoomWidth, .2f, RoomLength + .04f), roomCeiling);
            Box(room.root.transform, "left wallpaper wall", new Vector3(-RoomWidth * .5f, RoomHeight * .5f, RoomLength * .5f), new Vector3(WallThickness, RoomHeight, RoomLength), roomWall);
            Box(room.root.transform, "right wallpaper wall", new Vector3(RoomWidth * .5f, RoomHeight * .5f, RoomLength * .5f), new Vector3(WallThickness, RoomHeight, RoomLength), roomWall);
            Box(room.root.transform, "left baseboard", new Vector3(-RoomWidth * .5f + .15f, .18f, RoomLength * .5f), new Vector3(.08f, .16f, RoomLength), trimMaterial ?? roomWall);
            Box(room.root.transform, "right baseboard", new Vector3(RoomWidth * .5f - .15f, .18f, RoomLength * .5f), new Vector3(.08f, .16f, RoomLength), trimMaterial ?? roomWall);
            // The printed texture carries the paper drops and the ceiling grid
            // (FrontRooms/Surface projects both in world metres), so no seam or
            // T-bar geometry is modelled: long raised strips read as wireframe
            // in a first-person corridor.
            // 2'x4' troffers, one grid cell each, grouped per lamp so a fixture,
            // its light and (in a dusty room) its dust shaft move together when
            // AlignFixtures snaps them to the world grid. The troffer is the visual kit's L03 (Red
            // 2026-10-31, FrontRoomsTrofferKit): its lens keeps the diffuser's
            // name (CacheRoomLightVisuals reads it), its housing and the soil
            // stain hang from the ceiling plane; no colliders (the ceiling box
            // keeps its own). Without the kit's assets: the painted-steel pan
            // with the lens inset, as before.
            // Q2 (A111, Red 2026-12-19; FrontRoomsLampKit.SquarePairOffset): with SquareLamps each lamp hangs a pair of L11 on its
            // column (the second lens "fluorescent diffuser N b"), centred SquareFromTroffer from where its L03 hung (AlignFixtures),
            // one tile between them, under the same light.
            room.squareLamps = FrontRoomsLampKit.SquareLamps;
            room.fixtures = new Transform[FixtureCount];
            for (var fixtureIndex = 0; fixtureIndex < FixtureCount; fixtureIndex++)
            {
                var fixture = new GameObject("fluorescent fixture " + fixtureIndex).transform;
                fixture.SetParent(room.root.transform, false);
                room.fixtures[fixtureIndex] = fixture;
                MeshRenderer built = null, second = null;
                if (room.squareLamps)
                {
                    built = FrontRoomsLampKit.BuildSquarePair(fixture, new Vector3(0f, RoomHeight, 0f), "fluorescent diffuser " + fixtureIndex,
                        "fluorescent diffuser " + fixtureIndex + SecondDiffuserSuffix, out second);
                    if (built == null || second == null)
                    {
                        // no whole pair (part of L11's kit missing: the kit keeps its failure, so it is the room's first lamp): the
                        // room hangs L03 as before Q2, unshifted (AlignFixtures runs after this loop)
                        if (built != null) DestroyLens(built);
                        if (second != null) DestroyLens(second);
                        built = null;
                        room.squareLamps = false;
                    }
                }
                if (!room.squareLamps) built = FrontRoomsTrofferKit.Build(fixture, new Vector3(0f, RoomHeight, 0f), Quaternion.identity, "fluorescent diffuser " + fixtureIndex);
                if (built == null)
                {
                    Box(fixture, "fluorescent recessed pan " + fixtureIndex, new Vector3(0f, RoomHeight - .015f, 0f), new Vector3(TrofferWidth - .012f, .03f, TrofferLength - .012f), FrontRoomsSurfaces.PaintedMetal);
                    Box(fixture, "fluorescent diffuser " + fixtureIndex, new Vector3(0f, RoomHeight - .033f, 0f), new Vector3(TrofferWidth - .06f, .006f, TrofferLength - .06f), fixtureMaterial ?? roomCeiling);
                }
                var lightObject = new GameObject("fluorescent light " + fixtureIndex);
                lightObject.transform.SetParent(fixture, false);
                // A troffer only throws light downward: a wide spot at the lens
                // leaves the surrounding tiles to the floor bounce (ambient), so
                // the lit lens reads against the ceiling instead of blowing it out.
                lightObject.transform.localPosition = new Vector3(0f, RoomHeight - .05f, 0f);
                lightObject.transform.localRotation = Quaternion.Euler(90f, 0f, 0f);
                var light = lightObject.AddComponent<Light>();
                // 技术美术调研 row 16, option D (Red 2026-11-04 14:14, "按推荐"): URP's per-light data with the soft-shadow
                // filter set to Low explicitly, as FrontRoomsMapWorld.ShippedShadowFilter does for the map's lamps, so the
                // Editor, clones and players filter this lamp alike (bias values stay on pipeline settings).
                UnityEngine.Rendering.Universal.LightExtensions.GetUniversalAdditionalLightData(light).softShadowQuality = UnityEngine.Rendering.Universal.SoftShadowQuality.Low;
                light.type = LightType.Spot;
                light.spotAngle = 162f;
                light.innerSpotAngle = room.squareLamps ? FrontRooms.Map.ModuleUnits.SquareLightInner : 96f;   // a pair is lit from its two lenses (FrontRoomsPairLight.hlsl)
                light.range = ProfileLightRange(room.rule);
                light.intensity = ProfileLightIntensity(room.rule);
                light.color = ProfileLightColor(room.rule);
                // The centre column casts soft shadows: contact darkness under
                // furniture, behind door leaves and in the corners. The side
                // columns only fill, which keeps the shadow atlas at 4 maps a room.
                light.shadows = fixtureIndex < FixtureZ.Length ? LightShadows.Soft : LightShadows.None;
                // Full strength: at .92 a wall let 8 % of the lamp through (Lighting's V2 / W4, research/light_design/20_light_leaks.md 4.3).
                light.shadowStrength = 1f;
                light.shadowNearPlane = .1f;
                light.bounceIntensity = diffuseCoefficient;
            }
            AlignFixtures(room);
            room.entry = CreateEntry(room.root.transform);
        }

        CacheRoomLights(room);
        CacheRoomLightVisuals(room);
        if (TitleRoomsOn) CaptureOwnLamps(room);
        ResetRoomLights(room);

        room.rearSeal = Box(room.root.transform, "opaque rear boundary seal", new Vector3(0f, RoomHeight * .5f, RearSealOffset), new Vector3(RoomWidth, RoomHeight, .18f), ProfileMaterial(profileWallMaterials, room.rule, wallMaterial));
        room.rearSeal.SetActive(index == 0);
        BuildDoor(room);
        BuildProfileProps(room);
        ConfigureExitSigns(room);
        RefreshRoomMaterials(room);
    }

    Transform CreateEntry(Transform parent)
    {
        var entry = new GameObject("Entry / 2m inside").transform;
        entry.SetParent(parent, false);
        entry.localPosition = new Vector3(0f, 0f, 2f);
        return entry;
    }

    /// <summary>
    /// Put each troffer in the centre of a world grid cell, just right of the
    /// room's centreline. The ceiling texture is projected in world space, so
    /// this is what makes the fixtures sit inside the printed T-bar grid.
    /// </summary>
    void AlignFixtures(RoomSlot room)
    {
        if (room?.fixtures == null || room.root == null) return;
        var origin = room.root.transform.position;
        var cellX = (Mathf.Floor((origin.x + GridX * .5f) / GridX) + .5f) * GridX;
        // Q2: the pair's centre a tile's centre, SquareFromTroffer from the L03's (its lenses on the tiles either side of the next)
        var shift = room.squareLamps ? FrontRoomsLampKit.SquareFromTroffer : 0f;
        for (var i = 0; i < room.fixtures.Length; i++)
        {
            if (room.fixtures[i] == null) continue;
            var column = FixtureColumns[i / FixtureZ.Length];
            var cellZ = (Mathf.Floor((origin.z + FixtureZ[i % FixtureZ.Length]) / GridZ) + .5f) * GridZ;
            room.fixtures[i].localPosition = new Vector3(cellX + column * GridX - origin.x, 0f, cellZ + shift - origin.z);
        }
    }

    void BuildDoor(RoomSlot room)
    {
        EnsurePropMaterials();
        var hardware = doorHardwareMaterial;
        // The threshold is cut into the end wall. Filling the two side spans
        // keeps the door connected to the room instead of reading as a free
        // standing prop in the distance.
        var sideWallWidth = (RoomWidth - DoorWidth) * .5f;
        var sideWallOffset = DoorWidth * .5f + sideWallWidth * .5f;
        var roomWall = ProfileMaterial(profileWallMaterials, room.rule, wallMaterial);
        // Keep the threshold return nearly flush with the paper plane. A deep
        // return exposes its unlit inner side when the door opens, which reads
        // as looking into a hollow model instead of a normal doorway.
        var leftReturn = Box(room.root.transform, "door wall return left", new Vector3(-sideWallOffset, RoomHeight * .5f, RoomLength), new Vector3(sideWallWidth, RoomHeight, DoorWallDepth), roomWall);
        var rightReturn = Box(room.root.transform, "door wall return right", new Vector3(sideWallOffset, RoomHeight * .5f, RoomLength), new Vector3(sideWallWidth, RoomHeight, DoorWallDepth), roomWall);
        var header = Box(room.root.transform, "door wall above", new Vector3(0f, RoomHeight - DoorHeaderHeight * .5f, RoomLength), new Vector3(DoorWidth, DoorHeaderHeight, DoorWallDepth), roomWall);
        // The returns and the header keep their colliders (the doorway's
        // physical edges; the returns are doorwayColliders 0 and 1) and their
        // shadows, but draw nothing: the frame's lining covers their ends and
        // the paper reveals their faces, and a drawn end would share the
        // lining's plane.
        foreach (var part in new[] { leftReturn, rightReturn, header })
            part.GetComponent<MeshRenderer>().shadowCastingMode = UnityEngine.Rendering.ShadowCastingMode.ShadowsOnly;
        // The return's inner X-facing sides are almost unlit at the threshold
        // and can read as a black hollow shell from a close camera angle.
        // Add a deliberately front-facing paper plane one millimetre forward
        // of the return. It preserves the wallpaper; the reveals start at the
        // back of the jamb lining and above the head lining, so the frame
        // shares no plane with them.
        var revealZ = RoomLength - DoorWallDepth * .5f - .002f;
        var outsideRevealZ = RoomLength + DoorWallDepth * .5f + .002f;
        var lined = DoorWidth * .5f + DoorLiningThickness;
        var sideRevealWidth = RoomWidth * .5f - lined;
        var sideRevealX = lined + sideRevealWidth * .5f;
        var headRevealBottom = DoorHeadBottom + DoorLiningThickness;
        var leftRevealSize = new Vector2(sideRevealWidth, RoomHeight);
        var rightRevealSize = leftRevealSize;
        var headerRevealSize = new Vector2(lined * 2f, RoomHeight - headRevealBottom);
        var headerRevealY = (headRevealBottom + RoomHeight) * .5f;
        InteriorReveal(room.root.transform, "door reveal left", new Vector3(-sideRevealX, RoomHeight * .5f, revealZ), leftRevealSize, roomWall, true);
        InteriorReveal(room.root.transform, "door reveal right", new Vector3(sideRevealX, RoomHeight * .5f, revealZ), rightRevealSize, roomWall, true);
        InteriorReveal(room.root.transform, "door reveal header", new Vector3(0f, headerRevealY, revealZ), headerRevealSize, roomWall, true);
        // The stream can be viewed from either side after a handoff or a
        // Relay door break. A matching outward-facing cap prevents the far
        // side from becoming an apparent X-ray when the player looks back.
        InteriorReveal(room.root.transform, "door reveal left / far side", new Vector3(-sideRevealX, RoomHeight * .5f, outsideRevealZ), leftRevealSize, roomWall, false);
        InteriorReveal(room.root.transform, "door reveal right / far side", new Vector3(sideRevealX, RoomHeight * .5f, outsideRevealZ), rightRevealSize, roomWall, false);
        InteriorReveal(room.root.transform, "door reveal header / far side", new Vector3(0f, headerRevealY, outsideRevealZ), headerRevealSize, roomWall, false);
        // The frame (linings, casing, saddle, brush strips, the hinges' jamb
        // halves) and the two leaves, from the shared kit in the door's own
        // space (its centre plane on the end wall's centre line). Render-only
        // but the leaves and their pulls and kick plates, which keep their
        // colliders (the leaves are doorwayColliders 2 and 3). The casing and
        // linings draw the walnut door frame stock turned onto U (Door_FrameU:
        // the kit's U runs along the casing; door wood, Red 2026-10-30).
        var walnut = FrontRoomsSurfaces.TryGet("Door_FrameU") ?? FrontRoomsSurfaces.TryGet("Prop_WoodWalnut") ?? trimMaterial ?? roomWall;
        var kit = new FrontRoomsDoubleDoorKit.Materials
        {
            walnut = walnut,
            oak = FrontRoomsSurfaces.TryGet("Prop_WoodOak") ?? walnut,
            brush = FrontRoomsSurfaces.TryGet("Prop_PlasticBlack") ?? officeDarkMaterial,
            hardware = hardware,
            leaf = doorMaterial ?? wallMaterial
        };
        var frame = new GameObject("double door frame").transform;
        frame.SetParent(room.root.transform, false);
        frame.localPosition = new Vector3(0f, 0f, RoomLength);
        // Zone doors: the same frame and leaves, built in the same order (BuildFrame, then the left and the right leaf), gathered
        // into the kit's pair so a title family can dress it (TitleRooms.DressSlotDoor); today's look until then.
        room.door = FrontRoomsDoubleDoorKit.BuildPair(room.root.transform, frame, kit, FrontRoomsDoubleDoorKit.Faces.Both, true);
        room.doorZone = FrontRoomsDoubleDoorKit.Zone.Level0;
        room.doorFamilySide = 0;
        room.doorFrame = frame;
        room.leftDoor = room.door.Pivot(-1);
        room.leftLeaf = room.door.Carrier(-1);
        room.leftHingeBody = room.door.HingeBody(-1);
        room.rightDoor = room.door.Pivot(1);
        room.rightLeaf = room.door.Carrier(1);
        room.rightHingeBody = room.door.HingeBody(1);
        GameObject left = room.door.Slab(-1), right = room.door.Slab(1);
        // Door vision (T-L1): the title pair's lites stay DARK until the room behind is connected or the door starts to open.
        var liteRoom = room;
        System.Func<bool> liteReady = () => LiteReady(liteRoom);
        foreach (var lite in room.leftLeaf.GetComponentsInChildren<FrontRoomsDoorLite>(true)) lite.Ready = liteReady;
        foreach (var lite in room.rightLeaf.GetComponentsInChildren<FrontRoomsDoorLite>(true)) lite.Ready = liteReady;
        room.hingeSide = 0;
        SetHingeSide(room, 1);
        room.doorwayColliders = new[]
        {
            leftReturn.GetComponent<BoxCollider>(),
            rightReturn.GetComponent<BoxCollider>(),
            left.GetComponent<BoxCollider>(),
            right.GetComponent<BoxCollider>()
        };
        var audioObject = new GameObject("door creak / spatial");
        audioObject.transform.SetParent(room.root.transform, false);
        audioObject.transform.localPosition = new Vector3(0f, RoomHeight * .42f, RoomLength);
        var audio = audioObject.AddComponent<AudioSource>();
        audio.clip = doorCreakClip;
        audio.playOnAwake = false;
        audio.loop = false;
        audio.spatialBlend = 1f;
        audio.minDistance = 2.5f;
        audio.maxDistance = 20f;
        audio.rolloffMode = AudioRolloffMode.Logarithmic;
        audio.dopplerLevel = .08f;
        audio.priority = 72;
        room.doorAudio = audio;
        room.doorProgress = 0f; room.doorOpening = false; room.doorOpen = false; room.doorSoundPlayed = false;
        ApplyDoorPose(room);
        // Zone doors: every look this programme's families need, built once under the same pivots and switched off (TitleRooms;
        // nothing with Today, the Today programme or WebGL), so a recycle only switches parts.
        PrepareDoorZones(room);
    }

    // The leaves turn on the knuckle axis of the face they swing toward:
    // side +1 the +Z barrels (into the next room), -1 the -Z barrels (back,
    // an ended stream's door opened from its far side). Only changes while
    // the door is shut (doorSwing only turns then), so nothing visibly moves.
    static void SetHingeSide(RoomSlot room, int side)
    {
        if (room.hingeSide == side || room.leftLeaf == null || room.rightLeaf == null || room.doorFrame == null) return;
        FrontRoomsDoubleDoorKit.PlaceLeaf(room.doorFrame, room.leftDoor, room.leftLeaf, room.leftHingeBody, -1, side);
        FrontRoomsDoubleDoorKit.PlaceLeaf(room.doorFrame, room.rightDoor, room.rightLeaf, room.rightHingeBody, 1, side);
        room.hingeSide = side;
    }

    // ------------------------------------------------------------------ zone doors (research/double_doors/20_design.md A3.5, A8)
    // D-3 (Red 2026-11-05 21:15:15 "按默认做"): station D is the start door seen from the station, so the stream's terminal pair
    // takes the station's face on its +Z side when the run starts: at MapRunStarted the stream has ended (EndStreamAt) and the
    // door is shut and held (StartRunInPlace), its +Z face on the map side, unseen. Only with the map's station (floor 1's start
    // group carved); FrontRoomsStationDress gives the static entrance the same face. FrontRooms3DGame.cs is not touched: its
    // static event is listened to, as FrontRoomsStationDress does.
    // space_frame (12-05): the face's casing and guards are spawned on the held title, when the slot is planned with a station
    // (MapPrebuilt), switched off under this stream's own holder ("station face parts (held for the run)", a child of the stream's
    // transform, outside every room root, so no room pass meets them), and at MapRunStarted handed to SetStationFace for the
    // terminal pair only, which reparents them in place of spawning; the set is then released (whatever was not taken goes).
    // Without a set (no slot: a retry, WebGL, title loading off; a second run in one scene) the face spawns its parts as before.
    static FrontRoomsRoomStream stationFaceStream;
    FrontRoomsDoubleDoorKit.HeldStationParts heldStationFace;

    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.SubsystemRegistration)]
    static void HookStationFace()
    {
        stationFaceStream = null;
        FrontRooms3DGame.MapRunStarted -= OnMapRunStartedStationFace;
        FrontRooms3DGame.MapRunStarted += OnMapRunStartedStationFace;
    }

    // As the station dressers hook it (after SubsystemRegistration). MapPrebuiltDiscarded is not listened to: the set is the
    // stream's, not the slot's, and the run's map still decides at MapRunStarted whether it is taken.
    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.AfterAssembliesLoaded)]
    static void HookStationFacePrebuilt()
    {
#if !((UNITY_WEBGL && !UNITY_EDITOR) || FRONTROOMS_WEBGL_PREVIEW)
        FrontRooms3DGame.MapPrebuilt -= OnMapPrebuiltStationFace;
        FrontRooms3DGame.MapPrebuilt += OnMapPrebuiltStationFace;
#endif
    }

    static void OnMapPrebuiltStationFace(FrontRoomsMapWorld slot)
    {
        var stream = stationFaceStream;
        if (stream == null || !stream.initialized || stream.frozen || !stream.isActiveAndEnabled || slot == null || !slot.HasStation
            || FrontRoomsDoubleDoorKit.Today) return;
        if (stream.heldStationFace != null && stream.heldStationFace.Intact) return;
        FrontRoomsDoubleDoorKit.Release(stream.heldStationFace);
        stream.heldStationFace = FrontRoomsDoubleDoorKit.HoldStationParts(stream.transform);
    }

    static void OnMapRunStartedStationFace(FrontRoomsMapWorld map, FrontRoomsMapHunter relay)
    {
        var stream = stationFaceStream;
        var held = stream != null ? stream.heldStationFace : null;
        if (stream != null) stream.heldStationFace = null;
        try
        {
            if (stream == null || !stream.frozen || map == null || !map.HasStation) return;
            // station_walls (Red 2026-12-09): the station side of the terminal door in the station's wall skin, whatever the door's look.
            stream.FaceTerminalToStation(map);
            if (FrontRoomsDoubleDoorKit.Today) return;
            var terminal = stream.FindSequence(stream.terminalSequence);
            if (terminal?.door == null) return;
            FrontRoomsDoubleDoorKit.SetStationFace(terminal.door, true, held);
            // No pop-in (STREAM-LOD): the face's kits are new in a room in sight; they keep their detail until the start door shuts.
            stream.HoldDetail(terminal.root);
        }
        finally
        {
            FrontRoomsDoubleDoorKit.Release(held);
        }
    }

    // ------------------------------------------------------------------ station_walls (game visual, Red 2026-12-09)
    // Red 2026-12-09, on the guard desk render: floor 1's station is the security wall finish all round, not half Level 0 paper.
    // Two parts of this stream stood on the station's side of the start door (D) in Level 0 paper:
    // - the terminal seal (the next room's "opaque rear boundary seal", kept standing behind the shut terminal door by EndStreamAt):
    //   RoomWidth x RoomHeight x 0.18 at RearSealOffset, i.e. 0.15-0.33 m INSIDE the station over station x 1.75-13.25 (through
    //   the east wall), in front of the south liner, the plate and the south trim, until the door first moves (TickNearbyDoors,
    //   TickBodyDoors). Whoever stood in the room before the door had moved (a teleport, a render harness) saw a Level 0 wall
    //   there. It is drawn toward the stream only now: its -Z face, the face the shut door's slits look onto from the stream room,
    //   stays as it was (the room's paper); its collider is the same box, and it still goes at the door's first move;
    // - the door's far-side reveals: the header's (over D between the liner's two panels, y 2.68-2.90, under the station's
    //   ceiling) showed; the jambs' lie 2 mm behind the liner. They take the station's wall skin, the liner's own material.
    // Only with floor 1's start group (the map's station on the door's far side); the stream rooms' own side is unchanged.
    void FaceTerminalToStation(FrontRoomsMapWorld map)
    {
        if (map == null || !map.HasStation || map.StationLayout.floorStation) return;
        if (terminalSeal != null) SealTowardStream(terminalSeal);
        var terminal = FindSequence(terminalSequence);
        var skin = StationWallSkin(map);
        if (terminal != null && skin != null) SetFarSideReveals(terminal, skin);
    }

    // The station's wall skin as the map passed it to the set (its south liner's panels), else the Surface the map reads.
    static Material StationWallSkin(FrontRoomsMapWorld map)
    {
        var liner = map.Station != null ? map.Station.Liner : null;
        if (liner != null)
            foreach (Transform panel in liner.transform)
            {
                if (!panel.name.StartsWith("South liner", StringComparison.Ordinal)) continue;
                var r = panel.GetComponent<Renderer>();
                if (r != null && r.sharedMaterial != null) return r.sharedMaterial;
            }
        return FrontRoomsSurfaces.TryGet(FrontRoomsMapWorld.StationWallSurface);
    }

    // The seal's mesh is the shared planar box (FrontRoomsFilmMesh.GetPlanarBox): its stream face is made once and kept, as that cache is.
    static Mesh sealStreamFace, sealStreamFaceSource;

    static void SealTowardStream(GameObject seal)
    {
        var filter = seal.GetComponent<MeshFilter>();
        var source = filter != null ? filter.sharedMesh : null;
        if (source == null || (sealStreamFace != null && source == sealStreamFace)) return;
        if (sealStreamFace == null || sealStreamFaceSource != source)
        {
            var face = StreamFaceOf(source);
            if (face == null) return;
            sealStreamFace = face;
            sealStreamFaceSource = source;
        }
        filter.sharedMesh = sealStreamFace;
    }

    // The triangles of a mesh that face -Z (toward the terminal room, the stream side), with their normals, UVs and tangents.
    static Mesh StreamFaceOf(Mesh source)
    {
        if (!source.isReadable) return null;
        var vertices = source.vertices;
        var normals = source.normals;
        var uvs = source.uv;
        var tangents = source.tangents;
        var triangles = source.triangles;
        var remap = new System.Collections.Generic.Dictionary<int, int>();
        var v = new System.Collections.Generic.List<Vector3>();
        var n = new System.Collections.Generic.List<Vector3>();
        var uv = new System.Collections.Generic.List<Vector2>();
        var t = new System.Collections.Generic.List<Vector4>();
        var kept = new System.Collections.Generic.List<int>();
        for (var i = 0; i + 2 < triangles.Length; i += 3)
        {
            Vector3 a = vertices[triangles[i]], b = vertices[triangles[i + 1]], c = vertices[triangles[i + 2]];
            // Unity's front face winds clockwise: Cross(b - a, c - a) is its outward normal.
            if (Vector3.Cross(b - a, c - a).z > -1e-6f) continue;
            for (var k = 0; k < 3; k++)
            {
                var src = triangles[i + k];
                if (!remap.TryGetValue(src, out var to))
                {
                    to = v.Count;
                    remap[src] = to;
                    v.Add(vertices[src]);
                    if (normals.Length == vertices.Length) n.Add(normals[src]);
                    if (uvs.Length == vertices.Length) uv.Add(uvs[src]);
                    if (tangents.Length == vertices.Length) t.Add(tangents[src]);
                }
                kept.Add(to);
            }
        }
        if (kept.Count == 0) return null;
        var mesh = new Mesh { name = source.name + " (stream face)", hideFlags = HideFlags.DontSave };
        mesh.SetVertices(v);
        if (n.Count == v.Count) mesh.SetNormals(n);
        if (uv.Count == v.Count) mesh.SetUVs(0, uv);
        if (t.Count == v.Count) mesh.SetTangents(t);
        mesh.SetTriangles(kept, 0);
        mesh.RecalculateBounds();
        return mesh;
    }

    /// <summary>The look of the stream door whose pivot this is ("double door left / right hinge"), Level0 for any other
    /// transform: the hook for 声音设计's option (b) in W/zone_doors/contracts/sound.md (inert: nothing calls it until Red picks
    /// it; FrontRoomsDoubleDoorKit.SoundOf gives the leaf's material class).</summary>
    public FrontRoomsDoubleDoorKit.Zone DoorZoneOfHinge(Transform hinge)
    {
        if (hinge == null) return FrontRoomsDoubleDoorKit.Zone.Level0;
        for (var i = 0; i < MaxRooms; i++)
        {
            var room = pool[i];
            if (room != null && (room.leftDoor == hinge || room.rightDoor == hinge)) return room.doorZone;
        }
        return FrontRoomsDoubleDoorKit.Zone.Level0;
    }

    void ResolveDoorwayOverlap(RoomSlot room, bool doorPassable, ref Vector3 candidate)
    {
        if (room == null || room.doorwayColliders == null) return;
        const float playerRadius = .18f;
        var leafOpen = room.leftDoor != null
            && Quaternion.Angle(room.leftDoor.localRotation, Quaternion.identity) > 1f;
        // Only swung leaves need a transform sync; the return colliders are
        // static and their cached bounds remain valid between door motions.
        if (leafOpen) Physics.SyncTransforms();
        for (var i = 0; i < room.doorwayColliders.Length; i++)
        {
            // A closed leaf is already handled by the threshold clamp above.
            // Applying its AABB while closed would overlap the two leaves at
            // the centre seam and incorrectly block a straight-on approach.
            if (i >= 2 && (BodyDoors && frozen && room.sequence == terminalSequence || !doorPassable || !leafOpen)) continue;
            var collider = room.doorwayColliders[i];
            if (collider == null || !collider.enabled || !collider.gameObject.activeInHierarchy) continue;
            var bounds = collider.bounds;
            var minX = bounds.min.x - playerRadius;
            var maxX = bounds.max.x + playerRadius;
            var minZ = bounds.min.z - playerRadius;
            var maxZ = bounds.max.z + playerRadius;
            if (candidate.x <= minX || candidate.x >= maxX || candidate.z <= minZ || candidate.z >= maxZ) continue;

            // Resolve along the shallowest penetration. This keeps the
            // doorway aperture usable while stopping the camera from entering
            // a leaf or a return and revealing its interior faces.
            var pushLeft = candidate.x - minX;
            var pushRight = maxX - candidate.x;
            var pushBack = candidate.z - minZ;
            var pushForward = maxZ - candidate.z;
            var smallest = Mathf.Min(Mathf.Min(pushLeft, pushRight), Mathf.Min(pushBack, pushForward));
            if (smallest == pushLeft) candidate.x = minX;
            else if (smallest == pushRight) candidate.x = maxX;
            else if (smallest == pushBack) candidate.z = minZ;
            else candidate.z = maxZ;
        }
    }

    static Material ProfileMaterial(Material[] materials, RoomRule rule, Material fallback)
    {
        var index = (int)rule;
        return materials != null && index >= 0 && index < materials.Length && materials[index] != null ? materials[index] : fallback;
    }

    // Tube colour per profile. The yellow of Level 0 comes from the paper and
    // the camera's white balance (post stack), not from the lamps, so the
    // tubes stay near cool-white; Shift's ballasts drift green, the Office is
    // a cooler 90s cool-white, Run's few working tubes are dim and neutral.
    static Color ProfileLightColor(RoomRule rule)
    {
        switch (rule)
        {
            case RoomRule.Shift: return new Color(.86f, .93f, .78f);
            case RoomRule.Office: return new Color(.93f, .96f, 1f);
            case RoomRule.Run: return new Color(.88f, .92f, .94f);
            case RoomRule.Exit: return new Color(.62f, .92f, .90f);
            default: return new Color(1f, .96f, .88f);
        }
    }

    // URP point lights fall off with the inverse square of distance, so these
    // are physical-ish lamp outputs, not the built-in renderer's 0..1 values.
    static float ProfileLightIntensity(RoomRule rule)
    {
        switch (rule)
        {
            case RoomRule.Shift: return 4.2f;
            case RoomRule.Office: return 6.0f;
            case RoomRule.Run: return .6f;
            case RoomRule.Exit: return 4.4f;
            default: return 5.2f;
        }
    }

    static float ProfileLightRange(RoomRule rule) => rule == RoomRule.Run ? 6.5f : 10f;

    // Per-lamp odds that a ballast is dead (never lights) or failing (sways
    // and drops out forever). Level ! is mostly dark under its exit signs.
    static void LampOdds(RoomRule rule, out float dead, out float unstable)
    {
        switch (rule)
        {
            case RoomRule.Shift: dead = .10f; unstable = .32f; break;
            case RoomRule.Office: dead = .03f; unstable = .06f; break;
            case RoomRule.Run: dead = .70f; unstable = .45f; break;
            case RoomRule.Exit: dead = 0f; unstable = .05f; break;
            default: dead = .02f; unstable = .10f; break;
        }
    }

    void EnsurePropMaterials()
    {
        if (officeMetalMaterial != null) return;
        officeMetalMaterial = FrontRoomsSurfaces.Lit("Office / putty steel", new Color(.56f, .54f, .50f), .45f, .55f);
        officeDarkMaterial = FrontRoomsSurfaces.BlackedGlass;
        runChromeMaterial = FrontRoomsSurfaces.Lit("Run / chrome", new Color(.70f, .70f, .68f), .78f, .9f);
        runVinylMaterial = FrontRoomsSurfaces.Lit("Run / teal vinyl seat", new Color(.20f, .36f, .35f), .42f);
        runBedMaterial = FrontRoomsSurfaces.Lit("Run / mattress", new Color(.72f, .80f, .77f), .25f);
        runRailMaterial = FrontRoomsSurfaces.Lit("Run / vinyl handrail", new Color(.72f, .68f, .58f), .48f);
        doorHardwareMaterial = FrontRoomsSurfaces.Lit("Door / brushed steel", new Color(.64f, .63f, .60f), .62f, .9f);
    }

    // Wall faces of a stream room for the outlet planner, in room space (props root): the side walls'
    // inner faces (x = +-5.62, four 3 m faces each) and the far end wall's two spans beside the
    // double door (x +-1.2 ... +-5.62, on the reveal plane), all with the baseboard top at 0.26 m.
    static readonly System.Collections.Generic.List<FrontRoomsWallFixtures.WallFace>[] streamFaces = new System.Collections.Generic.List<FrontRoomsWallFixtures.WallFace>[5];

    /// <summary>The outlet planner's faces for one stream room variant (shared, read-only; tools and tests read them too).</summary>
    public static System.Collections.Generic.List<FrontRoomsWallFixtures.WallFace> StreamFaces(RoomRule rule)
    {
        var index = (int)rule;
        if (streamFaces[index] != null) return streamFaces[index];
        var faces = new System.Collections.Generic.List<FrontRoomsWallFixtures.WallFace>(10);
        var theme = rule == RoomRule.Office ? FrontRooms.Map.ZoneTheme.Office : FrontRooms.Map.ZoneTheme.Level0;
        var inner = RoomWidth * .5f - WallThickness * .5f;            // 5.62
        const float faceLength = 3f;
        var perSide = Mathf.RoundToInt(RoomLength / faceLength);     // 4
        for (var side = 0; side < 2; side++)
        for (var k = 0; k < perSide; k++)
            faces.Add(new FrontRoomsWallFixtures.WallFace
            {
                start = new Vector3(side == 0 ? -inner : inner, 0f, k * faceLength), direction = Vector3.forward, length = faceLength,
                normal = side == 0 ? Vector3.right : Vector3.left, kind = FrontRooms.Map.EdgeKind.Wall, edgeId = faces.Count, side = 0,
                cell = new FrontRooms.Map.GridCoord(side == 0 ? -1 : 1, k), foreign = false, room = 0, zone = default, theme = theme,
                height = FrontRooms.Map.ZoneHeight.Standard, ceiling = RoomHeight, zoneBorder = false, baseTop = .26f,
            });
        var endZ = RoomLength - DoorWallDepth * .5f - .002f;           // the door reveals' paper plane
        var span = inner - DoorWidth * .5f;                            // 4.42
        for (var side = 0; side < 2; side++)
            faces.Add(new FrontRoomsWallFixtures.WallFace
            {
                start = new Vector3(side == 0 ? -inner : DoorWidth * .5f, 0f, endZ), direction = Vector3.right, length = span,
                normal = Vector3.back, kind = FrontRooms.Map.EdgeKind.Wall, edgeId = faces.Count, side = 0,
                cell = new FrontRooms.Map.GridCoord(side, 4), foreign = false, room = 0, zone = default, theme = theme,
                height = FrontRooms.Map.ZoneHeight.Standard, ceiling = RoomHeight, zoneBorder = false, baseTop = .26f,
            });
        streamFaces[index] = faces;
        return faces;
    }

    void BuildProfileProps(RoomSlot room)
    {
        EnsurePropMaterials();
        room.profileVariants = new GameObject[5];
        room.exitSigns = new FrontRoomsExitSign[room.profileVariants.Length][];
        for (var ruleIndex = 0; ruleIndex < room.profileVariants.Length; ruleIndex++)
        {
            // Title rooms (a programme other than Today) build only the Lobby variant; the legacy cycle builds the others
            // when a test asks for it (BeginPlayableSequence).
            if (!legacyVariants && ruleIndex != (int)RoomRule.Lobby) continue;
            BuildProfileVariant(room, ruleIndex);
        }
    }

    void BuildProfileVariant(RoomSlot room, int ruleIndex)
    {
        EnsurePropMaterials();
        {
            var rule = (RoomRule)ruleIndex;
            var props = new GameObject("Profile props / " + rule);
            props.transform.SetParent(room.root.transform, false);
            room.profileVariants[ruleIndex] = props;
            props.SetActive(rule == room.rule);
            var roomWall = ProfileMaterial(profileWallMaterials, rule, wallMaterial);
            // Outlets, switches and jacks (FrontRoomsWallFixtures, research/outlets/10_spec.md §3.5): the
            // same planner as the map, one class per RoomRule, over this room's wall faces. Render-only
            // (no GameObject, no collider); seeded like the Office dressing, so a recycled slot keeps its
            // plates. Installed before the Office kit, whose pods add their floor feeds to this set.
            FrontRoomsWallFixtures.InstallLocal(props.transform, StreamFaces(rule), 7919 * room.sequence + 104729,
                FrontRoomsWallFixtures.StreamClass(rule), roomWall);
            if (rule == RoomRule.Office)
            {
                // Level 4 from the Blender kit (FrontRoomsOfficeKit, the same
                // layout the maze uses). The centre lane between the two doors
                // stays clear for the title glide and the chase; Dress treats
                // the strip's ends as doorways. Seeded by the sequence, so a
                // recycled slot dresses the same way every time it shows it.
                var half = RoomWidth * .5f - WallThickness * .5f;
                var floor = new Rect(-half, .35f, half * 2f, RoomLength - .7f);
                var lane = new Rect(-1.4f, .35f, 2.8f, RoomLength - .7f);
                FrontRoomsOfficeKit.Dress(props.transform, floor, RoomHeight, 7919 * room.sequence + 104729, new[] { lane });
            }
            else if (rule == RoomRule.Run)
            {
                // Level !: a white hospital corridor, dim except for the red
                // exit signs hanging from the ceiling. Chairs and a gurney are
                // the obstacles the player has to run around.
                var rail = RoomWidth * .5f - WallThickness * .5f - .05f;
                Box(props.transform, "run handrail left", new Vector3(-rail, .92f, RoomLength * .5f), new Vector3(.07f, .11f, RoomLength - 1.2f), runRailMaterial);
                Box(props.transform, "run handrail right", new Vector3(rail, .92f, RoomLength * .5f), new Vector3(.07f, .11f, RoomLength - 1.2f), runRailMaterial);
                for (var c = 0; c < 3; c++)
                {
                    var cz = 2.6f + c * .62f;
                    var cx = -RoomWidth * .5f + .55f;
                    Box(props.transform, "run waiting chair seat", new Vector3(cx, .45f, cz), new Vector3(.48f, .07f, .5f), runVinylMaterial);
                    Box(props.transform, "run waiting chair back", new Vector3(cx - .22f, .74f, cz), new Vector3(.06f, .48f, .5f), runVinylMaterial);
                    Box(props.transform, "run waiting chair leg", new Vector3(cx + .17f, .21f, cz), new Vector3(.03f, .42f, .44f), runChromeMaterial);
                }
                var bed = new GameObject("run gurney").transform;
                bed.SetParent(props.transform, false);
                bed.localPosition = new Vector3(3.4f, 0f, 7.3f);
                bed.localRotation = Quaternion.Euler(0f, -14f, 0f);
                Box(bed, "run gurney frame", new Vector3(0f, .56f, 0f), new Vector3(.82f, .07f, 2.02f), runChromeMaterial);
                Box(bed, "run gurney mattress", new Vector3(0f, .66f, 0f), new Vector3(.78f, .13f, 1.94f), runBedMaterial);
                Box(bed, "run gurney rail left", new Vector3(-.43f, .80f, 0f), new Vector3(.025f, .16f, 1.4f), runChromeMaterial);
                Box(bed, "run gurney rail right", new Vector3(.43f, .80f, 0f), new Vector3(.025f, .16f, 1.4f), runChromeMaterial);
                foreach (var (wx, wz) in new[] { (-.34f, -.9f), (.34f, -.9f), (-.34f, .9f), (.34f, .9f) })
                {
                    Box(bed, "run gurney post", new Vector3(wx, .30f, wz), new Vector3(.035f, .5f, .035f), runChromeMaterial);
                    Box(bed, "run gurney wheel", new Vector3(wx, .06f, wz), new Vector3(.04f, .11f, .11f), officeDarkMaterial);
                }
                Cylinder(props.transform, "run IV pole", new Vector3(4.3f, .95f, 8.6f), new Vector3(.03f, .95f, .03f), runChromeMaterial, Vector3.zero);
                // Hanging exit signs: battery fixtures on their own circuit, so
                // they burn when the ballasts fail; the red source of the whole level.
                room.exitSigns[ruleIndex] = new[]
                {
                    BuildHangingExitSign(props.transform, 3.4f, "exit sign A"),
                    BuildHangingExitSign(props.transform, 9.2f, "exit sign B")
                };
            }
            else if (rule == RoomRule.Exit)
            {
                // The way out is signed: a wall sign on the far door's header, facing the arriving player.
                // (The outlet change took the old Level 0 placeholder branch away, so Exit reaches its own branch.
                // The 10-01 greybox "exit threshold marker" that stood here has not been built since 10-01 20:07,
                // when Exit joined that branch; the Exit room was verified without it, so it stays out.)
                room.exitSigns[ruleIndex] = new[] { BuildDoorExitSign(props.transform, "exit sign over door") };
            }
        }
    }

    void RefreshRoomMaterials(RoomSlot room)
    {
        if (room == null || room.root == null) return;
        // Title rooms: a family's finish on the slot's shell (RoomWallMaterial and friends give the profile's without one).
        var wall = RoomWallMaterial(room);
        var floor = RoomFloorMaterial(room);
        var ceiling = RoomCeilingMaterial(room);
        var vignetteRoot = room.vignette?.root != null ? room.vignette.root.transform : null;
        var renderers = room.root.GetComponentsInChildren<Renderer>(true);
        for (var i = 0; i < renderers.Length; i++)
        {
            var renderer = renderers[i];
            if (renderer == null) continue;
            // Title rooms: a vignette keeps its own finishes; the room-side door reveals wear the room's wall.
            if (vignetteRoot != null && renderer.transform.IsChildOf(vignetteRoot)) continue;
            var name = renderer.gameObject.name.ToLowerInvariant();
            if (TitleRoomsOn && name.StartsWith("door reveal", StringComparison.Ordinal) && !name.EndsWith("/ far side", StringComparison.Ordinal))
            {
                renderer.sharedMaterial = wall;
                continue;
            }
            // Name rule: no exit-sign label or part may contain these words (research/exit_sign/10_spec.md §3.3).
            if (name.Contains("floor") || name.Contains("carpet")) renderer.sharedMaterial = floor;
            else if (name.Contains("ceiling")) renderer.sharedMaterial = ceiling;
            else if (name.Contains("wall") || name.Contains("seal") || name.Contains("partition") || name.Contains("threshold marker")) renderer.sharedMaterial = wall;
        }
        if (room.roomLights != null)
        {
            for (var i = 0; i < room.roomLights.Length; i++)
            {
                var light = room.roomLights[i];
                if (light == null) continue;
                // Title rooms: a vignette's own lamps keep the colour and output they were built with.
                if (OwnLampsIn(room)) continue;
                light.color = RoomLightColor(room);
                if (light.gameObject.name.Contains("fluorescent"))
                {
                    room.lightBaseIntensity[i] = RoomLightIntensity(room);
                    light.range = RoomLightRange(room);
                    light.bounceIntensity = diffuseCoefficient;
                }
            }
            // Title rooms: shadows by room family (技术美术调研 row 4; with a programme only, unless FamilyShadowsInToday).
            ApplyShadowRoles(room);
        }
        // A door's far-side reveal is seen from the next room, so it wears that
        // room's paper; this room's wall also faces back into the previous one.
        var next = FindSequence(room.sequence + 1);
        SetFarSideReveals(room, next != null ? (next.vignette?.wall != null ? next.vignette.wall : ProfileMaterial(profileWallMaterials, next.rule, wall)) : wall);
        var previous = FindSequence(room.sequence - 1);
        if (previous != null) SetFarSideReveals(previous, wall);
        // Prismatic lenses in Level 0 and Run; parabolic louvers in the Office.
        // The troffer kit's lens (L03) keeps its own material in every profile:
        // the profile's colour reaches it as the drive (ApplyFixtureVisual).
        var lens = room.rule == RoomRule.Office ? FrontRoomsSurfaces.OfficeLouver : (fixtureMaterial ?? FrontRoomsSurfaces.TrofferLens);
        var kitLens = FrontRoomsTrofferKit.LensMaterial;
        if (room.lightDiffusers != null && !OwnLampsIn(room))
            for (var i = 0; i < room.lightDiffusers.Length; i++)
            {
                if (SquareLens(room, i))
                {
                    // Q2: both L11 of the pair get their own materials back (the desktop lens: the Surface lens, then the depth lens)
                    var own = room.lightDiffuserMaterials[i];
                    if (own != null)
                    {
                        if (room.lightDiffusers[i] != null) room.lightDiffusers[i].sharedMaterials = own;
                        var b = SecondDiffuser(room, i);
                        if (b != null) b.sharedMaterials = own;
                    }
                    continue;
                }
                if (room.lightDiffusers[i] != null) room.lightDiffusers[i].sharedMaterial = KitLens(room, i) && kitLens != null ? kitLens : lens;
            }
        if (room.lightOutputLevel != null)
            for (var i = 0; i < room.lightOutputLevel.Length; i++)
                ApplyFixtureVisual(room, i, room.lightOutputLevel[i], room.lightOutputEnabled != null && i < room.lightOutputEnabled.Length && room.lightOutputEnabled[i]);
        if (room.profileVariants != null)
            for (var i = 0; i < room.profileVariants.Length; i++)
                if (room.profileVariants[i] != null) room.profileVariants[i].SetActive(i == (int)room.rule && room.vignette == null);
    }

    static void SetFarSideReveals(RoomSlot room, Material material)
    {
        if (room?.root == null || material == null) return;
        foreach (var renderer in room.root.GetComponentsInChildren<Renderer>(true))
            if (renderer.gameObject.name.EndsWith("/ far side", StringComparison.Ordinal)) renderer.sharedMaterial = material;
    }

    void CacheRoomLights(RoomSlot room)
    {
        room.roomLights = room.root.GetComponentsInChildren<Light>(true);
        room.lightBaseIntensity = new float[room.roomLights.Length];
        room.lightWasEnabled = new bool[room.roomLights.Length];
        for (var i = 0; i < room.roomLights.Length; i++)
        {
            var light = room.roomLights[i];
            room.lightBaseIntensity[i] = light == null ? 0f : light.intensity;
            room.lightWasEnabled[i] = light != null && light.enabled && room.lightBaseIntensity[i] > 0f;
        }
    }

    void CacheRoomLightVisuals(RoomSlot room)
    {
        var count = room.roomLights == null ? 0 : room.roomLights.Length;
        room.lightDiffusers = new Renderer[count];
        room.lightDiffuserKit = new bool[count];
        room.lightDiffuserBlocks = new MaterialPropertyBlock[count];
        room.lightDiffusersB = new Renderer[count];
        room.lightDiffuserSquare = new bool[count];
        room.lightDiffuserMaterials = new Material[count][];
        room.lightDiffuserBlocksB = new MaterialPropertyBlock[count];
        room.lightOutputLevel = new float[count];
        room.lightOutputEnabled = new bool[count];
        var renderers = room.root.GetComponentsInChildren<Renderer>(true);
        for (var i = 0; i < renderers.Length; i++)
        {
            var renderer = renderers[i];
            if (renderer == null) continue;
            var name = renderer.gameObject.name;
            var marker = name.IndexOf("fluorescent diffuser ", StringComparison.OrdinalIgnoreCase);
            if (marker < 0) continue;
            // Q2: "fluorescent diffuser N b" is lamp channel N's second L11
            var index = name.Substring(marker + "fluorescent diffuser ".Length);
            var second = index.EndsWith(SecondDiffuserSuffix, StringComparison.Ordinal);
            if (second) index = index.Substring(0, index.Length - SecondDiffuserSuffix.Length);
            if (!int.TryParse(index, out var fixtureIndex) || fixtureIndex < 0 || fixtureIndex >= count) continue;
            if (second)
            {
                room.lightDiffusersB[fixtureIndex] = renderer;
                room.lightDiffuserBlocksB[fixtureIndex] = new MaterialPropertyBlock();
                continue;
            }
            room.lightDiffusers[fixtureIndex] = renderer;
            var square = FrontRoomsTrofferKit.IsSquareLens(renderer);
            room.lightDiffuserKit[fixtureIndex] = square || FrontRoomsTrofferKit.IsKitLens(renderer);
            room.lightDiffuserSquare[fixtureIndex] = square;
            if (square) room.lightDiffuserMaterials[fixtureIndex] = renderer.sharedMaterials;
            room.lightDiffuserBlocks[fixtureIndex] = new MaterialPropertyBlock();
        }
    }

    static bool KitLens(RoomSlot room, int fixtureIndex) =>
        room.lightDiffuserKit != null && fixtureIndex >= 0 && fixtureIndex < room.lightDiffuserKit.Length && room.lightDiffuserKit[fixtureIndex];

    // Q2: the channel's lenses are L11 (they keep the materials they were built with; the drive tops out at LensPeak as L03's).
    static bool SquareLens(RoomSlot room, int fixtureIndex) =>
        room.lightDiffuserSquare != null && fixtureIndex >= 0 && fixtureIndex < room.lightDiffuserSquare.Length && room.lightDiffuserSquare[fixtureIndex];

    // Q2: the channel's second L11 (null for an L03 channel, a vignette's lamps and every channel of a room built without Q2).
    static Renderer SecondDiffuser(RoomSlot room, int fixtureIndex) =>
        room.lightDiffusersB != null && fixtureIndex >= 0 && fixtureIndex < room.lightDiffusersB.Length ? room.lightDiffusersB[fixtureIndex] : null;

    void ResetRoomLights(RoomSlot room)
    {
        ConfigureLightProfile(room);
        if (room.roomLights == null) return;
        for (var i = 0; i < room.roomLights.Length; i++)
            if (room.roomLights[i] != null) SetFixtureOutput(room, i, 0f, false);
    }

    /// <summary>
    /// Deal each fixture its own ballast from the room's sequence number and
    /// the lamp index: strike delay, flicker count/period/duty, rise time, and
    /// whether it is failing or dead (odds per profile, see LampOdds). Hashing
    /// by sequence means a recycled pool slot never repeats its old pattern.
    /// </summary>
    void ConfigureLightProfile(RoomSlot room)
    {
        if (room == null) return;
        var count = room.roomLights == null ? 0 : room.roomLights.Length;
        if (room.lampState == null || room.lampState.Length != count)
        {
            room.lampState = new LampState[count];
            room.lampDelay = new float[count];
            room.lampFlickerCount = new int[count];
            room.lampFlickerElapsed = new float[count];
            room.lampFlickerPeriod = new float[count];
            room.lampFlickerOnFraction = new float[count];
            room.lampFlickerPhase = new float[count];
            room.lampRevealSeconds = new float[count];
            room.lampRevealProgress = new float[count];
            room.lampRiseFrom = new float[count];
            room.lampUnstable = new bool[count];
            room.lampDead = new bool[count];
            room.lampUnstableElapsed = new float[count];
            room.lampNoisePhase = new float[count];
        }
        LampOdds(room.rule, out var deadChance, out var unstableChance);
        // Title rooms: the family's own odds (a vignette riding the slot's L03, or its own lamps).
        if (room.vignette != null)
        {
            deadChance = room.vignette.deadChance;
            unstableChance = room.vignette.unstableChance;
        }
        var sequence = Mathf.Max(0, room.sequence);
        for (var lamp = 0; lamp < count; lamp++)
        {
            var key = sequence * 16 + lamp;
            var band = Hash01(key, 11);
            room.lampFlickerCount[lamp] = band < .27f ? 0
                : band < .58f ? 1
                : band < .87f ? 2 + Mathf.FloorToInt(Hash01(key, 23) * 3f)
                : 2 + Mathf.FloorToInt(Hash01(key, 29) * 4f);
            room.lampFlickerPeriod[lamp] = Mathf.Lerp(.13f, .34f, Hash01(key, 37));
            room.lampFlickerOnFraction[lamp] = Mathf.Lerp(.20f, .50f, Hash01(key, 41));
            room.lampFlickerPhase[lamp] = Hash01(key, 73) * room.lampFlickerPeriod[lamp];
            room.lampRevealSeconds[lamp] = Mathf.Lerp(.45f, 1.6f, Hash01(key, 47));
            room.lampNoisePhase[lamp] = Hash01(key, 53) * 19f;
            // Ballasts strike on their own: 0.4 to 2.2 s after the door opens.
            room.lampDelay[lamp] = Mathf.Lerp(.4f, 2.2f, Hash01(key, 59));
            room.lampDead[lamp] = Hash01(key, 79) < deadChance;
            room.lampUnstable[lamp] = !room.lampDead[lamp] && Hash01(key, 83) < unstableChance;
            room.lampState[lamp] = LampState.Off;
            room.lampFlickerElapsed[lamp] = 0f;
            room.lampRevealProgress[lamp] = 0f;
            room.lampRiseFrom[lamp] = 0f;
            room.lampUnstableElapsed[lamp] = 0f;
        }
        ConfigureVignetteLamps(room);
        room.lampsScheduled = false;
        ConfigureExitSigns(room);
    }

    // Exit-sign odds per profile (research/exit_sign/10_spec.md §8.2). A sign has its own
    // circuit, so these never follow the troffers' dead/failing odds. Run: the level's red
    // source must burn (no BATTERY, no DEAD), at most one LOOSE sign a room. Exit: the true
    // exit never fails. Other profiles have no signs.
    static void SignOdds(RoomRule rule, out float half, out float loose)
    {
        switch (rule)
        {
            case RoomRule.Run: half = .15f; loose = .15f; break;
            default: half = 0f; loose = 0f; break;
        }
    }

    /// <summary>
    /// Deal the room's own signs their temperaments from the sequence hash: keys
    /// sequence * 16 + 12 + i (the lamps use 0..11), so a recycled slot never repeats
    /// its old signs and a room always shows the same ones.
    /// </summary>
    void ConfigureExitSigns(RoomSlot room)
    {
        var signs = room == null ? null : ActiveExitSigns(room);
        if (signs == null) return;
        SignOdds(room.rule, out var half, out var loose);
        var sequence = Mathf.Max(0, room.sequence);
        var looseTaken = false;
        for (var i = 0; i < signs.Length; i++)
        {
            var sign = signs[i];
            if (sign == null) continue;
            var key = sequence * 16 + 12 + i;
            var roll = Hash01(key, 89);
            var temperament = FrontRoomsExitSign.Temperament.Lit;
            if (roll < half) temperament = Hash01(key, 97) < .5f ? FrontRoomsExitSign.Temperament.HalfA : FrontRoomsExitSign.Temperament.HalfB;
            else if (roll < half + loose && !looseTaken) { temperament = FrontRoomsExitSign.Temperament.Loose; looseTaken = true; }
            sign.Configure((uint)key ^ 0x9E3779B9u, temperament, sign.RedLight, sign.LightBase);
        }
    }

    static float Hash01(int sequence, int salt)
    {
        unchecked
        {
            uint x = (uint)(sequence * 92821 + salt * 68917 + LightRandomSeed);
            x ^= x >> 16;
            x *= 2246822519u;
            x ^= x >> 13;
            x *= 3266489917u;
            x ^= x >> 16;
            return (x & 0x00ffffffu) / 16777215f;
        }
    }

    void ActivateRoomLightImmediately(RoomSlot room)
    {
        if (room == null || room.lampState == null) return;
        room.lampsScheduled = true;
        for (var lamp = 0; lamp < room.lampState.Length; lamp++)
        {
            if (room.lampDead[lamp])
            {
                room.lampState[lamp] = LampState.Dead;
                SetFixtureOutput(room, lamp, 0f, false);
            }
            else if (room.lampUnstable[lamp])
            {
                room.lampState[lamp] = LampState.Unstable;
                SetFixtureOutput(room, lamp, .4f, true);
            }
            else
            {
                room.lampState[lamp] = LampState.Steady;
                SetFixtureOutput(room, lamp, 1f, true);
            }
        }
    }

    void SetFixtureOutput(RoomSlot room, int fixtureIndex, float normalizedIntensity, bool enabled)
    {
        if (room == null || room.roomLights == null || fixtureIndex < 0 || fixtureIndex >= room.roomLights.Length) return;
        var light = room.roomLights[fixtureIndex];
        if (light == null || room.lightWasEnabled == null || fixtureIndex >= room.lightWasEnabled.Length || !room.lightWasEnabled[fixtureIndex]) return;
        normalizedIntensity = Mathf.Clamp01(normalizedIntensity);
        var active = enabled && normalizedIntensity > .0005f;
        light.bounceIntensity = Mathf.Clamp01(diffuseCoefficient);
        ApplyLampLight(room, fixtureIndex, normalizedIntensity, active);
        if (room.lightOutputLevel != null && fixtureIndex < room.lightOutputLevel.Length)
            room.lightOutputLevel[fixtureIndex] = normalizedIntensity;
        if (room.lightOutputEnabled != null && fixtureIndex < room.lightOutputEnabled.Length)
            room.lightOutputEnabled[fixtureIndex] = active;
        ApplyFixtureVisual(room, fixtureIndex, normalizedIntensity, active);
    }

    /// <summary>One fixture's Light: its lamp's own level, times its room's door-culling fade (1 while the room can be seen).</summary>
    void ApplyLampLight(RoomSlot room, int fixtureIndex, float level, bool active)
    {
        var light = room.roomLights[fixtureIndex];
        if (light == null || room.lightWasEnabled == null || fixtureIndex >= room.lightWasEnabled.Length || !room.lightWasEnabled[fixtureIndex]) return;
        // Built-in realtime GI is intentionally disabled in this project, so
        // bounceIntensity alone is not a visible diffuse control. Scale the
        // direct practical output as well, while keeping a useful floor when
        // the coefficient is tuned down for a darker grade.
        var diffuseScale = Mathf.Lerp(.45f, 1f, Mathf.Clamp01(diffuseCoefficient));
        // Title rooms: a room behind a shut title door keeps its lamp states with its lights off (DimRoom).
        light.enabled = active && room.portalGain > 0f && !room.lightsDimmed;
        light.intensity = room.lightBaseIntensity[fixtureIndex] * level * diffuseScale * room.portalGain;
    }

    /// <summary>Every Light of the room again, at the level its lamp last set, times the room's fade.</summary>
    void ApplyLampLights(RoomSlot room)
    {
        if (room.roomLights == null || room.lightOutputLevel == null || room.lightOutputEnabled == null) return;
        var n = Mathf.Min(room.roomLights.Length, Mathf.Min(room.lightOutputLevel.Length, room.lightOutputEnabled.Length));
        for (var i = 0; i < n; i++) ApplyLampLight(room, i, room.lightOutputLevel[i], room.lightOutputEnabled[i]);
    }

    void ApplyFixtureVisual(RoomSlot room, int fixtureIndex, float level, bool enabled)
    {
        // Title rooms: a family's own lamps (pendant, strip, wrap, niche) take the map's drive (TitleRooms).
        if (OwnLampsIn(room))
        {
            ApplyVignetteLampVisual(room, fixtureIndex, level, enabled);
            return;
        }
        var color = RoomLightColor(room);
        if (room.lightDiffusers != null && fixtureIndex < room.lightDiffusers.Length && room.lightDiffusers[fixtureIndex] != null)
        {
            DriveDiffuser(room, fixtureIndex, room.lightDiffusers[fixtureIndex], room.lightDiffuserBlocks, color, level, enabled);
            // Q2: the pair's second L11, driven alike
            var second = SecondDiffuser(room, fixtureIndex);
            if (second != null) DriveDiffuser(room, fixtureIndex, second, room.lightDiffuserBlocksB, color, level, enabled);
        }
        ApplyDustShaft(room, fixtureIndex, color, level, enabled);
    }

    void DriveDiffuser(RoomSlot room, int fixtureIndex, Renderer renderer, MaterialPropertyBlock[] blocks, Color color, float level, bool enabled)
    {
        // Handheld row H5 (iPhone and iPad only, LensUserValue): the lens's drive in a shared material and its level in the
        // renderer's user value; everywhere else, and for a lens that is not FrontRooms/Surface or has more than one material
        // (an L11 built on the desktop tier: its depth slot reads the drive from the block, Q2), the block as before.
        if (!LensUserValue(renderer, color, KitLens(room, fixtureIndex) ? FrontRoomsTrofferKit.LensPeak : 2.6f, enabled ? level : 0f))
        {
            var block = blocks[fixtureIndex] ?? (blocks[fixtureIndex] = new MaterialPropertyBlock());
            renderer.GetPropertyBlock(block);
            // The lens's top: the troffer kit's LensPeak (1.8 as seen, Red 2026-10-31); the old flat lens kept 2.6.
            var emission = color * Mathf.Lerp(.02f, KitLens(room, fixtureIndex) ? FrontRoomsTrofferKit.LensPeak : 2.6f, enabled ? level : 0f);
            block.SetColor("_EmissionColor", emission);
            block.SetColor("_Color", Color.Lerp(new Color(.045f, .042f, .035f), Color.white, enabled ? level : 0f));
            renderer.SetPropertyBlock(block);
        }
    }

    /// <summary>
    /// Handheld row H5 (research/tech_art/50_handheld.md; FrontRoomsUserValue): on iPhone and iPad a FrontRooms/Surface lens
    /// takes the shared material that holds its drive, <paramref name="color"/> x lerp(.02, peak, 1) (what the block held at full
    /// level), and its level as the user value's factor, lerp(.02, peak, lit) over that drive (exactly 1 at full level), so the lens
    /// stays in the SRP batcher. False on the desktop, WebGL and in the Editor, and for a lens on another shader or renderer: the
    /// caller writes its block as before. The profile switch (RefreshRoomMaterials) puts the lens's own material back and calls
    /// ApplyFixtureVisual right after, which picks the shared material again.
    /// </summary>
    static bool LensUserValue(Renderer renderer, Color color, float peak, float lit)
    {
        if (!FrontRoomsUserValue.Enabled) return false;
        var full = Mathf.Lerp(.02f, peak, 1f);
        return full > 0f && LensDrive(renderer, color * full, Mathf.Lerp(.02f, peak, lit) / full);
    }

    static readonly System.Collections.Generic.List<Material> lensSlots = new System.Collections.Generic.List<Material>(2);

    /// <summary>H5: the renderer on the shared material for <paramref name="drive"/> (a gamma colour, as a block passes it) at
    /// <paramref name="factor"/> of it, no dip. False (the caller's block) where FrontRoomsUserValue does not take the lens.</summary>
    static bool LensDrive(Renderer renderer, Color drive, float factor)
    {
        if (!FrontRoomsUserValue.Enabled || !FrontRoomsUserValue.CanWrite(renderer)) return false;
        // Q2 (A111): a lens of more than one material (L11 built on the desktop tier: the Surface lens, then its depth lens) keeps
        // its block, which reaches every slot; one shared material would take the depth slot away
        renderer.GetSharedMaterials(lensSlots);
        var slots = lensSlots.Count;
        lensSlots.Clear();
        if (slots > 1) return false;
        var current = renderer.sharedMaterial;
        var shared = FrontRoomsUserValue.LensMaterial(current, drive);
        if (!FrontRoomsUserValue.IsLens(shared))
        {
            // not taken (another shader, no emission, too many drives): the lens's own material and no value, the block as before
            if (shared != null && shared != current && FrontRoomsUserValue.IsLens(current)) renderer.sharedMaterial = shared;
            FrontRoomsUserValue.Clear(renderer);
            return false;
        }
        if (shared != current) renderer.sharedMaterial = shared;
        return FrontRoomsUserValue.Write(renderer, FrontRoomsUserValue.Lens(factor, 1f));
    }

    // ------------------------------------------------------------------ dust in lamp light (技术美术调研 row 9)

    /// <summary>
    /// How dusty a room's air is: 0 = clear (every room today) .. 1 = thick (the shader's _Density); the dusty family of
    /// research/tech_art/sheets/r9_dust_shaft.jpg and video/r9_dust_shaft.mp4 is the level that sheet names. The room family decides. The title rooms' one line, where a slot takes its family (title_stream's AttachVignette):
    /// <c>SetRoomDust(room, dust);</c> and <c>SetRoomDust(room, 0f);</c> where it gives the family back (ReleaseVignette).
    /// The first call above 0 builds the room's shafts, one under each troffer's lens (FrontRoomsDustShaft); they follow
    /// their lamps (strike, flicker, failing, dead), go with the room when it is out of sight (door culling) and stay built,
    /// switched off, at 0. A family with its own lamps builds its shafts with FrontRoomsDustShaft.Build and drives them with
    /// FrontRoomsDustShaft.Drive from its own lamp tick.
    /// </summary>
    void SetRoomDust(RoomSlot room, float dust)
    {
        if (room == null) return;
        room.dust = Mathf.Clamp01(dust);
        if (room.dust > 0f && room.dustShafts == null) BuildDustShafts(room);
        if (room.dustShafts == null || room.lightOutputLevel == null || room.lightOutputEnabled == null) return;
        var color = RoomLightColor(room);
        var n = Mathf.Min(room.dustShafts.Length, Mathf.Min(room.lightOutputLevel.Length, room.lightOutputEnabled.Length));
        for (var i = 0; i < n; i++) ApplyDustShaft(room, i, color, room.lightOutputLevel[i], room.lightOutputEnabled[i]);
    }

    void BuildDustShafts(RoomSlot room)
    {
        if (room.fixtures == null || !FrontRoomsDustShaft.Supported || FrontRoomsDustShaft.Material == null) return;
        room.dustShafts = new MeshRenderer[room.fixtures.Length];
        room.dustLights = new Light[room.fixtures.Length];
        room.dustValues = new uint[room.fixtures.Length];
        room.dustShaftsB = new MeshRenderer[room.fixtures.Length];
        room.dustValuesB = new uint[room.fixtures.Length];
        for (var i = 0; i < room.fixtures.Length; i++)
        {
            if (room.fixtures[i] == null) continue;
            // The lamp this shaft hangs under: a shaft shows only that lamp's light (a family that hands the room's lamp
            // channels to lamps of its own leaves these shafts dark).
            room.dustLights[i] = room.fixtures[i].GetComponentInChildren<Light>(true);
            // Q2: the slot's own fixture hangs a pair (its second lens a direct child; read from the fixture, not from the
            // channel arrays, which hold a vignette's lamps while one stands in the room)
            if (room.squareLamps && room.fixtures[i].Find("fluorescent diffuser " + i + SecondDiffuserSuffix) != null)
            {
                // Q2: one shaft under each L11 of the pair, at L11's size, both following the lamp's one light
                var a = new Vector3(0f, RoomHeight - .03f, -FrontRoomsLampKit.SquarePairOffset);
                var b = new Vector3(0f, RoomHeight - .03f, FrontRoomsLampKit.SquarePairOffset);
                room.dustShafts[i] = HideWithRoom(room, FrontRoomsDustShaft.Build(room.fixtures[i], a, FrontRoomsDustShaft.SquareLensHalfX,
                    FrontRoomsDustShaft.SquareLensHalfZ, FrontRoomsDustShaft.TrofferShaftLength, "dust shaft " + i));
                room.dustShaftsB[i] = HideWithRoom(room, FrontRoomsDustShaft.Build(room.fixtures[i], b, FrontRoomsDustShaft.SquareLensHalfX,
                    FrontRoomsDustShaft.SquareLensHalfZ, FrontRoomsDustShaft.TrofferShaftLength, "dust shaft " + i + SecondDiffuserSuffix));
                continue;
            }
            // Under the lens face (the kit hangs it 2 cm below the ceiling plane), in the fixture's grid cell.
            var shaft = FrontRoomsDustShaft.Build(room.fixtures[i], new Vector3(0f, RoomHeight - .03f, 0f), FrontRoomsDustShaft.TrofferLensHalfX,
                FrontRoomsDustShaft.TrofferLensHalfZ, FrontRoomsDustShaft.TrofferShaftLength, "dust shaft " + i);
            room.dustShafts[i] = HideWithRoom(room, shaft);
        }
    }

    // A lens BuildSquare made and the housing and soil it hung beside it (a pair that could not be finished): gone at once.
    static void DestroyLens(MeshRenderer lens)
    {
        if (lens == null) return;
        var root = lens.transform.parent;
        if (Application.isPlaying) UnityEngine.Object.Destroy(lens.gameObject); else UnityEngine.Object.DestroyImmediate(lens.gameObject);
        if (root == null) return;
        for (var i = root.childCount - 1; i >= 0; i--)
        {
            var c = root.GetChild(i).gameObject;
            if (c.name != FrontRoomsTrofferKit.HousingName && c.name != FrontRoomsTrofferKit.SoilName) continue;
            if (Application.isPlaying) UnityEngine.Object.Destroy(c); else UnityEngine.Object.DestroyImmediate(c);
        }
    }

    // A room out of sight (door culling) draws nothing: a new shaft joins its hidden parts and comes back with them.
    static MeshRenderer HideWithRoom(RoomSlot room, MeshRenderer shaft)
    {
        if (shaft != null && !room.portalDrawn)
        {
            shaft.forceRenderingOff = true;
            room.portalRenderers.Add(shaft);
        }
        return shaft;
    }

    void ApplyDustShaft(RoomSlot room, int fixtureIndex, Color color, float level, bool enabled)
    {
        if (room.dustShafts == null || room.dustValues == null || fixtureIndex < 0 || fixtureIndex >= room.dustShafts.Length || room.dustShafts[fixtureIndex] == null) return;
        var own = room.roomLights != null && fixtureIndex < room.roomLights.Length && room.dustLights[fixtureIndex] != null
            && ReferenceEquals(room.roomLights[fixtureIndex], room.dustLights[fixtureIndex]);
        // The seed keeps each shaft's dust its own (12 shafts a room, 5 rooms; Q2: 24).
        var lit = own && enabled ? level * room.dust : 0f;
        var value = FrontRoomsDustShaft.Pack(color, lit, 37 * fixtureIndex + 101 * PoolIndex(room) + 11);
        // Q2: the pair's second shaft, with the lamp's level and a seed of its own
        var b = room.dustShaftsB != null && fixtureIndex < room.dustShaftsB.Length ? room.dustShaftsB[fixtureIndex] : null;
        if (b != null)
        {
            var valueB = FrontRoomsDustShaft.Pack(color, lit, 37 * fixtureIndex + 101 * PoolIndex(room) + 23);
            if (valueB != room.dustValuesB[fixtureIndex] || b.enabled != (valueB != 0u))
            {
                room.dustValuesB[fixtureIndex] = valueB;
                FrontRoomsDustShaft.Drive(b, valueB);
            }
        }
        if (value == room.dustValues[fixtureIndex] && room.dustShafts[fixtureIndex].enabled == (value != 0u)) return;
        room.dustValues[fixtureIndex] = value;
        FrontRoomsDustShaft.Drive(room.dustShafts[fixtureIndex], value);
    }

    // ------------------------------------------------------------------ door culling (技术美术调研 row 1)

    /// <summary>
    /// Door culling: which rooms the camera can see any of, so what is drawn and lit. Called at the end of Tick (after the
    /// doors, lamps, pool and rebase have moved, so the frame that follows shows it), Initialize and EndStreamAt;
    /// BeginDoorOpening and BreakDoor show a room at once. The hooks of 20_ranked_changes 3.1: the walk ahead passes the
    /// door FirstClosedDoorSequence names and stops at the next shut one; the shut-behind branch of TickNearbyDoors is what
    /// takes the room behind out of sight; the seal lift in BeginDoorOpening is where a room comes back. An ended stream
    /// (frozen) and PortalCulling off draw every room.
    /// </summary>
    void UpdatePortals(float dt)
    {
        if (!initialized || streamCamera == null) return;
        var current = PortalCulling && !frozen ? FindCurrentRoom() : null;
        for (var i = 0; i < MaxRooms; i++)
            if (pool[i] != null) pool[i].portalSeen = current == null;
        if (current != null)
        {
            var cameraZ = streamCamera.transform.position.z;
            current.portalSeen = true;
            // Ahead (the title camera always looks this way): through every door open to sight, and past the first shut one,
            // whose lite edges and leaf gaps show slivers of the room behind it. Nothing past a second shut door is seen.
            var shutDoors = 1;
            for (var room = current; ;)
            {
                var next = FindSequence(room.sequence + 1);
                if (next == null) break;
                if (!FarDoorOpenToSight(room, true, cameraZ))
                {
                    if (shutDoors == 0) break;
                    shutDoors--;
                }
                next.portalSeen = true;
                room = next;
            }
            // Behind: the same once the player holds the camera; the title camera never turns, so there a shut door behind
            // it hides its room (it shuts 4 m behind the camera).
            shutDoors = hasControl ? 1 : 0;
            for (var room = current; ;)
            {
                var behind = FindSequence(room.sequence - 1);
                if (behind == null) break;
                if (!FarDoorOpenToSight(behind, false, cameraZ))
                {
                    if (shutDoors == 0) break;
                    shutDoors--;
                }
                behind.portalSeen = true;
                room = behind;
            }
        }
        for (var i = 0; i < MaxRooms; i++)
            if (pool[i] != null) ApplyPortal(pool[i], dt);
    }

    /// <summary>Whether the far door of <paramref name="room"/> lets the camera see past it, looking ahead (+Z) or back.</summary>
    bool FarDoorOpenToSight(RoomSlot room, bool ahead, float cameraZ)
    {
        if (room.doorOpen || room.doorOpening || room.doorClosing || room.doorBroken || room.doorProgress > 0f) return true;
        // A LIVE lite shows the room past it (FrontRoomsDoorLite). Looking back through one needs a camera that turns.
        if ((ahead || hasControl) && LiteReady(room)) return true;
        // About to unlatch: TickNearbyDoors opens a stream door from 4 m before it to 1 m past it.
        var distance = room.endZ - cameraZ;
        return distance < 4f + PortalWakeMargin && distance > -1f - PortalWakeMargin;
    }

    /// <summary>A door has just unlatched onto <paramref name="room"/>: drawn, its lamps at full, from this frame.</summary>
    void ShowPortal(RoomSlot room)
    {
        if (room == null) return;
        room.portalSeen = true;
        ApplyPortal(room, 0f);
    }

    void ApplyPortal(RoomSlot room, float dt)
    {
        if (room.portalSeen != room.portalDrawn) SetPortalDrawn(room, room.portalSeen);
        // Seen: its lamps are at full now (in the title only the room behind the camera ever fades, and it comes back only
        // at EndStreamAt). Not seen: they fade, so no hum or spill of theirs ever jumps.
        var gain = room.portalSeen ? 1f : Mathf.MoveTowards(room.portalGain, 0f, dt / PortalFadeSeconds);
        if (gain == room.portalGain) return;
        room.portalGain = gain;
        ApplyLampLights(room);
    }

    void SetPortalDrawn(RoomSlot room, bool drawn)
    {
        room.portalDrawn = drawn;
        if (drawn) HoldDetail(room.root);
        // Collected as the room goes out of sight (so pieces added since it was built go too) and given back from the
        // same list, so a part moved out of it meanwhile (EndStreamAt's terminal seal) is drawn again as well.
        if (!drawn) CollectPortalParts(room);
        for (var i = 0; i < room.portalRenderers.Count; i++)
            if (room.portalRenderers[i] != null) room.portalRenderers[i].forceRenderingOff = !drawn;
        for (var i = 0; i < room.portalFixtureSets.Count; i++)
            if (room.portalFixtureSets[i] != null) room.portalFixtureSets[i].enabled = drawn;
    }

    // Door culling x title rooms (title_stream_rooms, FrontRoomsRoomStream.TitleRooms): a family vignette moves between a slot
    // and the bank while its slot is sealed. Joining a slot that is out of sight it is not drawn either and joins the slot's
    // list (so the slot's next SetPortalDrawn gives it back); leaving, it is drawn again (it may carry the forced-off state of
    // the room it left). The list is reused: nothing is allocated after the first call.
    readonly System.Collections.Generic.List<Renderer> titleVignetteRenderers = new System.Collections.Generic.List<Renderer>(512);

    partial void TitleVignetteMoved(RoomSlot room, FrontRoomsTitleVignette vignette, bool attached)
    {
        if (vignette == null || vignette.root == null) return;
        if (attached) HoldDetail(vignette.root);
        var hidden = attached && room != null && !room.portalDrawn;
        vignette.root.GetComponentsInChildren(true, titleVignetteRenderers);
        for (var i = 0; i < titleVignetteRenderers.Count; i++)
            if (titleVignetteRenderers[i] != null) titleVignetteRenderers[i].forceRenderingOff = hidden;
        titleVignetteRenderers.Clear();
        if (hidden) CollectPortalParts(room);
    }

    void CollectPortalParts(RoomSlot room)
    {
        room.portalRenderers.Clear();
        room.portalFixtureSets.Clear();
        if (room.root == null) return;
        room.root.GetComponentsInChildren(true, room.portalRenderers);
        room.root.GetComponentsInChildren(true, room.portalFixtureSets);
    }

    // ------------------------------------------------------------------ no pop-in (game visual, STREAM-LOD, 2026-11-13)
    // Red, 2026-11-13 00:31:47 in this line's chat (verbatim in Documentation/TITLE_SEQUENCE.md, "No pop-in in the stream (2026-11-13)"):
    // in the stream nothing may be drawn only once the camera comes up to it; from afar one already sees the Office's computers and
    // monitors, and at that distance they were replaced by low models, which gave the game away. Every kit's LODGroup was set for
    // the map (the kit importer: LOD1 below 10 % of the screen height, culled below 2-3 %, distances times QualitySettings.lodBias:
    // Ultra 2, the Editor's High 1, phones 1): the Office's CRTs went to LOD1 at 6.7 m and were culled at 22.4 m on Ultra (3.4 m and
    // 11.2 m in the Editor and on phones) in a room first seen from 24 m away, and the outlets and switch plates
    // (FrontRoomsWallFixtureRenderer) lost their screws at 3 m and went at 24 m on Ultra (1.5 m and 12 m). Measured over the Tour
    // (0-102 s): 488 switches and appearances in clear sight on desktop Ultra, 525 on the phone tier. The rooms are 12-24 m, so a
    // stream room and a title vignette keep their detail by this rule:
    //   Hold  (desktop, the Editor, phones and tablets): every LODGroup's levels are re-set so its top level reaches to 0: no switch and
    //         no cull at any distance; its wall fixtures draw LOD0 with no distance cull.
    //   Far   (kept for a device that cannot hold the frame rate): every level hands over FarBias times later than the kit's own and
    //         the last one never culls (the animated cross-fade kept); wall fixtures switch FarBias times later and never cull. At 4 it
    //         still left 231 switches in sight on the phone tier (51 px median at 1179), so it is not the default anywhere.
    //   Today (WebGL players, its own track): the kits' own switches.
    // A room or a vignette takes the rule where it is placed while sealed (Initialize, the recycle in MaintainPool,
    // TitleVignetteMoved), again as it comes into sight (SetPortalDrawn), and the terminal room again for what the handoff adds in sight
    // (EndStreamAt, the station face), so a room or a family added later and a piece spawned since are covered. Each group's own levels
    // are kept and given back when the start door shuts for good (CloseTerminalDoor), so the map and the game after the title draw
    // exactly as before (title_warm L2: a few groups a frame, and only the groups that outlive the rooms behind; BeginReleaseDetail).
    public enum StreamDetail : byte { Today, Hold, Far }

    /// <summary>The stream's detail rule on desktop and in the Editor (Hold; Today = the kits' own switches, for tools' A/B).</summary>
    public static StreamDetail Detail = StreamDetail.Hold;
    /// <summary>The rule on phones and tablets (FrontRoomsHandheld.Active): Hold as well; Far is the fallback if a device drops frames.</summary>
    public static StreamDetail HandheldDetail = StreamDetail.Hold;
    /// <summary>Far: how many times later than the kit's own a level hands over (a lodBias of the stream's own).</summary>
    public static float FarBias = 4f;

    readonly System.Collections.Generic.Dictionary<LODGroup, LOD[]> heldLods = new System.Collections.Generic.Dictionary<LODGroup, LOD[]>(1024);
    readonly System.Collections.Generic.List<FrontRoomsWallFixtureSet> heldFixtures = new System.Collections.Generic.List<FrontRoomsWallFixtureSet>(32);
    readonly System.Collections.Generic.List<LODGroup> holdScratch = new System.Collections.Generic.List<LODGroup>(256);
    readonly System.Collections.Generic.List<FrontRoomsWallFixtureSet> holdFixtureScratch = new System.Collections.Generic.List<FrontRoomsWallFixtureSet>(8);
    bool detailReleased;

    static StreamDetail ActiveDetail
    {
        get
        {
#if UNITY_WEBGL && !UNITY_EDITOR
            return StreamDetail.Today;
#else
            return FrontRoomsHandheld.Active ? HandheldDetail : Detail;
#endif
        }
    }

    /// <summary>Every LODGroup and wall-fixture set under <paramref name="root"/> (inactive ones too) takes the stream's detail rule.
    /// A group already held keeps its levels; only a group met for the first time allocates (its own levels, kept for the release).</summary>
    void HoldDetail(GameObject root)
    {
        if (root == null || detailReleased || !Application.isPlaying) return;
        var mode = ActiveDetail;
        if (mode == StreamDetail.Today) return;
        root.GetComponentsInChildren(true, holdScratch);
        for (var i = 0; i < holdScratch.Count; i++) HoldLods(holdScratch[i], mode);
        holdScratch.Clear();
        root.GetComponentsInChildren(true, holdFixtureScratch);
        var scale = mode == StreamDetail.Hold ? float.PositiveInfinity : Mathf.Max(1f, FarBias);
        for (var i = 0; i < holdFixtureScratch.Count; i++)
        {
            var set = holdFixtureScratch[i];
            if (set == null || set.holdScale == scale) continue;
            set.holdScale = scale;
            if (!heldFixtures.Contains(set)) heldFixtures.Add(set);
        }
        holdFixtureScratch.Clear();
    }

    void HoldLods(LODGroup group, StreamDetail mode)
    {
        if (group == null || heldLods.ContainsKey(group)) return;
        var own = group.GetLODs();
        // The last level that draws anything reaches to 0 (never culled); empty levels after it (an explicit cull) are left out.
        var last = own.Length - 1;
        while (last >= 0 && !Draws(own[last])) last--;
        if (last < 0) return;
        var held = new LOD[last + 1];
        var bias = Mathf.Max(1f, FarBias);
        for (var i = 0; i <= last; i++)
        {
            held[i] = own[i];
            held[i].screenRelativeTransitionHeight = i == last ? 0f
                : mode == StreamDetail.Hold ? (last - i) * 1e-6f
                : own[i].screenRelativeTransitionHeight / bias;
        }
        FrontRoomsLodFade.SetWidths(held);
        heldLods[group] = own;
        group.SetLODs(held);
    }

    static bool Draws(LOD level)
    {
        var renderers = level.renderers;
        if (renderers == null) return false;
        for (var i = 0; i < renderers.Length; i++)
            if (renderers[i] != null) return true;
        return false;
    }

    // title_warm L2 (research/tech_art/40_title_loading.md section 4, row L2): the release at the start door's shut, spread over
    // frames. It used to be one frame: GetLODs + SetLODs on every group the stream ever held (up to about a thousand: the title
    // rooms, the bank's vignettes, the terminal room) and a DestroyImmediate of every vignette lamp's URP data. Now
    // CloseTerminalDoor queues what outlives the rooms behind (BeginReleaseDetail) and the lamps' data (ReleaseTitleLampData),
    // and StepTeardown does a few pieces a call: from Tick while the door swings shut (the game ticks the stream until
    // TerminalDoorShut), then from DisposeOneRoom after the lamps' fade, before any room goes. A queued object destroyed meanwhile
    // is skipped. The lists are reused; per group the release allocates what it always did (GetLODs).
    const int ReleaseGroupsPerStep = 8, ReleaseLightDataPerStep = 4;
    readonly System.Collections.Generic.List<LODGroup> releaseGroups = new System.Collections.Generic.List<LODGroup>(128);
    readonly System.Collections.Generic.List<LOD[]> releaseLevels = new System.Collections.Generic.List<LOD[]>(128);
    readonly System.Collections.Generic.List<UnityEngine.Rendering.Universal.UniversalAdditionalLightData> releaseLightData
        = new System.Collections.Generic.List<UnityEngine.Rendering.Universal.UniversalAdditionalLightData>(32);
    readonly System.Collections.Generic.List<UnityEngine.Rendering.Universal.UniversalAdditionalLightData> releaseLightDataScratch
        = new System.Collections.Generic.List<UnityEngine.Rendering.Universal.UniversalAdditionalLightData>(16);
    int releaseGroupAt, releaseLightDataAt;

    /// <summary>The start door has shut for good (CloseTerminalDoor): every held fixture set takes its own distances at once (a
    /// field each), and every held group that outlives the rooms behind is queued with its own levels for StepTeardown: the
    /// terminal room's (it stays, facing the map, until the game stops the corridor) and any group moved out of the stream since
    /// it was held (it outlives the stream). The groups of the rooms behind and of the bank are dropped, not released:
    /// DisposeOneRoom destroys them with their rooms right after the lamps' fade, so until then they stay held (no level switch
    /// behind the closing door).</summary>
    void BeginReleaseDetail()
    {
        detailReleased = true;
        var terminal = FindSequence(terminalSequence);
        var kept = terminal?.root != null ? terminal.root.transform : null;
        var stream = transform;
        foreach (var pair in heldLods)
        {
            var group = pair.Key;
            if (group == null) continue;
            var t = group.transform;
            if (t.IsChildOf(stream) && (kept == null || !t.IsChildOf(kept))) continue;
            releaseGroups.Add(group);
            releaseLevels.Add(pair.Value);
        }
        heldLods.Clear();
        for (var i = 0; i < heldFixtures.Count; i++)
            if (heldFixtures[i] != null) heldFixtures[i].holdScale = 0f;
        heldFixtures.Clear();
    }

    /// <summary>A few pieces of the queued release a call: up to ReleaseGroupsPerStep groups take their own levels back and up to
    /// ReleaseLightDataPerStep vignette lamps lose their URP data. True while anything is left. Nothing to do before
    /// CloseTerminalDoor.</summary>
    bool StepTeardown()
    {
        // Only real work counts against a step: an entry destroyed meanwhile is passed over without using it up.
        var budget = ReleaseGroupsPerStep;
        while (budget > 0 && releaseGroupAt < releaseGroups.Count)
        {
            var group = releaseGroups[releaseGroupAt];
            var own = releaseLevels[releaseGroupAt];
            releaseGroups[releaseGroupAt] = null;
            releaseLevels[releaseGroupAt] = null;
            releaseGroupAt++;
            if (group == null || own == null) continue;
            // The kit's own heights and fade widths on the renderers the group holds now (a kit may have added one since).
            var now = group.GetLODs();
            for (var i = 0; i < own.Length && i < now.Length; i++) own[i].renderers = now[i].renderers;
            group.SetLODs(own);
            budget--;
        }
        if (releaseGroupAt > 0 && releaseGroupAt >= releaseGroups.Count)
        {
            releaseGroups.Clear();
            releaseLevels.Clear();
            releaseGroupAt = 0;
        }
        budget = ReleaseLightDataPerStep;
        while (budget > 0 && releaseLightDataAt < releaseLightData.Count)
        {
            var data = releaseLightData[releaseLightDataAt];
            releaseLightData[releaseLightDataAt] = null;
            releaseLightDataAt++;
            // Gone already: removed by the game before its Light (the fade's end), or with its GameObject.
            if (data == null) continue;
            DestroyImmediate(data);
            budget--;
        }
        if (releaseLightDataAt > 0 && releaseLightDataAt >= releaseLightData.Count)
        {
            releaseLightData.Clear();
            releaseLightDataAt = 0;
        }
        return releaseGroupAt < releaseGroups.Count || releaseLightDataAt < releaseLightData.Count;
    }

    /// <summary>Initialize: no release left over from an earlier start of this component.</summary>
    void ClearTeardown()
    {
        releaseGroups.Clear();
        releaseLevels.Clear();
        releaseLightData.Clear();
        releaseLightDataScratch.Clear();
        releaseGroupAt = 0;
        releaseLightDataAt = 0;
    }

    void BeginDoorOpening(RoomSlot room)
    {
        if (room == null) return;
        room.doorOpening = true;
        // Natural swing: an opening that leaves a shut frame runs the pair's natural curves (TitleLeafAngle). This is called
        // every frame of an opening; only its first call sees progress 0.
        if (room.doorProgress <= 0f)
        {
            room.doorNatural = true;
            room.doorSettle = 0f;
        }
        // Swinging into the next room, the leaves pass through where its rear
        // seal stands (RearSealOffset; open, they reach 1.23 m past the line):
        // the seal goes as the swing starts, not once it ends, so no frame
        // shows a leaf in it. While the door is shut it still stands. The room
        // is connected and its lamps cued at the end of the swing, as before.
        // (The terminal door's seal is terminalSeal: TickNearbyDoors.)
        if (room.doorSwing > 0f)
        {
            var next = FindSequence(room.sequence + 1);
            if (next != null && next.rearSeal != null && next.rearSeal.activeSelf) next.rearSeal.SetActive(false);
            // Door culling (row 1): the room it opens onto is drawn, its lamps at full, from the frame the latch releases.
            ShowPortal(next);
        }
        if (room.doorSoundPlayed) return;
        room.doorSoundPlayed = true;
        DoorOpeningStarted?.Invoke(room.sequence, new Vector3(centerX, RoomHeight * .42f, room.endZ));
        if (room.doorAudio == null || (doorCreakClip == null && doorLatchClip == null && doorTravelClip == null)) return;
        // Legacy clips only as a fallback when FMOD is not running (AUDIO_CONTRACT rule 3):
        // the sound chat's FMOD door Foley is timed to this door's 0.9 s / 88° motion.
        if (FrontRooms.Audio.FrontRoomsFmod.Ready) return;
        // A very small deterministic pitch variation keeps repeated streamed
        // doors from sounding phase-locked while preserving the same source.
        room.doorAudio.pitch = .97f + Mathf.Abs(room.sequence % 7) * .01f;
        if (doorLatchClip != null) room.doorAudio.PlayOneShot(doorLatchClip, .42f);
        if (doorCreakClip != null) room.doorAudio.PlayOneShot(doorCreakClip, .78f);
        if (doorTravelClip != null) room.doorAudio.PlayOneShot(doorTravelClip, .42f);
    }

    void ApplyDoorPose(RoomSlot room)
    {
        if (BodyDoors && frozen && room.sequence == terminalSequence && bodyPairReady) { ApplyBodyPairPose(room); return; }
        if (room.leftDoor == null || room.rightDoor == null) return;
        // Each leaf at its own angle (TitleLeafAngle): the natural swing, a closing, or the smoothstep.
        var left = TitleLeafAngle(room, -1) * room.doorSwing;
        var right = TitleLeafAngle(room, 1) * room.doorSwing;
        // The leaves turn on the barrels of the face they swing toward.
        SetHingeSide(room, room.doorSwing < 0f ? -1 : 1);
        room.leftDoor.localRotation = Quaternion.Euler(0f, -left, 0f);
        room.rightDoor.localRotation = Quaternion.Euler(0f, right, 0f);
    }

    // ------------------------------------------------------------------ natural swing (game visual, 2026-11-12)
    // Red 18:21:55: the opening was stiff and too precise, with no rebound at the widest angle. The pair is pushed (a 0.16 s
    // raised-cosine push, as if the draft of the glide shoved it), coasts nearly free against its springs (85 % of its speed
    // kept), meets the stops near where the Foley's swing ends (0.78 s, the clock that connects the next room is unchanged:
    // DoorOpenSeconds) at about 110 deg/s, knocks back about 6 deg, taps again (about 2 deg) and rests by 1.4 s
    // (FrontRoomsDoorSwing.StreamStop). The left leaf is the Foley's Lead and leads; the
    // right follows 22-38 ms later with its own push and keep, and neither leaf rests exactly where the other does, so a pair
    // never moves as one. Every room's pair differs a little (its sequence). The stops stay below 88 deg: the construction
    // margin to the side returns is kept and a rebound only ever turns a leaf back toward the opening's centre line.
    // Animator's pass (2026-12-05): the carry brakes progressively into the stops (FrontRoomsDoorSwing.Carry), keeping 70 % of its
    // speed there (85 % before), and the leaves float off their stops on the hinges' damped springs (StreamStop): about 6 deg,
    // a second float of about 2, home softly; the stops' clock (StreamContactSeconds) is unchanged.
    const float DoorOpenDegrees = 88f, StreamContactSeconds = .78f, StreamPushSeconds = .16f, StreamKeep = .70f;

    /// <summary>The natural swing on (default). Off: today's smoothstep for every opening and closing, exactly (tools' A/B).</summary>
    public static bool NaturalDoorSwing = true;

    /// <summary>The angle (degrees, unsigned) a stream leaf shows now: leaf -1 left, +1 right.</summary>
    float TitleLeafAngle(RoomSlot room, int leaf)
    {
        var p = Mathf.Clamp01(room.doorProgress);
        if (p <= 0f) return 0f;
        if (room.doorClosing && room.closeFromProgress > 0f && NaturalDoorSwing)
        {
            var from = leaf < 0 ? room.closeFromLeft : room.closeFromRight;
            // The DA spring hinges take the pair home: from rest, quicker on the way, into the frame with a little speed.
            return from * FrontRoomsDoorSwing.ShutShare(Mathf.Clamp01(p / room.closeFromProgress), .35f);
        }
        if (room.doorNatural && NaturalDoorSwing)
        {
            var t = p < 1f ? p * DoorOpenSeconds : DoorOpenSeconds + room.doorSettle;
            var model = StreamLeafModel(room.sequence, leaf);
            return FrontRoomsDoorSwing.OpenAngle(model, t - StreamLeafDelay(room.sequence, leaf), out _);
        }
        // An instant or part-way opening: today's smoothstep to 88 deg.
        return DoorOpenDegrees * p * p * (3f - 2f * p);
    }

    // A stable 0..1 per room sequence and salt (no Random: the same room swings the same way in every run).
    static float StreamHash01(int sequence, int salt)
    {
        unchecked
        {
            var h = (uint)(sequence * 73856093) ^ (uint)(salt * 19349663);
            h ^= h >> 13;
            h *= 0x5bd1e995u;
            h ^= h >> 15;
            return (h & 0xffffu) / 65535f;
        }
    }

    static FrontRoomsDoorSwing.Open StreamLeafModel(int sequence, int leaf)
    {
        var a = StreamHash01(sequence, leaf < 0 ? 11 : 29);
        var b = StreamHash01(sequence, leaf < 0 ? 37 : 53);
        var model = new FrontRoomsDoorSwing.Open
        {
            from = 0f,
            stop = DoorOpenDegrees - (leaf < 0 ? .2f : .5f) - .4f * a,
            push = StreamPushSeconds + (leaf < 0 ? 0f : .015f),
            keep = StreamKeep - (leaf < 0 ? 0f : .05f) + .08f * (b - .5f),
            stopping = FrontRoomsDoorSwing.StreamStop
        };
        var contact = StreamContactSeconds + (leaf < 0 ? 0f : .02f) + .04f * (a - .5f);
        model.launch = FrontRoomsDoorSwing.LaunchFor(0f, model.stop, model.push, model.keep, contact);
        return model;
    }

    static float StreamLeafDelay(int sequence, int leaf) => leaf < 0 ? 0f : .022f + .016f * StreamHash01(sequence, 71);

    // Seconds past DoorOpenSeconds until both leaves of this room's pair rest on their stops.
    static float StreamSettleSeconds(int sequence)
    {
        var left = FrontRoomsDoorSwing.OpenSeconds(StreamLeafModel(sequence, -1));
        var right = StreamLeafDelay(sequence, 1) + FrontRoomsDoorSwing.OpenSeconds(StreamLeafModel(sequence, 1));
        return Mathf.Max(0f, Mathf.Max(left, right) - DoorOpenSeconds) + .05f;
    }

    GameObject Box(Transform parent, string name, Vector3 localPosition, Vector3 scale, Material material)
    {
        var box = new GameObject(name);
        box.name = name;
        box.transform.SetParent(parent, false);
        box.transform.localPosition = localPosition;
        box.transform.localScale = Vector3.one;
        var meshFilter = box.AddComponent<MeshFilter>();
        var meshRenderer = box.AddComponent<MeshRenderer>();
        // Every box is planar. The bevelled box's front cap is a fan around one
        // centre vertex with smoothed normals, which shaded large flat faces
        // (cubicle panels, desks) with a visible diagonal X under URP lighting.
        meshFilter.sharedMesh = FrontRoomsFilmMesh.GetPlanarBox(scale);
        meshRenderer.sharedMaterial = material;
        var collider = box.AddComponent<BoxCollider>();
        collider.size = scale;
        return box;
    }

    GameObject InteriorReveal(Transform parent, string name, Vector3 localPosition, Vector2 size, Material material, bool faceBack)
    {
        var reveal = new GameObject(name);
        reveal.transform.SetParent(parent, false);
        reveal.transform.localPosition = localPosition;
        var meshFilter = reveal.AddComponent<MeshFilter>();
        var meshRenderer = reveal.AddComponent<MeshRenderer>();
        var hx = size.x * .5f;
        var hy = size.y * .5f;
        var mesh = new Mesh { name = "Doorway interior reveal" };
        mesh.SetVertices(faceBack
            ? new[]
            {
                new Vector3(hx, -hy, 0f), new Vector3(-hx, -hy, 0f),
                new Vector3(-hx, hy, 0f), new Vector3(hx, hy, 0f)
            }
            : new[]
            {
                new Vector3(-hx, -hy, 0f), new Vector3(hx, -hy, 0f),
                new Vector3(hx, hy, 0f), new Vector3(-hx, hy, 0f)
            });
        var normal = faceBack ? Vector3.back : Vector3.forward;
        mesh.SetNormals(new[] { normal, normal, normal, normal });
        mesh.SetUVs(0, new[]
        {
            new Vector2(0f, 0f), new Vector2(size.x, 0f),
            new Vector2(size.x, size.y), new Vector2(0f, size.y)
        });
        mesh.SetTriangles(new[] { 0, 1, 2, 0, 2, 3 }, 0);
        mesh.RecalculateBounds();
        meshRenderer.sharedMaterial = material;
        meshRenderer.receiveShadows = false;
        meshRenderer.shadowCastingMode = UnityEngine.Rendering.ShadowCastingMode.Off;
        meshFilter.sharedMesh = mesh;
        return reveal;
    }

    /// <summary>
    /// Emission gain of the Run room's hanging signs (FrontRoomsExitSign.EmissionGain; the light and
    /// Level are never gained). The letters stay in the grade's mid-tones, where the red primary
    /// reads deepest; they out-read the ceiling because the red light no longer reaches it
    /// (RunExitSignSpotAngle), not because they glow harder (research/exit_sign/60_fix1.md).
    /// The Exit room's wall sign keeps 1.
    /// </summary>
    public const float RunExitSignEmissionGain = 1f;

    /// <summary>
    /// Cone of the Run sign's red light, a spot pointing straight down (exit_sign_fix1, critic
    /// issue 1). It sends nothing up: the ceiling round the canopy keeps only the room's ambient, so
    /// the lit letters out-read it (raw letters 4.3-5.7x the 0.5 m ceiling ring, was 0.6x), the sign
    /// casts no dark copy of itself on the ceiling and its underside no longer glows. The troffers'
    /// 162-degree cone with a 140-degree core keeps the floor pool at the point light's level; the
    /// walls lose the red above about 1.6 m. One spot shadow map instead of a point light's six.
    /// </summary>
    const float RunExitSignSpotAngle = 162f, RunExitSignSpotInner = 140f;

    /// <summary>
    /// A double-faced hanging EXIT sign (Kit_ExitSign_Hanging, no colliders) from the
    /// ceiling at <paramref name="z"/>, its faces down the corridor, with the red light
    /// at its glow anchor (1.96 m, where the code-built sign had it) driven by the sign's Level.
    /// The light is built even if the model is missing, so the level keeps its red source.
    /// </summary>
    FrontRoomsExitSign BuildHangingExitSign(Transform parent, float z, string label)
    {
        const string asset = "Kit_ExitSign_Hanging";
        var position = new Vector3(0f, RoomHeight, z);
        var sign = FrontRoomsKitLibrary.Spawn(asset, parent, position, 0f, null, false, label);
        if (sign == null)
        {
            sign = new GameObject(label);
            sign.transform.SetParent(parent, false);
            sign.transform.localPosition = position;
        }
        var info = FrontRoomsKitLibrary.GetInfo(asset);
        var glow = info != null && info.TryAnchor("glow", out var anchor) ? anchor : new Vector3(0f, 1.96f - RoomHeight, 0f);
        var red = new GameObject("run exit sign light").AddComponent<Light>();
        UnityEngine.Rendering.Universal.LightExtensions.GetUniversalAdditionalLightData(red).softShadowQuality = UnityEngine.Rendering.Universal.SoftShadowQuality.Low;   // row 16 option D, as the troffers
        red.transform.SetParent(sign.transform, false);
        red.transform.localPosition = glow;
        red.transform.localRotation = Quaternion.Euler(90f, 0f, 0f);
        red.type = LightType.Spot;
        red.spotAngle = RunExitSignSpotAngle;
        red.innerSpotAngle = RunExitSignSpotInner;
        red.color = new Color(1f, .10f, .06f);
        red.intensity = 3.6f;
        red.range = 9.5f;
        red.shadows = LightShadows.Soft;
        red.shadowStrength = 1f;   // a wall stops it (at .85 15 % passed: Lighting's V2 / W4)
        return AttachExitSign(sign, red, 3.6f, RunExitSignEmissionGain);
    }

    /// <summary>
    /// A wall EXIT sign (Kit_ExitSign, no colliders) on the far door's header, centred on
    /// the 2.4 m opening, its back on the head casing's room face (stream_door_frame), facing -Z:
    /// bottom 2.674 m, top 2.886 m, clear of the 2.657 m leaves. No light of its own (spec §8.6: spill off).
    /// </summary>
    FrontRoomsExitSign BuildDoorExitSign(Transform parent, string label)
    {
        var position = new Vector3(0f, RoomHeight - DoorHeaderHeight + .014f, RoomLength - DoorWallDepth * .5f - DoorCasingProud - .001f);
        var sign = FrontRoomsKitLibrary.Spawn("Kit_ExitSign", parent, position, 180f, null, false, label);
        return sign == null ? null : AttachExitSign(sign, null, 0f);
    }

    static FrontRoomsExitSign AttachExitSign(GameObject sign, Light light, float lightBase, float emissionGain = 1f)
    {
        var driver = sign.GetComponent<FrontRoomsExitSign>();
        if (driver == null) driver = sign.AddComponent<FrontRoomsExitSign>();
        driver.SelfTick = false;
        driver.EmissionGain = emissionGain;
        driver.Configure(0u, FrontRoomsExitSign.Temperament.Lit, light, lightBase);
        return driver;
    }

    static Mesh cylinderMesh;

    GameObject Cylinder(Transform parent, string name, Vector3 localPosition, Vector3 scale, Material material, Vector3 eulerAngles)
    {
        // Built-in cylinder mesh without CreatePrimitive: CreatePrimitive adds a CapsuleCollider,
        // which WebGL's engine-code stripping removes ("Can't add component ... CapsuleCollider").
        // These are decorative (handle bars, kick details), so no collider is wanted anyway.
        var cylinder = new GameObject(name, typeof(MeshFilter), typeof(MeshRenderer));
        if (cylinderMesh == null) cylinderMesh = Resources.GetBuiltinResource<Mesh>("Cylinder.fbx");
        cylinder.GetComponent<MeshFilter>().sharedMesh = cylinderMesh;
        cylinder.transform.SetParent(parent, false);
        cylinder.transform.localPosition = localPosition;
        cylinder.transform.localScale = scale;
        cylinder.transform.localRotation = Quaternion.Euler(eulerAngles);
        var renderer = cylinder.GetComponent<Renderer>();
        if (renderer != null) renderer.sharedMaterial = material;
        return cylinder;
    }
}
