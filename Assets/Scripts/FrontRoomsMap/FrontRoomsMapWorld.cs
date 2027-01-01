using System;
using System.Collections;
using System.Collections.Generic;
using System.Reflection;
using FrontRooms.Map;
using Unity.Jobs;
using UnityEngine;
using UnityEngine.Rendering;

/// <summary>
/// Builds the generated Level 0 map as geometry around the player. The main
/// game creates it embedded (CreateEmbedded, then Begin) after the title's
/// noclip; FrontRoomsMapTest.unity runs it standalone with its own walker.
/// It keeps the chunks within buildRadius built (one new chunk per frame,
/// nearest first) and drops the rest; a chunk the player comes back to after
/// shiftAfterSeconds is rebuilt with a shifted interior. Every fixture runs its
/// own flicker. Office rooms and large halls are furnished through
/// FrontRoomsOfficeKit and FrontRoomsFurniturePile when those exist.
/// C22 (floors): a run keeps one map. Each floor leaves its EXIT's cell to
/// the stairwell (SetExitArea), and NextFloor reseeds the same map in place
/// for the floor below.
/// </summary>
public sealed partial class FrontRoomsMapWorld : MonoBehaviour
{
    // Sizes come from the modular unit spec (FrontRoomsModuleUnits.cs).
    const float WallThickness = ModuleUnits.WallThickness;
    const int BlockCells = 2;
    const float DoorWidth = ModuleUnits.DoorWidth, DoorHeight = ModuleUnits.DoorHeight;
    const float WindowWidth = ModuleUnits.WindowWidth, WindowSill = ModuleUnits.WindowSill, WindowTop = ModuleUnits.WindowTop;
    // Mesh-UV repeats. Only the fallback materials read them: the surface
    // materials are world-projected and use their own tile sizes.
    const float WallpaperRepeat = 1.2f, CarpetRepeat = 1.5f, CeilingRepeat = 1.2f;

    [SerializeField, Tooltip("The level's numbers (Assets/Levels). Empty: the code defaults.")] FrontRoomsLevelProfile profile;
    [SerializeField, Tooltip("Pick a new seed every time Play starts (standalone test scene only).")] bool randomSeedOnPlay = false;
    [SerializeField, Tooltip("On: the test scene, which spawns its own walker and sets fog. The main game creates the map embedded instead.")] bool standalone = true;

    // Working copies of the profile, taken when the map starts, so the asset
    // is never changed by a run.
    MapSettings settings;
    // Run! (L7): the profile's rules (null with runRooms off: no planner, today's map), the Run finish's materials, the
    // run's first send seen (A40; kept through NextFloor), the rooms announced built, and the M8 member hook this map set.
    FrontRoomsRunRules runRules;
    ThemeMaterials runSkin;
    bool runRoomsOpen;
    // Run! rethink (71 s.9, card 2): the run's deck and the floor its planner plans; both kept through NextFloor, which counts
    // the floor down (1 = LEVEL 0), as the game does.
    FrontRoomsRunDeck runDeck;
    int runFloor = 1;
    readonly HashSet<int> runBuilt = new HashSet<int>();
    readonly List<FrontRoomsRunRoom> runScratch = new List<FrontRoomsRunRoom>();
    Func<Door, FrontRoomsDoorMember?> runMemberHook;
    // C13 (V7a): the profile's foil rules (null with foil off: no planner, today's map and game), the foiled windows tripped
    // this floor (by edge), the auto Relay entries' scratch and memo, and whether the floor began with a start area
    // (SetStartArea; ClearStartArea gives its cells back to the map, the device rules keep it for the floor).
    FrontRoomsFoilRules foilRules;
    readonly HashSet<long> trippedFoils = new HashSet<long>();
    readonly List<MapChunk> autoEntryChunks = new List<MapChunk>();
    readonly List<FrontRoomsAutoEntries.Entry> autoEntries = new List<FrontRoomsAutoEntries.Entry>();
    int autoEntriesRevision = -1;
    bool autoEntriesStartArea, floorStartArea;
    // C16 (V7b): the profile's alarm-door rules (null with alarmDoor off: no planner, today's map and game), the alarm doors
    // tripped this floor (by edge), and the doors tools marked as alarm doors (the door-shot rows; empty in play).
    FrontRoomsAlarmDoorRules alarmRules;
    readonly HashSet<long> trippedAlarmDoors = new HashSet<long>();
    readonly HashSet<long> toolAlarmDoors = new HashSet<long>();
    List<RoomModuleData> moduleLibrary;
    int buildRadius, chunksPerFrame;
    float shiftAfterSeconds, lightRadius, shadowRadius, pileChance;
    bool doorsNeedKeys, dressOffices, sashPry;
    // The profile's tier table itself (not a copy): edits to it reach chunks built afterwards.
    FrontRoomsTierRules tierRules;
    // A world never configured from a profile (edit-mode tool worlds) reads these defaults; one instance, not one a lamp.
    static readonly FrontRoomsTierRules DefaultTierRules = new FrontRoomsTierRules();

    public FrontRoomsMapCache Cache { get; private set; }

    /// <summary>
    /// The run's difficulty tier given to chunks generated from now on (1 = base):
    /// their module tier and Auto lamp odds. Chunks already generated keep theirs,
    /// so a rebuild is identical, and a revisit shift keeps the tier of the
    /// chunk's first generation (D6; V1, 2026-10-29: Cache.TierOf). Each zone
    /// keeps the tier the cache first met it at (Cache.ZoneTier).
    /// </summary>
    public int GenerationTier
    {
        get => Cache != null ? Cache.Tier : 1;
        set { if (Cache != null) Cache.Tier = Mathf.Max(1, value); }
    }
    public Transform Player => player;
    public int ShiftedChunks { get; private set; }
    /// <summary>
    /// A chunk's revisit shift: raised right after the cache shifted it (Cache.RevisionOf moved on) and the map's own bookkeeping
    /// for it, at both sites (Stream, before the chunk is built again; ShiftDueChunks, unbuilt). A97 item 6's territory lamps
    /// release that chunk's circuits on it (50_lamp_territory.md 2.5). Handlers are called one at a time; one that throws is
    /// logged (Debug.LogException) and never breaks the stream, the shift's bookkeeping or the other handlers.
    /// </summary>
    public event Action<GridCoord> ChunkShifted;
    public int KeysHeld => keysHeld.Count;
    /// <summary>The assigned profile, or the code defaults.</summary>
    public FrontRoomsLevelProfile Profile
    {
        get => profile != null ? profile : FrontRoomsLevelProfile.Default;
        set => profile = value;
    }
    public int Seed => settings != null ? settings.seed : Profile.generation.seed;
    /// <summary>C12's content flag, this run's copy of the profile's sashPry (the asset is never changed): plain windows have a sash latch, and the Relay takes its frame step.</summary>
    public bool SashPry => sashPry;
    public int BuiltChunkCount => built.Count;
    public int BuildRadius => settings != null ? buildRadius : Mathf.Max(1, Profile.buildRadius);
    public Color FogColor => FrontRoomsLook.FogColor;
    /// <summary>Topology revision for level-design path fields; streaming and edge-state changes advance it.</summary>
    public int PassageRevision { get; private set; }
    /// <summary>Camera far plane: just short of the first chunk that may not be built yet.</summary>
    public float SightDistance => BuildRadius * MapGrid.ChunkSize - 2f;

    /// <summary>
    /// A door's leaf started to move (opened or shut by the player): a noise at the door. An open raises it after the lever, when the leaf leaves the frame.
    /// V5: LastSwingKind and LastSwingDoor say which verb and which door while it is raised (DoorSwingStarted follows with both).
    /// </summary>
    public event Action<Vector3> DoorMoved;
    /// <summary>The player broke a window: the loudest noise in the game.</summary>
    public event Action<Vector3> GlassBroken;
    /// <summary>The Relay broke a door down.</summary>
    public event Action<Vector3> DoorBroken;
    /// <summary>
    /// The Relay broke a door down: the door, where the Relay stood, and true
    /// when it stood on the side the leaf swung into (the leaf came toward it)
    /// rather than the other (it burst the leaf away). Raised right after
    /// DoorBroken. Since A12 a shut leaf is always burst away from the Relay,
    /// so true only for a leaf caught partly open on the Relay's side.
    /// </summary>
    public event Action<Door, Vector3, bool> DoorBrokenFrom;
    /// <summary>
    /// A pull: the player shuts a door standing in the leaf's way, on the side
    /// it is open to. The door, and a clear standing point on the floor on the
    /// latch side, out of the leaf's sweep and inside the door's keep-clear
    /// strip. Raised as the leaf starts back, and only when the shut would meet
    /// the body (a player already clear is not moved), for the game to step the
    /// player there. A leaf that meets a body stops on it. Opens never pull
    /// (A12, Red 2026-10-22: a leaf always opens away from its opener).
    /// </summary>
    public event Action<Door, Vector3> DoorPulled;
    /// <summary>A shut leaf landed in its frame and latched (the end of a shut swing): the door, at its centre.</summary>
    public event Action<Door, Vector3> DoorLatched;
    /// <summary>
    /// The lever: the moment a door is opened (Use, TryOpenDoor, a key turn's release), before
    /// the latch frees and the leaf moves (DoorMoved, Open.SwingStart later; opens never pull since A12). Carries
    /// the lock and handle point on the opener's side, so the handle and latch sound land before the swing.
    /// Not raised when the latch is already drawn (the push-side unlock: its knob beat was the handle).
    /// </summary>
    public event Action<Door, Vector3> DoorHandleTurned;
    /// <summary>
    /// Every open, where DoorHandleTurned is raised (also when a drawn latch leaves it out): the door,
    /// what opened it, and whether the latch was already drawn (no lever wait, no DoorHandleTurned). Lets
    /// the sound skip its own handle on an unlock's open, and the game give an unlock's swing its own
    /// Relay radius once that is decided (RELAY_PURSUIT_REDESIGN §6). DoorMoved's 14 m noise is unchanged.
    /// V5: the open's verb is the door's swingKind (and LastSwingKind) while it is raised: Ease, Barge, Unlock or Relay.
    /// </summary>
    public event Action<Door, DoorOpenSource, bool> DoorOpenBegan;
    /// <summary>
    /// V5 (RELAY 10, step V5; for the sound's door verbs): a leaf started to move, raised right after every DoorMoved, with the
    /// door and its verb (the door's swingKind): an open as the leaf leaves the frame (after the lever), a shut at once.
    /// Barge and Slam swing in FrontRoomsShotTimings.FastSwing.SwingSeconds; Ease, Unlock and World in Open.SwingSeconds.
    /// The Relay's OPEN, push and break raise no DoorMoved, so none of this. Nothing in the game subscribes to it.
    /// </summary>
    public event Action<Door, DoorSwingKind> DoorSwingStarted;
    /// <summary>
    /// V5: the verb of the last door move the map started (OpenDoor, ShutDoor, OpenAjar), set just before DoorOpenBegan,
    /// DoorMoved and DoorSwingStarted are raised, so a DoorMoved handler (it carries only a point) can read it. Ease until one.
    /// </summary>
    public DoorSwingKind LastSwingKind { get; private set; }
    /// <summary>V5: the door LastSwingKind belongs to (null until a door has moved).</summary>
    public Door LastSwingDoor { get; private set; }
    /// <summary>
    /// V5 (RELAY 10's fast test, the game's: sprinting, or within 0.5 s of the last sprint frame): while true the player's
    /// open (Use, TryOpenDoor) is a BARGE and their shut (Use) a SLAM, both in FastSwing.SwingSeconds; false (default):
    /// EASE, Open.SwingSeconds, as before. Only FRONTROOMS_RELAY_V2's game sets it (every frame of map play); tests may.
    /// </summary>
    public bool PlayerFast { get; set; }
    /// <summary>
    /// V5 (RELAY 10's swing lock: "a door can be swung again only once its swing has finished"): while true, Use and
    /// TryOpenDoor do nothing on a door whose player swing (Ease, Barge, Slam, the Unlock's open) is still running
    /// (IsSwingLocked); a leaf come to rest on a body is free again. False (default): as before (an E mid-swing turns it
    /// back). Only FRONTROOMS_RELAY_V2's game sets it (at the run's start); tests may.
    /// </summary>
    public bool SwingLock { get; set; }
    /// <summary>
    /// The player picked up a zone key, once per zone. On the instant path (no key presenter, or one that
    /// shows no model: shipped play today) in the same call as KeyPickupStarted, at contact; when a presenter
    /// shows the key, at its arrival beat (KeyArrived, KeyPickup.Arrive after contact). The floor key (M3) is
    /// named FloorKeyZone here and in KeyPickupStarted, with StationKeyTaken raised between the two.
    /// </summary>
    public event Action<GridCoord> KeyTaken;
    /// <summary>
    /// The player reached a zone key (walked onto it, or E on it with KeyPickupNeedsE): the zone, and the
    /// key's world position at contact. Raised on every pickup, just before KeyTaken on the instant path.
    /// The key is held from here (HasKeyFor), whatever its presentation does.
    /// </summary>
    public event Action<GridCoord, Vector3> KeyPickupStarted;

    /// <summary>
    /// Who shows a picked-up key (the game's FrontRoomsDoorShot.BeginKeyPickup): the zone and the key's
    /// object. True: it takes the object over (the map moves it to its own root, so a chunk drop or rebuild
    /// cannot kill it) and calls KeyArrived when the key reaches the held pose. Null (tests, tools, the
    /// walker) or false (no model to show): the instant path, the object gone and KeyTaken at contact.
    /// </summary>
    public Func<GridCoord, Transform, bool> KeyPresenter { get; set; }

    /// <summary>
    /// Look+E keys (plan §3.3, built and off; later a profile bool): keys spawned while it is on carry a
    /// trigger the game's key query finds (KeyOnRay), Describe says "E  ·  TAKE KEY", Use takes them, and
    /// walking over them does not. No gameplay query sees a trigger (they all pass
    /// QueryTriggerInteraction.Ignore) and a trigger never blocks a body. Off: no collider on any key.
    /// </summary>
    public bool KeyPickupNeedsE { get; set; }

    /// <summary>
    /// Editor and dev only: with no key model, the presenter shows the cube key itself, shrunk to
    /// KeyPlaceholderSize, travelling to the held pose (timing captures). Off in shipped play, so a pickup
    /// stays instant; the game sets it at run start from FrontRooms/Map/Show placeholder key (never for the
    /// autopilot, whose door scenario turns it on for one case).
    /// </summary>
    public static bool ShowPlaceholderKey { get; set; }

    /// <summary>The placeholder key's size while presented (m): a real key's envelope, the cube shrunk to it over the travel.</summary>
    public static readonly Vector3 KeyPlaceholderSize = new Vector3(.065f, .022f, .004f);
    /// <summary>Every frame E is held on glass: the window's position and how far it is to breaking (0-1).</summary>
    public event Action<Vector3, float> GlassHold;
    /// <summary>E was let go before the glass broke (or, in tap mode, a tap's credit ran out). The progress is kept either way.</summary>
    public event Action<Vector3> GlassHoldReleased;
    /// <summary>
    /// The glass break (visual chat's plan §4.4, Red 2026-10-03). E went down on
    /// a pane: the window, the impact (the base-eye hit, kept 0.2 m inside the
    /// exposed glass; fixed once the pane has cracked) and the break's seed.
    /// </summary>
    public event Action<Window, Vector3, int> GlassHoldStarted;
    /// <summary>Every frame E is held on glass, with the window (GlassHold, kept for the sound layer, carries only its position).</summary>
    public event Action<Window, float> WindowHeld;
    /// <summary>The pane cracked further: stage 1 at 0.35, 2 at 0.70 of the hold. Once each; a resumed hold never replays one.</summary>
    public event Action<Window, int> GlassCracked;
    /// <summary>The pane gave (with GlassBroken): the window, the impact, and the strike's impulse on the pieces (base-eye forward at E-down × 3 m/s).</summary>
    public event Action<Window, Vector3, Vector3> WindowShattered;
    /// <summary>C12 (RELAY 10): every frame E is held on a sash latch: the window and how far the sash is from giving (0-1). Never a GlassHold.</summary>
    public event Action<Window, float> SashPryProgress;
    /// <summary>E let go of a latch before the sash gave (or, in tap mode, a tap's credit ran out). The progress is kept either way.</summary>
    public event Action<Window> SashPryReleased;
    /// <summary>The sash gave: the window is open for good, pane and latch gone from play. The game makes its 8 m noise from this; never GlassBroken.</summary>
    public event Action<Window> SashPried;
    /// <summary>A window was built (broken ones too, with no pane): its break record, to restore the glass.</summary>
    public event Action<Window, GlassBreakRecord> WindowBuilt;
    /// <summary>A built window goes (its chunk dropped or rebuilt): clean up what hangs on its root.</summary>
    public event Action<Window> WindowReleased;
    /// <summary>The player tried a door that needs this zone's key (at the door's centre). Not raised again for a try within Rattle.Duration of the last.</summary>
    public event Action<Vector3> DoorLocked;
    /// <summary>The same try as DoorLocked, right after it: the door, and the lock point on the trier's face (LockPoint).</summary>
    public event Action<Door, Vector3> DoorRattled;
    /// <summary>
    /// A door with no Door record that does not open by default (a registered locked door: RegisterLockedDoor; Red 2026-11-12
    /// 18:18 / 18:46, "任何默认打不开的门") was tried, by USE or by the body, and the Relay hears it: the lock point on the trier's
    /// face. Raised by RattleLockedDoor right after DoorLocked (which brings the camera's two jolts, the sound line's locked
    /// rattle and the phone's two ticks), as DoorRattled follows DoorLocked for a map door; never for a map door, never with a
    /// null Door. The game gives it the Relay's noise at the lock (OnDoorRattled's Relay steps, no EXIT stats).
    /// </summary>
    public event Action<Vector3> LockedDoorRattled;
    /// <summary>
    /// A held key unlocked a locked door (doors need keys), once per door, for
    /// good from both sides: the door, the zone whose key opened it, and the
    /// keyhole on the opener's face (LockPose). With a key-turn owner (the
    /// game's door shot) it is raised at the shot's commit (Unlock.Commit,
    /// 0.86 s), never for a turn cancelled before it, and the open comes after
    /// (ReleaseKeyTurn). Without one (the walker, tools, TryOpenDoor) the
    /// door unlocks and opens in the same call.
    /// </summary>
    public event Action<Door, GridCoord, Vector3> DoorUnlocked;
    /// <summary>
    /// E on a broken door (Use answered Broken): the door and where the player stands. For the HUD's
    /// won't-shut reaction and a hanging-leaf Foley; never a Relay noise (RELAY §10, broken doors).
    /// Not raised again for a try within BrokenDoor.Duration of the last.
    /// </summary>
    public event Action<Door, Vector3> DoorBrokenTried;

    /// <summary>What E on something did (Use's answer). Broken: a broken door, which nothing opens or shuts again (Red, 2026-10-14).</summary>
    public enum UseResult { None, Opened, Shut, Rattled, KeyTurn, KeyTaken, Broken }

    /// <summary>
    /// What the crosshair is on (Kind), so the HUD and the touch layer key their states on a kind, never
    /// on the prompt string (crosshair grammar H1, research/computer_ui/30_crosshair_grammar.md §7).
    /// Append only. Open / Shut: a door E opens or shuts. Locked / LockedHaveKey: a shut door that needs
    /// a key, without or with it. Broken: a broken door (it has no prompt). Glass / GlassTap: a pane,
    /// held or tapped (Tap to break). TakeKey: a look+E key. Read / Examine: EXAMINE's aim registry.
    /// Pry: a plain window's sash latch, held or tapped (C12). PryAlarmed: a foiled window's latch (V7a).
    /// AlarmDoor: a shut alarm push-bar door that needs no key and has not tripped this floor (C16, V7b): E opens it and trips it.
    /// </summary>
    public enum AimKind { None, Open, Shut, Locked, LockedHaveKey, Broken, Glass, GlassTap, TakeKey, Read, Examine, Pry, PryAlarmed, AlarmDoor }

    /// <summary>
    /// What opened a door (DoorOpenBegan). Append only. Relay: Relay v2's OPEN (OpenAjar), never a noise to the
    /// Relay or the director (source Relay); nothing raises it until FRONTROOMS_RELAY_V2.
    /// </summary>
    public enum DoorOpenSource { Use, Tools, Unlock, Relay, Body }

    /// <summary>
    /// V5 (RELAY 10): the verb that moved a door's leaf last (Door.swingKind, LastSwingKind, DoorSwingStarted). Append only.
    /// Ease: the player's open or shut while not fast (Open.SwingSeconds). Barge: the player's open while fast (PlayerFast;
    /// FastSwing.SwingSeconds). Slam: the player's shut while fast (FastSwing.SwingSeconds; its latch is the slam's frame
    /// bang). Unlock: the open after a key turn (DoorOpenSource.Unlock). Relay: the Relay's OPEN, push, settle and break
    /// (no DoorMoved). World: the map's own move (the EXIT's seal shuts it). TryOpenDoor (tools standing in for the player's
    /// E) is Ease or Barge. Without FRONTROOMS_RELAY_V2 nothing sets PlayerFast, so a player's move is always Ease.
    /// </summary>
    public enum DoorSwingKind { Ease, Barge, Slam, Unlock, Relay, World }

    /// <summary>
    /// The key turn's owner (the game's FrontRoomsDoorShot). While it is set, E on a keyable door
    /// holds the door for the unlock shot (Use returns KeyTurn) and the owner drives the commit and
    /// the release; it must call RefreshKeyTurn every tick, or the watchdog resolves the hold. Null
    /// (the walker, the Level Designer preview, tools, tests): a keyable door unlocks and opens at once.
    /// </summary>
    public object KeyTurnOwner { get; set; }

    /// <summary>
    /// The game is paused (or the run is over): door motion, leaf jolts and the key-turn watchdog
    /// freeze with it, so nothing swings (or sounds, FrontRoomsDoorSound reads the hinge) under
    /// the pause card. The Level Designer preview has no game and leaves it false.
    /// </summary>
    public bool DoorsPaused { get; set; }

    // ---------- Doors: double-acting (A12, Red 2026-10-22) ----------
    // A leaf swings both ways (no stops) and always away from whoever moves it:
    // from the frame it goes to the far side of its opener, and a leaf out of
    // the frame goes on away from them (further open, or back through the
    // frame when they stand ahead of it). It stays where it is left and
    // latches when shut. The side it went to is kept by edge (doorSides) for
    // rebuilds. The beats come from FrontRoomsShotTimings (Open, Rattle,
    // DoorBreak); these are the map's own.

    /// <summary>The old single-acting pull's extra wait after the lever. No open waits for it since A12 (opens never pull); kept for readers of the constant.</summary>
    public const float DoorPullBeatSeconds = .25f;
    /// <summary>
    /// The game's pull step (a shut from the leaf's side, DoorPulled): the
    /// player walks to the clear spot at PullStepSpeed (m/s) for at most
    /// PullStepSeconds. A spot further than PullStepSpeed × PullStepSeconds is
    /// not stepped to.
    /// </summary>
    public const float PullStepSeconds = .35f, PullStepSpeed = 4f;
    /// <summary>A built door is a way through (PassageBetween Open) from this leaf angle: the opening left beside the leaf is 0.64 m, so a 0.6 m body fits.</summary>
    public const float DoorPassableDegrees = 70f;
    /// <summary>The Relay's break throws the leaf this far, past the 95° stop, before it bounces back to DoorBreak.BounceRestDeg.</summary>
    public const float DoorBreakThrowDegrees = 105f;
    /// <summary>M4 (door break): a dressed double-acting leaf's throw ends here: past it the leaf's face runs into the casing's reveal arris (2 mm clear at 95.4°, 17 mm into it at 105°; pivot Z 0.036, 44 mm leaf, arris X 0.105). The cube leaf (EXIT, WebGL) has no casing to meet and keeps DoorBreakThrowDegrees.</summary>
    public const float DoorBreakStopDegreesDA = 95.4f;
    /// <summary>The bounce from the throw to rest, after DoorBreak.ThrowSeconds. The hunter waits for both before walking on.</summary>
    public const float DoorBreakBounceSeconds = .18f;
    /// <summary>The most a hinge turns in one frame, whatever the frame time (FrontRoomsDoorSound reads a jump over 45° as a recycle snap).</summary>
    public const float DoorMaxStepDegrees = 40f;

    /// <summary>
    /// Relay v2's OPEN leaves a door this far open (RELAY 5, 10; Ajar 30 deg, decided 2026-10-08): short of
    /// DoorPassableDegrees, so no body passes, and it costs AjarOpening in the path field.
    /// </summary>
    public const float AjarDegrees = 30f;
    /// <summary>Relay v2's OPEN: the push from the frame to AjarDegrees, in seconds (RELAY 5: a latch click and a 1.0 s push).</summary>
    public const float RelayOpenSeconds = 1f;

    /// <summary>
    /// What lies between two side-by-side cells right now. Append only. Ajar: a door the Relay OPENed (OpenAjar)
    /// and nobody has opened fully since: no way through for a body until it is pushed past DoorPassableDegrees.
    /// Only OpenAjar makes one, so nothing answers Ajar until FRONTROOMS_RELAY_V2.
    /// </summary>
    public enum Passage { Open, Wall, ClosedDoor, Glass, Ajar }

    sealed class Fixture
    {
        public Light light;
        public Renderer panel;
        // Q2 (A111, 12-19): a square-lamp cell's second L11, the north one (cell-local (1.5, 2.1)). `panel` is the first, the south
        // one (1.5, 0.9), and stays the field tools read by reflection (FrontRoomsReflectionCapture). Written the panel's block or
        // user value every time the panel is: one drive, one level, one dip. Null for every other lamp.
        public Renderer panel2;
        // Q2: both L11 of a square-lamp cell were built (its own Dead burns Dim, A111 ruling 2, until always-lit).
        public bool square;
        // Q2 guard: the lens has more than one material slot (desktop L11's depth lens). A block reaches every slot, a user value
        // only through slot 0's material, so such a lens keeps the block on every tier. Set once at the build.
        public bool blockOnly;
        // Zone lamps (O-C): the lit ceiling of an indirect lamp, its own renderer (GlassRT never traces it), written the
        // panel's block every time the panel is. Null for every other lamp.
        public Renderer glow;
        public Color emission;
        public float baseIntensity;
        public bool castsShadow;
        public int mode;
        public uint rng;
        public float clock;
        public float nextEvent;
        public float eventEnd;
        public float phase;
        public float level = 1f;
        // The lamp-override layer: the lamp's cell, its level before overrides,
        // and the band of its last reported level (FixtureChanged; -1 = none yet).
        public GridCoord cell;
        public float baseLevel = 1f;
        public sbyte band = -1;
        // V1 (lamp check 10_lamp_look_check.md): the override layer's multiplier this frame, level / baseLevel
        // while the lamp's own level is lit; exactly 1 with no override (Dead and Off lamps too). Written to the
        // lens as _FR_LampDip, so the visual chat's lens shader can dip with the light.
        public float dip = 1f;
        // Near the start area (its light would reach through the stream rooms' walls): 1 north of the door line, 2 south of it.
        public byte startGroup;
        // C22: within its light's range of X, the EXIT's stairwell cell (its light would reach through the stairwell's walls): held by ExitLamps.
        public bool exitGroup;
        // The walkable stair (desktop): one of the at most ForcedExitShadows exit-group lamps nearest the stair's two cells, within
        // ForcedExitShadowMetres, given soft shadows while it is lit so its light stops on the shell's walls (RefreshForcedShadows).
        // Always false without a walkable-stair exit area, so every other lamp ticks as before.
        public bool forceShadow;
        // The near tick (every tier unless TickFixturesEveryLens): the light's position relative to its chunk
        // root (chunk roots only translate), what this map last set on the Light,
        // and the lens emission factor last written, so a far lamp costs no native
        // call per frame.
        public Vector3 offset;
        public bool lightOn = true;
        public LightShadows shadowMode = LightShadows.None;
        public float emissionWritten = -1f;
        // H5's C6 (handhelds): the dip written with that factor (-1: none yet), so an unchanged lens value is not written again.
        public float dipWritten = -1f;
        // The black and white round the Relay (ILampLook): the first lens's own level this frame and the second's, where they differ from the light's (-1: the light's, as always without it), and
        // what was last written of them.
        public float lensLevel = -1f, lensLevel2 = -1f, lensWritten = -1f, lensWritten2 = -1f;
        // The light budget (LightBudget > 0: handheld and WebGL): this tick's distance, rank score and distance fade,
        // whether the cap chose it, its light's share (0..1, fading over BudgetFadeSeconds; -1 = place at once) and
        // the tick it was last a candidate.
        public float budgetDistance, budgetScore, budgetFade;
        public bool budgetWanted;
        public float budget;
        public int budgetTick = -1;
        // The nearest lamps cast (Lighting's M2, 12-04; PickShadows): this tick's XZ metres to the player and rank score, the
        // shadow's share of ShadowStrength (0..1, fading over ShadowFadeSeconds), whether the last pick chose it, the shadow clock
        // when it was last lit, whether its light came on this tick, the tick that last visited it and the tick it was a
        // candidate, and the strength this map last wrote.
        public float shadowDistance, shadowScore, shadowShare;
        public bool shadowWanted, shadowWasOn, shadowJustLit;
        public float shadowLitAt = float.NegativeInfinity;
        public int shadowTick = -1, shadowPick = -1;
        public float strengthWritten = ShadowStrength;
        // The ambient flicker (M2, RELAY §9.5), modes 1-3 only: the dip's gain on the mode's level this frame
        // (1: none); Stutter's episode (2 or 3 dips, 0 = none) and its shape seed; Failing's dropout; Dead's
        // strike (shown, or held dark) and the last one shown; SetAmbientHold; the flash limiter's track.
        public float gain = 1f;
        public byte episodeDips;
        public float episodeStart;
        public uint episodeSeed;
        public bool dropping;
        public float dropStart = float.NegativeInfinity, dropEnd = float.NegativeInfinity;
        public bool strikeShown;
        public float lastStrike = float.NegativeInfinity;
        public bool ambientHold;
        public FlashTrack flash;
        // Zone lamps (P1-A, metal halide; zone_lamps 20_design s.6): HidTick's state for a lamp marked hid (the pool's wall
        // boxes), its light colour and lens emission before the drive's tint, and the drive's own clock (LampTick has no dt).
        public bool hid;
        public FrontRoomsLampKit.HidLamp hidLamp;
        public Color hidColor, hidEmission;
        public float hidClock;
        // M1 (lamp check 10_lamp_look_check.md): the cell's look hold (SetLampHold), null when none.
        public LampHold hold;
    }

    // M1: a Stutter or Failing lamp's look held at Steady or Dim (SetLampHold), kept by cell. weight: how far the
    // lamp has gone to the held look (0..1); source: what it comes from, the level it showed when the hold began
    // (0) or its own mode's calm level (1); in / out: the crossfades' seconds; delay: the wait before it lets go;
    // quiet: how long it has been back at its own level with the record still kept.
    sealed class LampHold
    {
        public GridCoord cell;
        public ModuleLamp look;
        public float weight, source, from, inSeconds, outSeconds, delay, quiet;
        public bool releasing;
    }

    // The flash limiter's state for one lamp: a zigzag over its level (turning points FlashStep apart), whether
    // the current swing has been counted, the times of the last FlashMaxTransitions counted swings (a ring,
    // oldest at head), the last level given out, and how many frames it has held one back (tools).
    sealed class FlashTrack
    {
        public bool begun;
        public sbyte dir;
        public float pivot, ext, lo, hi, last;
        public bool counted;
        public readonly float[] times = new float[FlashMaxTransitions];
        public int count, head, held;
    }

    public sealed class Door
    {
        public Transform hinge;
        public Quaternion closed;
        public Collider leaf;
        public GridCoord a, b;
        public long edge;
        public Vector3 position;
        /// <summary>Open or opening: set the moment it is opened (before the lever), cleared the moment it is shut (while the leaf still closes).</summary>
        public bool open;
        public bool broken;
        /// <summary>The hinge angle over 95°, held to 0..1 (older readers; <see cref="angle"/> is the leaf).</summary>
        public float progress;
        /// <summary>
        /// +1 or -1: the side the leaf swings into now. With +1 an east edge's
        /// leaf goes west (into a) and a north edge's goes north (into b). A12:
        /// set away from whoever moves the leaf while it is in the frame
        /// (SwingAwayFrom), turned over when it is pushed back through the
        /// frame, and kept by edge (doorSides) for rebuilds; a door never
        /// opened has its edge's hash (FixedSwing).
        /// </summary>
        public float swing = 1f;
        /// <summary>The hinge angle in degrees, on the swing side: 0 shut and latched, 95 open on its rest, past it only in a break throw.</summary>
        public float angle;
        /// <summary>The last shut came from the side the leaf is open to (a pull). Opens never pull (A12).</summary>
        public bool pull;
        /// <summary>
        /// C16 (V7b): an alarm push-bar door (the map's default under A19: double-acting, a bar on both faces, the horn over the
        /// head; P3). Set on every build before the kit dresses it (FrontRoomsInteractableKit.DressDoor reads it), so the visual
        /// line's kit hangs the crash bars, the horn and the placard from it; rebuilt ones keep it. Its first opening by the player
        /// (either side; the key turn's open too) trips its device once per floor (DeviceTripped, MapWorld.IsAlarmTripped);
        /// the Relay's OPEN, push and break never do. False with the profile's alarmDoor off.
        /// </summary>
        public bool alarm;
        /// <summary>
        /// V5 (RELAY 10): the verb of this leaf's last swing (DoorSwingKind), set when the swing starts and kept after it, so
        /// DoorHandleTurned, DoorOpenBegan, DoorMoved, DoorLatched and the hinge's own motion can be told apart: a DoorLatched
        /// with Slam is a slam's end. Ease on a door never moved since it was built.
        /// </summary>
        public DoorSwingKind swingKind;

        // The swing in progress (TickDoors): what it is, the lever's wait, and its curve.
        internal DoorMotion motion;
        internal float wait, clock, from, to, seconds, shutPhase;
        internal bool bump;
        // V5: this swing runs at FastSwing.SwingSeconds (a barge or a slam), and it is a player's swing the swing lock holds.
        internal bool fastSwing, swingLocked;
        internal bool bodyDriven, bodyFloorActive;
        // A body pushing the leaf back to its frame (push-shut, 11-04): a squeeze following it (Follow) or its swing (Through),
        // which latches in the frame instead of going on through it.
        internal bool bodyShut;
        internal float bodyAngleFloor;
        // A body's swing (FrontRoomsMapWorld.BodyDoors.cs): the seconds of a full 95 deg turn its speed was planned at (0: none),
        // and the door tick the solver last stepped it in (it moves once a frame, before the body).
        internal float bodySeconds;
        internal int bodyStepTick = int.MinValue;
        // Natural swing: the speed (deg/s) the leaf met its stop at; DoorMotion.Settle bounces from it. A settle the body's
        // solver began (its swing met the stop inside StepBodySwings) was stepped there that frame: settleBySolver and
        // settleFrame let TickDoors leave it once if it runs after the solver in the same frame (either Update order).
        internal float settleSpeed;
        internal int settleFrame;
        internal bool settleBySolver;
        // Seconds this swing has stood still on a caster chair that cannot get out of its way (LimitByChairs), and whether the chair's
        // knock has gone out for it; a new verb starts at 0.
        internal float chairHeld;
        internal bool chairKnocked;
        // The angle a leaf being shut came to rest at on such a chair (RestOnChair); -1: none. It says so only while the leaf stands there.
        internal float chairRest = -1f;
        // A bounce that came back onto a body (TickSwing's blocked branch) eases back onto its stop as a quiet Swing; for the
        // body it is still a leaf settling on its stop (at rest for push-shut, touch-close and the pull), not a moving leaf.
        internal bool settleReturn;
        // Door motion, animator's pass (game visual, 2026-12-05): the open began from rest by a hand, a key or tools (not a body,
        // whose swing must leave at its planned speed), and this swing's push (seconds from rest to its launch speed; 0: it
        // leaves at its launch speed). A move with no stop to meet (the key's crack, the Relay's OPEN and settle) eases to its
        // angle on approach (FrontRoomsDoorSwing.Approach) when approachSet, else on SettleOver(seconds).
        internal bool pushFromRest, approachSet;
        internal float pushSeconds;
        internal FrontRoomsDoorSwing.Settle approach;
        /// <summary>The visual chat's door rig (FrontRoomsKitSeam), or null until DressDoor lands (D1.6): the shots then fall back to the cube leaf.</summary>
        internal IFrontRoomsDoorRig rig;
        // The map clock (TickDoors) at the last locked rattle: a try within Rattle.Duration of it does nothing.
        internal float rattledAt = float.NegativeInfinity;
        // The map clock at the last E on it once broken: a try within BrokenDoor.Duration of it does nothing.
        internal float brokenTriedAt = float.NegativeInfinity;
        // The leaf child: where it hangs when whole, how crooked a broken one
        // hangs, the jolt playing (clock, size, spring) and the jolts to come.
        internal Vector3 leafHome;
        internal float crooked;
        // C23 round 2: an unscaled frame on the hinge that follows the leaf child (PoseLeaf), for hardware on the
        // leaf (the EXIT door's crossbar; round 3: the visual dressing, ExitDoorBuilt's "leaf"); the EXIT door
        // always has one (MountLeafRig), every other door none. At home it is the hinge's own frame.
        internal Transform leafRig;
        internal float joltClock = -1f, joltMetres, joltDegrees, joltSpring;
        internal readonly List<(float at, float metres, float degrees, float spring)> jolts = new List<(float, float, float, float)>();
    }

    // Through (A12): a leaf pushed from ahead of it runs back to the frame, then opens to the far side.
    // Settle (natural swing, game visual 2026-11-12): a player's open that met its stop, bouncing back onto it
    // (FrontRoomsDoorSwing.Bounce). Its swing is over for gameplay (no swing lock, no body plan); the leaf only settles.
    internal enum DoorMotion { None, Lever, Swing, Shut, Throw, Bounce, Through, Follow, Settle }

    public sealed class Window
    {
        /// <summary>The gameplay box `Window pane {a}-{b}` (its collider is what E aims at); null once broken or pried.</summary>
        public GameObject pane;
        /// <summary>C12: the box `Window latch {a}-{b}` on the meeting rail, its own aim target, never the pane's. Null with sashPry off, and once broken or pried.</summary>
        public Collider latch;
        /// <summary>The sash's progress: seconds of E on the latch so far (kept by edge through drops, rebuilds and shifts).</summary>
        public float sashHold;
        /// <summary>
        /// C13 (V7a): foil tape on the pane's perimeter and a reed contact on the sash: a break or a pry trips its device
        /// (DeviceTripped, once), and its latch answers PryAlarmed. False with the profile's foil off.
        /// </summary>
        public bool foiled;
        /// <summary>`Window {a}-{b}`: unscaled, the opening's centre on the wall line at floor level, +Z into cell b. Built for broken windows too.</summary>
        public Transform root;
        public GridCoord a, b;
        public long edge;
        public Vector3 position;
        public float hold;
        // Pushed this frame or since the last pause (tap mode pauses between taps, keeping the progress).
        public bool pushing;
        /// <summary>The break so far: 0 intact, 1 and 2 cracked, 3 shattered (also kept by edge, GlassBreakRecord).</summary>
        public int stage;
        // A hold under way (BeginGlassHold until a release or the shatter), and the strike's direction.
        internal bool started;
        internal Vector3 strike;
        // WindowBuilt has gone out for it (so WindowReleased does too).
        internal bool announced;
        // E on the latch this frame or since the last pause (the Foley's strain stops when this does).
        internal bool prying;
    }

    /// <summary>
    /// A window's break, kept by edge like the broken windows, so a dropped,
    /// rebuilt or shifted chunk restores it. Stage 0 intact, 1 and 2 cracked,
    /// 3 shattered. The seed comes from the map seed and the edge. The impact
    /// is in the window root's frame (metres: x across, y up from the floor);
    /// impactUV is the same point over the exposed glass (1.367 × 1.617 m from
    /// x −0.6835, y 0.3665). Rotation (degrees) turns the crack pattern, from the
    /// seed. Side is +1 when struck from cell a (the glass goes toward b, the
    /// root's +Z), −1 from b. The impact is fixed once the pane has been
    /// struck (Red 2026-10-22: a knock is never undone). Hold is the progress
    /// so far (seconds of E held, 0–1 × HoldSeconds): kept through a release,
    /// a chunk drop and a rebuild, so the next hold resumes exactly there.
    /// </summary>
    public struct GlassBreakRecord
    {
        public int stage;
        public int seed;
        public Vector2 impact;
        public Vector2 impactUV;
        public float rotation;
        public int side;
        public float hold;
    }

    // The exposed glass in the window root's frame (the visual chat's 16 mm stops hide the rest of the 1.4 × 1.65 box).
    const float GlassExposedHalfWidth = .6835f, GlassExposedBottom = .3665f, GlassExposedTop = 1.9835f;

    sealed class BuiltChunk
    {
        public GameObject root;
        // Meshes this map generated for the chunk (shell blocks, collision): freed with it.
        public readonly List<Mesh> meshes = new List<Mesh>();
        public readonly List<Fixture> fixtures = new List<Fixture>();
        public readonly List<Door> doors = new List<Door>();
        public readonly List<Window> windows = new List<Window>();
        // Keys: a key on a module's key spot lies still; the others spin.
        public readonly List<(GameObject go, GridCoord zone, bool spin)> keys = new List<(GameObject, GridCoord, bool)>();
        // Module Relay entries in this chunk: world position on the floor, and the marker's tag.
        public readonly List<(Vector3 pos, string tag)> relayEntries = new List<(Vector3, string)>();
        // C23 step 1: the EXIT sign over the EXIT door, in X's chunk only (MountExitSign); goes with the chunk's objects.
        public FrontRoomsExitSign exitSign;
        // C23 round 2: the EXIT leaf's crossbar (MountExitCrossbar), on the leaf rig under the EXIT door's hinge.
        public GameObject exitCrossbar;
        // C23 round 3: the EXIT door and its "EXIT frame N-X" object, when this chunk built the EXIT edge (BuildEdge);
        // Build raises ExitDoorBuilt for them once the chunk is registered.
        public Door exitDoor;
        public Transform exitFrame;
    }

    sealed class MeshBuilder
    {
        public readonly List<Vector3> vertices = new List<Vector3>();
        public readonly List<Vector3> normals = new List<Vector3>();
        public readonly List<Vector2> uvs = new List<Vector2>();
        public readonly List<int> triangles = new List<int>();
        // Surface bevels (FrontRoomsMapWorld.Bevel.cs): the builder holds rounds, so its renderer frames the plain path's UVs on
        // the normal's main axis (_FR_PlanarSnap 1, AddRenderer).
        public bool planarSnap;

        public void Box(Vector3 center, Vector3 size, Vector3 worldOffset, float repeat)
        {
            var h = size * .5f;
            Face(center + Vector3.right * h.x, Vector3.right, Vector3.up, Vector3.forward, h.y, h.z, worldOffset, repeat);
            Face(center - Vector3.right * h.x, Vector3.left, Vector3.forward, Vector3.up, h.z, h.y, worldOffset, repeat);
            Face(center + Vector3.up * h.y, Vector3.up, Vector3.forward, Vector3.right, h.z, h.x, worldOffset, repeat);
            Face(center - Vector3.up * h.y, Vector3.down, Vector3.right, Vector3.forward, h.x, h.z, worldOffset, repeat);
            Face(center + Vector3.forward * h.z, Vector3.forward, Vector3.right, Vector3.up, h.x, h.y, worldOffset, repeat);
            Face(center - Vector3.forward * h.z, Vector3.back, Vector3.up, Vector3.right, h.y, h.x, worldOffset, repeat);
        }

        // u x v points along the normal, so (0,1,2)(0,2,3) winds clockwise as seen from the front.
        void Face(Vector3 c, Vector3 normal, Vector3 u, Vector3 v, float uHalf, float vHalf, Vector3 worldOffset, float repeat)
        {
            var i = vertices.Count;
            Corner(c - u * uHalf - v * vHalf, normal, worldOffset, repeat);
            Corner(c + u * uHalf - v * vHalf, normal, worldOffset, repeat);
            Corner(c + u * uHalf + v * vHalf, normal, worldOffset, repeat);
            Corner(c - u * uHalf + v * vHalf, normal, worldOffset, repeat);
            triangles.Add(i); triangles.Add(i + 1); triangles.Add(i + 2);
            triangles.Add(i); triangles.Add(i + 2); triangles.Add(i + 3);
        }

        void Corner(Vector3 p, Vector3 normal, Vector3 worldOffset, float repeat)
        {
            vertices.Add(p);
            normals.Add(normal);
            var w = p + worldOffset;
            // World-space planar UVs: the print keeps one scale on every wall
            // and continues across chunk borders.
            var uv = Mathf.Abs(normal.x) > .5f ? new Vector2(w.z, w.y) : Mathf.Abs(normal.y) > .5f ? new Vector2(w.x, w.z) : new Vector2(w.x, w.y);
            uvs.Add(uv / repeat);
        }

        // TRANSITION (T1): level-transition kit geometry (Office linings, band paper, cut carpet) joins this block's mesh.
        public void Append(List<Vector3> v, List<Vector3> n, List<Vector2> uv, List<int> t)
        {
            var o = vertices.Count;
            vertices.AddRange(v);
            normals.AddRange(n);
            uvs.AddRange(uv);
            foreach (var i in t) triangles.Add(o + i);
        }

        public Mesh ToMesh(string name, bool realTangents = true)
        {
            var mesh = new Mesh { name = name };
            if (vertices.Count > 65000) mesh.indexFormat = IndexFormat.UInt32;
            mesh.SetVertices(vertices);
            mesh.SetNormals(normals);
            mesh.SetUVs(0, uvs);
            mesh.SetTriangles(triangles, 0);
            // Every render mesh keeps its tangent channel, even where no material reads it: a mesh without the channel cost every draw a
            // default stream (技术美术's A/B, 12-05: about +13 ms a frame in play with the 13:15 skip, SetPass counts unchanged; FrontRooms/
            // Surface's vertex input declares TANGENT outside _FR_MESH_UV too). Where the material never reads it (NeedsTangents false)
            // the channel holds the constant (1, 0, 0, 1) instead of RecalculateTangents (技术美术 14:0x): the same stride and offsets, so
            // the same pipeline keys, and the same pixels, since those variants never take the tangent to a fragment.
            if (realTangents) mesh.RecalculateTangents();
            else mesh.SetTangents(ConstantTangents(vertices.Count), 0, vertices.Count);
            mesh.RecalculateBounds();
            return mesh;
        }

        // (1, 0, 0, 1) for every vertex: one shared array, grown once to the largest mesh (main thread only, as every build is).
        static Vector4[] constantTangents = new Vector4[0];

        static Vector4[] ConstantTangents(int count)
        {
            if (constantTangents.Length >= count) return constantTangents;
            var grown = new Vector4[Mathf.NextPowerOfTwo(Mathf.Max(count, 4096))];
            for (var i = 0; i < grown.Length; i++) grown[i] = new Vector4(1f, 0f, 0f, 1f);
            constantTangents = grown;
            return grown;
        }

        // A MeshCollider's mesh: positions and triangles only (cooking reads nothing else), so no normals, UVs or tangents
        // (技术美术 12-05: RecalculateTangents was the larger half of a chunk's collision cost). SetTriangles sets the bounds.
        public Mesh ToCollisionMesh(string name)
        {
            var mesh = new Mesh { name = name };
            if (vertices.Count > 65000) mesh.indexFormat = IndexFormat.UInt32;
            mesh.SetVertices(vertices);
            mesh.SetTriangles(triangles, 0);
            return mesh;
        }
    }

    sealed class ThemeMaterials
    {
        public Material wall, floor, ceiling, lens;
        public float lampIntensity;
        // N1/V5 lightlead: the tube colour belongs to the room theme.
        public Color lampColor = new Color(1f, .96f, .88f);
    }

    readonly Dictionary<GridCoord, BuiltChunk> built = new Dictionary<GridCoord, BuiltChunk>();
    readonly Dictionary<GridCoord, float> droppedAt = new Dictionary<GridCoord, float>();
    // Chunks whose build threw: left out (not retried every frame) until they leave the build radius.
    readonly HashSet<GridCoord> failedChunks = new HashSet<GridCoord>();
    readonly HashSet<GridCoord> keysHeld = new HashSet<GridCoord>();
    // The zones whose KeyTaken has been raised (KeyArrived announces each once), and the look+E keys' triggers by zone.
    readonly HashSet<GridCoord> keysAnnounced = new HashSet<GridCoord>();
    readonly Dictionary<Collider, GridCoord> keyByCollider = new Dictionary<Collider, GridCoord>();
    readonly RaycastHit[] keyHits = new RaycastHit[16];
    readonly HashSet<long> brokenWindows = new HashSet<long>();
    // Window breaks by edge (stage, seed, impact): kept through drops, rebuilds and shifts.
    readonly Dictionary<long, GlassBreakRecord> glassBreaks = new Dictionary<long, GlassBreakRecord>();
    // C12: windows pried open, for good, and the progress of those not there yet, by edge: kept through drops, rebuilds and shifts (GD3c's pattern).
    readonly HashSet<long> priedWindows = new HashSet<long>();
    readonly Dictionary<long, float> sashHolds = new Dictionary<long, float>();
    // The glass kit's component on each window root, when the visual chat's glass exists (found by reflection).
    static Type glassBreakable;
    static bool glassBreakableResolved;
    readonly HashSet<long> openDoors = new HashSet<long>();
    // Relay v2: doors the Relay OPENed and left Ajar (OpenAjar), by edge, until the player opens one fully, a
    // break, a tools reset or the floor goes. Empty on v1 (nothing calls OpenAjar).
    readonly HashSet<long> ajarDoors = new HashSet<long>();
    readonly HashSet<long> brokenDoors = new HashSet<long>();
    // M2 (door break): the blows a door has taken while it still stands, kept by edge like brokenDoors (a rebuild keeps them).
    readonly Dictionary<long, int> keptBlows = new Dictionary<long, int>();
    // A12: the side (Door.swing) each door's leaf last went to, by edge, so an open or broken door is rebuilt on it.
    readonly Dictionary<long, float> doorSides = new Dictionary<long, float>();
    // Lamp modes set at run time (SetLampMode): kept by cell like brokenDoors, so a dropped,
    // rebuilt or shifted chunk comes back with them. Never in MapChunk.lamp (Shift regenerates it).
    readonly Dictionary<GridCoord, ModuleLamp> lampModes = new Dictionary<GridCoord, ModuleLamp>();
    // A97, decay is single (50_lamp_territory.md §3.2): each Auto lamp's Dead, decided once a floor and kept by cell for the
    // same reason (true: Dead; false: a Dead roll that yielded to a Dead neighbour and burns Steady). NextFloor forgets it.
    readonly Dictionary<GridCoord, bool> decayDead = new Dictionary<GridCoord, bool>();
    // Project 2's floor bands (SetFloorBands; MAP_GENERATION.md "Floor bands"): null on a floor without them. Kept for the floor
    // like the lamp modes, so a dropped, rebuilt or shifted chunk is dressed by the same bands; NextFloor forgets them.
    FloorBands floorBands;
    CellRect floorBandsStation;
    // Lamps whose Dead strikes a warning holds dark (SetAmbientHold), by cell for the same reason.
    readonly HashSet<GridCoord> ambientHolds = new HashSet<GridCoord>();
    // M1: look holds (SetLampHold), by cell for the same reason; a lamp built during one shows it.
    readonly Dictionary<GridCoord, LampHold> lampHolds = new Dictionary<GridCoord, LampHold>();
    readonly List<GridCoord> lampHoldsDone = new List<GridCoord>();
    // Built lamps by cell, and the active lamp overrides (all, and by cell).
    readonly Dictionary<GridCoord, Fixture> fixtureByCell = new Dictionary<GridCoord, Fixture>();
    readonly List<LampOverride> lampOverrides = new List<LampOverride>();
    readonly Dictionary<GridCoord, List<LampOverride>> overridesByCell = new Dictionary<GridCoord, List<LampOverride>>();
    int nextLampOverride;
    // Doors the Relay is breaking (by edge, so a rebuilt chunk's new Door reads the same).
    readonly HashSet<long> breakingDoors = new HashSet<long>();
    readonly Dictionary<Collider, Door> doorByCollider = new Dictionary<Collider, Door>();
    readonly Dictionary<long, Door> doorByEdge = new Dictionary<long, Door>();
    // Doors a key has opened (they stay unlocked, from both sides), and the doors a key turn holds for
    // the unlock shot, by edge (so a rebuilt or shifted chunk keeps both).
    readonly HashSet<long> unlockedDoors = new HashSet<long>();
    readonly Dictionary<long, KeyTurnHold> keyTurns = new Dictionary<long, KeyTurnHold>();
    readonly List<long> keyTurnScratch = new List<long>();
    // The doors' own clock: advanced by TickDoors, so it stops with DoorsPaused (the rattle debounce, the watchdog).
    float doorClock;

    // A key turn under way: the zone whose key turns, where the opener stood, whether it has passed the commit, and the owner's last heartbeat.
    sealed class KeyTurnHold
    {
        public GridCoord zone;
        public Vector3 from;
        public bool committed;
        public float sinceRefresh;
    }
    readonly Dictionary<Collider, Window> windowByCollider = new Dictionary<Collider, Window>();
    readonly Dictionary<Collider, Window> latchByCollider = new Dictionary<Collider, Window>();
    readonly HashSet<Collider> shellColliders = new HashSet<Collider>();
    // Modules placed by hand (the Level Designer preview), stamped whenever their chunk is generated.
    readonly List<(RoomModuleData module, GridCoord chunk, int x, int y)> placedModules = new List<(RoomModuleData, GridCoord, int, int)>();
    Vector3? spawnOverride;
    float spawnYaw;
    // The start area (SetStartArea): cells the title's stream rooms stand in,
    // and the cell their door opens onto.
    RectInt startArea;
    bool hasStartArea;
    GridCoord startDoorCell;
    // The walkable stair (SetStartArea with stair): the start area is the last floor's X1-X2 and its door cell N' lies
    // south of X1 (the far door, under the EXIT). False for the title's strip and C22's one-cell stairwell.
    bool startStair;
    // World-XZ rects the start area keeps free of furnishing (visual Q16, research/placard/40_contract_map.md).
    readonly List<Rect> startKeepClear = new List<Rect>();
    // The exit area (SetExitArea, C22): X, the EXIT's stairwell cell; N = X + (0, -1), the cell in front of the
    // EXIT door; and the EXIT door's edge (N to X).
    GridCoord exitCell, exitFront;
    bool hasExitArea;
    long exitEdge;
    // The walkable stair (SetExitArea with stair): the exit area is 1 x 2, X1 = exitCell and X2 = exitCell + (0, 1).
    bool exitStair;
    // The EXIT's seal (SealExit): None; Shutting (asked: the door shuts and nothing opens it again); Locked (it
    // latched, and is locked for good).
    enum ExitSeal { None, Shutting, Locked }
    ExitSeal exitSeal;
    // The EXIT's floor-key lock (C23 round 3, A13's seam; SetExitLocked): set by the game on a floor-key floor (M3),
    // false on every other. Kept by the map, not the door, so a rebuild keeps it; SetExitArea and ClearExitArea reset it.
    bool exitLocked;
    // The floor-1 start group's station (A26 step 3, SetStation): its layout (the plan's, map cells), its module (props and
    // markers), its set piece, its skin, the walk D to N, and the colliders registered as architecture (RegisterArchitecture).
    bool hasStation;
    StartGroupLayout station;
    RoomModuleData stationModule;
    FrontRoomsStationSet stationSet;
    ThemeMaterials stationSkin;
    readonly List<GridCoord> stationWalk = new List<GridCoord>();
    readonly HashSet<Collider> setPieceColliders = new HashSet<Collider>();
    Material stationWallForTools, stationFloorForTools;
    // StationPathDistance's breadth-first search, kept between calls.
    readonly Dictionary<GridCoord, int> stationSteps = new Dictionary<GridCoord, int>();
    readonly Queue<GridCoord> stationQueue = new Queue<GridCoord>();
    // M6's seam (TakeStationKey): the station's key taken on this floor, and where.
    bool stationKeyTaken;
    Vector3 stationTakePoint;

    /// <summary>
    /// Keep furnishing (office kits, piles and module props) out of a world-XZ rect
    /// while the start area stands: the evacuation placard's wall and the floor in
    /// front of it. Cleared by SetStartArea and ClearStartArea. MapRunStarted is
    /// early enough: rooms are dressed one a frame from Update. [Preserve]: the
    /// visual mount reaches it by reflection until it calls it directly, and WebGL
    /// (managed stripping High) / iOS (Low) may strip a method nothing calls.
    /// </summary>
    [UnityEngine.Scripting.Preserve]
    public void KeepClearAtStart(Rect worldXZ) => startKeepClear.Add(worldXZ);
    readonly List<GridCoord> scratch = new List<GridCoord>();
    // Outlets (FrontRoomsWallFixtures): every wall face BuildEdge built for the chunk being built.
    readonly List<FrontRoomsWallFixtures.WallFace> wallFaces = new List<FrontRoomsWallFixtures.WallFace>();
    readonly List<Door> movingDoors = new List<Door>();
    Transform player;
    MaterialPropertyBlock block;
    ThemeMaterials level0, office;
    Material trim, doorLeaf, glass, keyGlow;
    // TRANSITION (T2): the level-transition kits' read-only view of this map (one per cache), the chunk being
    // built (BuildInto sets it, BuildEdge reads it) and the profile's two numbers (working copies).
    FrontRoomsTransitionKit.View transitionView;
    FrontRoomsMapCache transitionViewCache;
    FrontRoomsTransitionKit.ChunkBuild transition;
    bool transitions = true;
    float renovationShare = .30f;
    // TRANSITION (T2): this floor began in a stairwell (SetStartArea, one cell). Set for the whole floor, so ClearStartArea changes nothing the kits read.
    bool transitionStartStairwell;
    bool begun;

    static bool dressersResolved;
    static MethodInfo officeDress, officeDressOld, pileBuild;
    // Their time-sliced versions (FrontRoomsDressJob): a room's furniture is built a few ms per frame.
    static MethodInfo officeBegin, pileBegin;
    // OFFICE-PORT: the kit's MapRecords switch (FrontRoomsOfficeKit.MapRecords), set round each Office room's Dress / BeginDress call.
    static FieldInfo officeRecordsField;
    // And its RecordsClear: the floor in front of the EXIT sign, which no file, carton or screen takes (ExitSignFloor).
    static FieldInfo officeRecordsClearField;

    /// <summary>The 12 x 6 m in front of the EXIT sign (over N's north edge), in the metres of the chunk whose first cell is <paramref name="o"/>; empty with no exit area.</summary>
    Rect[] ExitSignFloor(GridCoord o) => !hasExitArea ? Array.Empty<Rect>()
        : new[] { new Rect((exitFront.x - o.x + .5f) * MapGrid.CellSize - 6f, (exitFront.y - o.y + 1) * MapGrid.CellSize - 6f, 12f, 6f) };

    /// <summary>
    /// OFFICE-PORT (game visual's records and screens, landed 2026-11-13 00:37; MAP_GENERATION.md "Office records and screens"):
    /// the map's Office rooms get the kit's records stage after the pods and rows (file runs on free walls, cartons, a stack of
    /// chairs, freestanding screens). ON on every platform. The map sets FrontRoomsOfficeKit.MapRecords to this for each Office
    /// room's dressing call and puts the kit's value back after it, so the kit's other callers (scene 4's F2 dressing, the
    /// look-dev hall) keep their own default. -officeRecordsOff (Editor and desktop players) or false here is the rollback: every
    /// room is then what it was, piece for piece.
    /// </summary>
    public static bool OfficeRecords = OfficeRecordsDefault();

    static bool OfficeRecordsDefault()
    {
#if UNITY_EDITOR || UNITY_STANDALONE
        return Array.IndexOf(Environment.GetCommandLineArgs(), "-officeRecordsOff") < 0;
#else
        return true;
#endif
    }

    /// <summary>
    /// Tools and tests: called right after an Office room's dressing starts, with its "office dressing" root (under the chunk's
    /// root, chunk-local metres), the floor, the keep-clear strips and the obstacles the kit was given. Null in the game.
    /// </summary>
    public static Action<Transform, Rect, Rect[], Rect[]> OfficeDressProbe;

    /// <summary>A room waiting to be furnished. Rooms are dressed one per frame after their chunk is built.</summary>
    struct DressJob
    {
        public BuiltChunk chunk;
        public MapChunk data;
        public int room;
    }
    readonly Queue<DressJob> dressQueue = new Queue<DressJob>();

    /// <summary>
    /// The room being furnished a little per frame, and which room it is.
    /// One at a time: the next room (its module props included) starts only
    /// when this one is done, so every chunk's children come out in the same
    /// order as furnishing each room in one frame.
    /// </summary>
    FrontRoomsDressJob currentJob;
    DressJob currentRoom;

    /// <summary>
    /// Milliseconds of furnishing per frame. A large Office room or pile cost
    /// 40-170 ms in one frame; as a job it is spread over frames at this
    /// budget (a step stops before a unit that would cross it, but one unit
    /// that runs long can still overrun it). WebGL keeps its own number,
    /// set in the WebGL build only.
    /// </summary>
#if UNITY_WEBGL && !UNITY_EDITOR
    float dressBudgetMs = 2f;
#else
    float dressBudgetMs = 3f;
#endif

    void TouchPassageRevision()
    {
        PassageRevision = PassageRevision == int.MaxValue ? 1 : PassageRevision + 1;
        // Wall rows (FrontRoomsMapWorld.WallRows.cs): a chunk built, dropped or rebuilt, a reseed, a door past DoorPassableDegrees or broken.
        WallRowsPassageTouched();
    }

    void OnEnable() => FrontRoomsLevelProfile.Changed += OnProfileChanged;

    void OnDisable()
    {
        FrontRoomsLevelProfile.Changed -= OnProfileChanged;
        // Wall rows: both switches off, the cell table cleared and the map's hold on the scene's fill let go (FrontRoomsFillHold: the
        // fill comes back once nobody holds it; in the title the stream's room tone holds it), so the title renders as before.
        WallRowsRelease();
    }

    void OnProfileChanged(FrontRoomsLevelProfile changed)
    {
        if (Application.isPlaying && begun && changed != null && changed == profile) ApplyLive(changed);
    }

    /// <summary>Raised after ApplyLive, so the game can move its camera's far plane with the build radius.</summary>
    public event Action LiveApplied;

    /// <summary>
    /// Take a profile's live numbers into the running map: build radius and
    /// chunks per frame (the next stream follows), the shift delay, the light
    /// and shadow radii, keys, Office dressing and the pile chance (rooms
    /// furnished from now on), and the tier table. The generation numbers and
    /// the module library stay as the map was made with: changing them under a
    /// running map would move what the player has seen.
    /// </summary>
    public void ApplyLive(FrontRoomsLevelProfile source)
    {
        if (source == null) return;
        buildRadius = Mathf.Max(1, source.buildRadius);
        chunksPerFrame = Mathf.Max(1, source.chunksPerFrame);
        shiftAfterSeconds = source.shiftAfterSeconds;
        lightRadius = source.lightRadius;
        shadowRadius = Mathf.Min(source.shadowRadius, source.lightRadius);
        doorsNeedKeys = source.doorsNeedKeys;
        dressOffices = source.dressOffices;
        pileChance = source.pileChance;
        transitions = source.transitions;              // TRANSITION (T8): chunks built from now on
        renovationShare = source.renovationShare;
        tierRules = source.tiers ?? tierRules;
        // A key turn never outlives a live change of the rules: its owner sees the hold gone and cancels.
        keyTurns.Clear();
        var walker = player != null ? player.GetComponent<FrontRoomsMapWalker>() : null;
        if (walker != null) walker.RefreshView();
        LiveApplied?.Invoke();
    }

    /// <summary>
    /// Put a different module in a chunk's hand placement (the Level Designer
    /// preview in Play) and rebuild that chunk at once. Its borders are the
    /// chunk's own, so the neighbours stay as they are.
    /// </summary>
    public void ReplaceModule(GridCoord chunk, RoomModuleData module, int x, int y)
    {
        placedModules.RemoveAll(p => p.chunk == chunk);
        placedModules.Add((module, chunk, x, y));
        Cache?.ReplacePlacements(chunk, module, x, y);
        RebuildChunk(chunk);
    }

    /// <summary>Throw a built chunk away and build it again now (furnished), without counting it as dropped: no revisit shift.</summary>
    public void RebuildChunk(GridCoord coord)
    {
        // H6 (FrontRoomsMapWorld.PlaySteps.cs): a handheld's chunk in flight part way through its build goes first (the build
        // state is shared), and one waiting only for its announcements goes when it is this chunk.
        PlayStepsBeforeRebuild(coord);
        if (built.TryGetValue(coord, out var old))
        {
            // Its colliders go this frame (a deferred Destroy would leave them for the walker to hit).
            if (old.root != null) old.root.SetActive(false);
            Unregister(old);
            built.Remove(coord);
            TouchPassageRevision();
            if (Cache != null && Cache.Run != null) DropRunRooms(coord);
        }
        failedChunks.Remove(coord);
        Build(coord);
        while (DressNext(all: true)) { }
        // H6: rebuilt now, so on a handheld that steps its play X's EXIT is dressed whole now too.
        PlayStepsAfterRebuild(coord);
    }

    void Awake()
    {
        if (settings == null)
        {
            var seed = Profile.generation.seed;
            if (randomSeedOnPlay && standalone) seed = UnityEngine.Random.Range(int.MinValue, int.MaxValue);
            TakeProfile(Profile, seed);
        }
        CreateCache();
        block = new MaterialPropertyBlock();
        BuildMaterials();
        if (!standalone || !Application.isPlaying) return;
        ApplyRenderSettings();
        Begin(FrontRoomsMapWalker.Spawn(this, SpawnWorldPosition, transform.eulerAngles.y + spawnYaw).transform);
    }

    /// <summary>
    /// Create the map inside the main game: no walker and no change to the
    /// scene's render settings. Place the player at SpawnWorldPosition, then
    /// call Begin.
    /// </summary>
    public static FrontRoomsMapWorld CreateEmbedded(Transform parent, FrontRoomsLevelProfile profile, int seed)
    {
        var go = new GameObject("Level 0 map");
        go.SetActive(false);
        go.transform.SetParent(parent, false);
        var world = go.AddComponent<FrontRoomsMapWorld>();
        world.profile = profile;
        world.standalone = false;
        world.TakeProfile(world.Profile, seed);
        // Awake runs here, with the fields above already set.
        go.SetActive(true);
        return world;
    }

    /// <summary>Copy the profile's numbers into this map, with the given seed.</summary>
    void TakeProfile(FrontRoomsLevelProfile source, int seed)
    {
        settings = source.Generation(seed);
        moduleLibrary = source.ModuleData();
        buildRadius = Mathf.Max(1, source.buildRadius);
        chunksPerFrame = Mathf.Max(1, source.chunksPerFrame);
        shiftAfterSeconds = source.shiftAfterSeconds;
        lightRadius = source.lightRadius;
        shadowRadius = source.shadowRadius;
        doorsNeedKeys = source.doorsNeedKeys;
        dressOffices = source.dressOffices;
        pileChance = source.pileChance;
        transitions = source.transitions;              // TRANSITION (T8)
        renovationShare = source.renovationShare;
        sashPry = source.sashPry;
#if UNITY_EDITOR
        // Tools (-autopilotSash, FrontRoomsMainScenePlaytest): the sash pry on for this run whatever the profile says.
        if (SashPryForTools) sashPry = true;
#endif
        tierRules = source.tiers ?? new FrontRoomsTierRules();
        runRules = source.RunRules();
#if UNITY_EDITOR
        // Tools (-autopilotRunRooms): Run! rooms on for this run whatever the profile says; 2 also forces placement.
        if (RunRoomsForTools > 0) runRules = source.RunRules(true);
        if (runRules != null && RunRoomsForTools >= 2) runRules.force = true;
        // Tools (the Level Designer's Run! card, the interaction tests): every room this card (71 s.9 cards 1, 4, 5).
        if (runRules != null && !RunCardForTools.IsNothing) runRules.forceCard = RunCardForTools;
#endif
        foilRules = source.FoilRules();
#if UNITY_EDITOR
        // Tools (the interaction tests, -autopilotFoil): foil on for this run whatever the profile says; 2 also forces every Tall zone's slot.
        if (FoilForTools > 0) foilRules = source.FoilRules(true);
        if (foilRules != null && FoilForTools >= 2) foilRules.force = true;
#endif
        alarmRules = source.AlarmDoorRules();
#if UNITY_EDITOR
        // Tools (the interaction tests): alarm doors on for this run whatever the profile says; 2 also forces every zone's slot.
        if (AlarmDoorForTools > 0) alarmRules = source.AlarmDoorRules(true);
        if (alarmRules != null && AlarmDoorForTools >= 2) alarmRules.force = true;
#endif
    }

    /// <summary>
    /// Start streaming around the player. With <paramref name="buildAllNow"/>
    /// every chunk in range is built and furnished in this call, for builds
    /// nobody watches (the test scene, edit-mode captures). Without it they
    /// fill in from Update at the normal per-frame budget, nearest first;
    /// the main game does that while the player is still in the title's
    /// stream room, and opens the door into the map once Settled.
    /// </summary>
    public void Begin(Transform playerTransform, bool buildAllNow = true)
    {
        // H6 (FrontRoomsMapWorld.PlaySteps.cs): a chunk still in flight goes, and nothing steps until the next Update (Begin's
        // build-all builds whole, with the stair queue's play deferral off).
        PlayStepsBegin();
        player = playerTransform;
        begun = true;
        keyTurns.Clear();
        // Run! (CR-5): the floor is set up (start area, station, EXIT): zones met from now on may hold a Run! room.
        if (Cache != null && Cache.Run != null)
        {
            if (hasStartArea) Cache.Run.SetStart(startDoorCell);
            Cache.Run.Ready = true;
            // 12-17, on the way (FrontRoomsRunRooms.BeginWay): the floor's way (start door, station, N), and the zones met while the
            // EXIT and the station were planned decided in its favour now (a room placed has its chunks generated again).
            if (hasStartArea) Cache.Run.BeginWay(startDoorCell, hasStation, StationBeaconCell, hasExitArea, exitFront, c => built.ContainsKey(c));
        }
        // C13 (V7a): likewise the foil planner: Tall zones are decided from now on, with the floor's device rules.
        if (Cache != null && Cache.Foil != null) ArmFoil();
        // C16 (V7b): and the alarm-door planner.
        if (Cache != null && Cache.AlarmDoors != null) ArmAlarmDoors();
        if (buildAllNow)
        {
            Stream(ChunkOf(StreamCenter), int.MaxValue);
            while (DressNext(all: true)) { }
            // A26: the station's props at once too.
            if (stationSet != null) stationSet.CompleteProps();
        }
        TickFixtures(0f);
    }

    /// <summary>
    /// Title-time loading (L1): build now every chunk within the build radius of each of these chunks (the union of their windows,
    /// what the walk from the start door through the station to the EXIT can see), then furnish every room and stand the station's
    /// props, as Begin's build-all does round one centre. For a prebuilt slot nobody watches, after Begin; <see cref="Prebuilding"/>
    /// keeps it all. Returns the chunks it built.
    /// </summary>
    public int PrebuildWindow(IEnumerable<GridCoord> chunks)
    {
        if (!begun || chunks == null) return 0;
        var made = 0;
        foreach (var c in chunks)
            for (var dy = -buildRadius; dy <= buildRadius; dy++)
            for (var dx = -buildRadius; dx <= buildRadius; dx++)
            {
                var coord = new GridCoord(c.x + dx, c.y + dy);
                if (BuiltOrFailed(coord)) continue;
                stepWatch.Restart();
                Build(coord);
                made++;
            }
        while (DressNext(all: true)) { }
        if (stationSet != null) stationSet.CompleteProps();
        TickFixtures(0f);
        return made;
    }

    /// <summary>
    /// Title-time loading (L2): once the warm pass has drawn the slot, drop every chunk beyond the build radius of the streaming
    /// centre (the start door's cell), so the title holds exactly the window Space opens onto and Space drops nothing. The chunks
    /// go as a drop takes them, but the map forgets it dropped them: nobody has seen them, so a first visit builds them as the run's
    /// first build would (no revisit shift). Returns the chunks dropped.
    /// </summary>
    public int TrimToWindow()
    {
        if (!begun || player == null) return 0;
        var center = ChunkOf(StreamCenter);
        scratch.Clear();
        foreach (var coord in built.Keys)
            if (Mathf.Abs(coord.x - center.x) > buildRadius || Mathf.Abs(coord.y - center.y) > buildRadius) scratch.Add(coord);
        foreach (var coord in scratch)
        {
            Drop(coord);
            droppedAt.Remove(coord);
        }
        failedChunks.RemoveWhere(c => Mathf.Abs(c.x - center.x) > buildRadius || Mathf.Abs(c.y - center.y) > buildRadius);
        return scratch.Count;
    }

    /// <summary>
    /// Title-time loading (L2, budgeted; 技术美术's split, 12-05): what PrebuildWindow does in one call, as steps a frame driver
    /// advances under a time budget while the title runs. Every chunk within the build radius of the streaming centre (the start
    /// door's cell), nearest ring first, then of each given chunk (the walk's windows); each chunk built by BuildSteps (stepped:
    /// meshes uploaded at once, the collision cooked on a worker) and announced as Build announces it, a step at a time; then the
    /// station's props and every room's furnishing, a dressing budget a step. A chunk that throws is undone and left out, as Build
    /// leaves it. A yield of <see cref="EndFrame"/> asks the driver to stop for this frame (a job to wait for). After Begin, for a
    /// prebuilt slot nobody watches (<see cref="Prebuilding"/>, which also keeps the map's own Update from streaming meanwhile:
    /// the steps share its build state). <see cref="AbortPrebuildSteps"/> undoes a chunk left half built.
    /// </summary>
    public IEnumerator PrebuildSteps(IEnumerable<GridCoord> chunks)
    {
        if (!begun || player == null) yield break;
        var order = new List<GridCoord>();
        void AddRings(GridCoord c)
        {
            for (var ring = 0; ring <= buildRadius; ring++)
            for (var dy = -ring; dy <= ring; dy++)
            for (var dx = -ring; dx <= ring; dx++)
            {
                if (Mathf.Max(Mathf.Abs(dx), Mathf.Abs(dy)) != ring) continue;
                var coord = new GridCoord(c.x + dx, c.y + dy);
                if (!order.Contains(coord)) order.Add(coord);
            }
        }
        AddRings(ChunkOf(StreamCenter));
        if (chunks != null)
            foreach (var c in chunks) AddRings(c);
        stepBuildActive = true;
        try
        {
            foreach (var coord in order)
            {
                if (BuiltOrFailed(coord)) continue;
                var chunk = new BuiltChunk();
                stepChunk = chunk;
                var steps = BuildSteps(coord, chunk, true);
                var failed = false;
                while (true)
                {
                    bool more;
                    try { more = steps.MoveNext(); }
                    catch (Exception e)
                    {
                        if (stepBaking)
                        {
                            stepBake.Complete();
                            stepBaking = false;
                        }
                        stepChunk = null;
                        FailBuild(coord, chunk, e);
                        failed = true;
                        break;
                    }
                    if (!more) break;
                    yield return steps.Current;
                }
                stepChunk = null;
                if (failed) continue;
                var announce = AnnounceSteps(coord, chunk);
                while (announce.MoveNext()) yield return null;
            }
            StepIs("station props", stepCoord);
            while (StepStation()) yield return null;
            StepIs("room furnishing", stepCoord);
            while (DressNext()) yield return null;
            StepIs("fixtures tick", stepCoord);
            TickFixtures(0f);
        }
        finally
        {
            stepBuildActive = false;
        }
    }

    /// <summary>The budgeted build: a frame's work for this frame is done (a job is under way); the driver yields to the next frame.</summary>
    public static readonly object EndFrame = new object();

    /// <summary>True while <see cref="PrebuildSteps"/> is part way (tools and logs).</summary>
    public bool StepBuildActive => stepBuildActive;

    /// <summary>
    /// The slot is let go part way through <see cref="PrebuildSteps"/> (an Editor Space before it is done): the collision job is
    /// completed and the chunk left half built is undone, so the slot can be destroyed. Nothing to do once the steps are done.
    /// </summary>
    public void AbortPrebuildSteps()
    {
        if (stepBaking)
        {
            stepBake.Complete();
            stepBaking = false;
        }
        if (stepChunk != null)
        {
            var chunk = stepChunk;
            stepChunk = null;
            Unregister(chunk);
        }
        transition = null;
        stepBuildActive = false;
    }

    /// <summary>
    /// <see cref="TrimToWindow"/> as steps: one chunk beyond the window dropped, and forgotten, a step, each followed by
    /// <see cref="EndFrame"/> (its objects are destroyed at the end of that frame).
    /// </summary>
    public IEnumerator TrimSteps()
    {
        if (!begun || player == null) yield break;
        var center = ChunkOf(StreamCenter);
        var far = new List<GridCoord>();
        foreach (var coord in built.Keys)
            if (Mathf.Abs(coord.x - center.x) > buildRadius || Mathf.Abs(coord.y - center.y) > buildRadius) far.Add(coord);
        foreach (var coord in far)
        {
            StepIs("trimmed chunk dropped", coord);
            Drop(coord);
            droppedAt.Remove(coord);
            yield return EndFrame;
        }
        failedChunks.RemoveWhere(c => Mathf.Abs(c.x - center.x) > buildRadius || Mathf.Abs(c.y - center.y) > buildRadius);
    }

    // The budgeted build's state: the chunk part way, its collision job, and whether the steps are under way.
    BuiltChunk stepChunk;
    JobHandle stepBake;
    bool stepBaking, stepBuildActive;
    // What the step now running does (StepLabel; 技术美术 12-05: name a step that runs long). Constant strings, no allocation.
    string stepKind = "";
    GridCoord stepCoord;
    int stepDetail = -1;

    void StepIs(string kind, GridCoord coord, int detail = -1)
    {
        stepKind = kind;
        stepCoord = coord;
        stepDetail = detail;
    }

    /// <summary>The budgeted build's current step, for a log line when one runs long (built only when asked).</summary>
    public string StepLabel => stepKind + " (chunk " + stepCoord + (stepDetail >= 0 ? ", #" + stepDetail : "") + ")";

    // Physics.BakeMesh on a worker: the cooking a MeshCollider would do when its mesh is assigned, with that collider's own cooking
    // options, so the assignment finds it cached (the glass debris' hull bake does the same, FrontRoomsGlassDebrisJobs.HullBakeJob).
    struct BakeJob : IJob
    {
        public EntityId mesh;
        public MeshColliderCookingOptions options;
        public void Execute() => Physics.BakeMesh(mesh, false, options);
    }

    /// <summary>
    /// Raised by <see cref="Rebase"/> once the root and the map's own world points have moved, with the move (world metres). For
    /// anything that keeps a world point of this map outside the map's children (a dresser's cached position, a sound anchor):
    /// add the move to it. The map's children move with the root by themselves.
    /// </summary>
    public event Action<FrontRoomsMapWorld, Vector3> RootMoved;

    /// <summary>
    /// Title-time loading (L2): move the whole map by <paramref name="delta"/> (world metres: whole cells, no turn) while none of it
    /// can be seen; the game moves the prebuilt slot from 384 m east of the title to behind the terminal door at Space. The root
    /// moves, and so does every world point the map keeps outside its children: the stream focus, each built chunk's doors' and
    /// windows' positions and its Relay entries, the station key's take point, the phone's aim and set points, the start area's
    /// keep-clear rects and a key turn's opener point. Cells, plans and the cache are map-local and stay as they are. Then <see cref="RootMoved"/>, each
    /// listener on its own. The game calls Physics.SyncTransforms after it (auto-sync is off). The wall rows (ResetAll on a root
    /// change), the Glass RT system (its Rebase on a root change) and the way cues (_FR_WayOrigin from the root) follow by themselves.
    /// </summary>
    public void Rebase(Vector3 delta)
    {
        if (delta == Vector3.zero) return;
        // H6 (FrontRoomsMapWorld.PlaySteps.cs): a chunk in flight goes (its doors and windows are not in built to be moved).
        LetGoPlayChunk("the root moves");
        transform.position += delta;
        if (StreamFocus.HasValue) StreamFocus = StreamFocus.Value + delta;
        foreach (var chunk in built.Values)
        {
            foreach (var door in chunk.doors) door.position += delta;
            foreach (var window in chunk.windows) window.position += delta;
            for (var i = 0; i < chunk.relayEntries.Count; i++)
            {
                var entry = chunk.relayEntries[i];
                chunk.relayEntries[i] = (entry.pos + delta, entry.tag);
            }
        }
        if (stationKeyTaken) stationTakePoint += delta;
        phoneAimPoint += delta;
        if (phoneSet != null) phoneSetPoint += delta;
        for (var i = 0; i < startKeepClear.Count; i++)
        {
            var rect = startKeepClear[i];
            rect.position += new Vector2(delta.x, delta.z);
            startKeepClear[i] = rect;
        }
        foreach (var hold in keyTurns.Values) hold.from += delta;
        if (RootMoved == null) return;
        foreach (var listener in RootMoved.GetInvocationList())
        {
            try { ((Action<FrontRoomsMapWorld, Vector3>)listener)(this, delta); }
            catch (Exception ex) { Debug.LogException(ex); }
        }
    }

    /// <summary>
    /// Title-time loading (L2): the player this map streams round, lights for and takes keys by from now on, in place of the
    /// stand-in it was begun with. No second Begin: the floor's planners are armed and every chunk in range is built.
    /// </summary>
    public void SetPlayer(Transform playerTransform)
    {
        if (playerTransform != null) player = playerTransform;
    }

    /// <summary>While set, chunks stream round this world point instead of round the player.</summary>
    public Vector3? StreamFocus { get; set; }

    const double FocusFrameBudgetMs = 8.0;

    Vector3 StreamCenter => StreamFocus ?? player.position;

    /// <summary>
    /// Every chunk within the build radius of the streaming centre is built
    /// (nothing unbuilt within sight), and none of the rooms within
    /// <paramref name="rings"/> chunks of it is still waiting to be furnished.
    /// A26: on a station floor, also not before the station's props stand (StationReady).
    /// </summary>
    public bool ReadyAround(int rings)
    {
        if (!begun || player == null) return false;
        if (!StationReady) return false;
        var center = ChunkOf(StreamCenter);
        for (var dy = -buildRadius; dy <= buildRadius; dy++)
        for (var dx = -buildRadius; dx <= buildRadius; dx++)
            if (!BuiltOrFailed(new GridCoord(center.x + dx, center.y + dy))) return false;
        foreach (var job in dressQueue)
            if (Waiting(job, center, rings)) return false;
        return currentJob == null || !Waiting(currentRoom, center, rings);
    }

    bool Waiting(DressJob job, GridCoord center, int rings)
    {
        var c = job.data.coord;
        return Mathf.Abs(c.x - center.x) <= rings && Mathf.Abs(c.y - center.y) <= rings
            && built.TryGetValue(c, out var standing) && standing == job.chunk;
    }

    /// <summary>Every chunk within the build radius of the streaming centre is built, and every queued room is furnished.</summary>
    public bool Settled
    {
        get
        {
            if (!begun || player == null || dressQueue.Count > 0 || currentJob != null) return false;
            var center = ChunkOf(StreamCenter);
            for (var dy = -buildRadius; dy <= buildRadius; dy++)
            for (var dx = -buildRadius; dx <= buildRadius; dx++)
                if (!BuiltOrFailed(new GridCoord(center.x + dx, center.y + dy))) return false;
            return true;
        }
    }

    // A chunk whose build failed counts as done: waiting for it would never end.
    bool BuiltOrFailed(GridCoord coord) => built.ContainsKey(coord) || failedChunks.Contains(coord);

    /// <summary>Chunks whose build threw and are left out until they leave range.</summary>
    public int FailedChunkCount => failedChunks.Count;

    // ---------- Start area: the title's stream rooms, left out of the map ----------

    /// <summary>
    /// Leave a rectangle of cells to the title's stream rooms, which the run
    /// starts in. Those cells get no floor, ceiling, lamp, key, column, grade
    /// or furniture; their west, east and south sides are walled; their north
    /// side is the stream room's end wall, whose door opens onto
    /// <paramref name="doorCell"/>. Render only: the generated data is not
    /// changed, but IsBuilt and PassageBetween treat the cells as no map, so
    /// the Relay and the autopilot never route through them. Call before Begin.
    /// </summary>
    public void SetStartArea(RectInt cells, GridCoord doorCell) => SetStartArea(cells, doorCell, false);

    /// <summary>
    /// SetStartArea, and with <paramref name="stair"/> the walkable stair's start (MAP_GENERATION.md "Walkable stair"):
    /// <paramref name="cells"/> is the last floor's X1-X2 (1 x 2) and <paramref name="doorCell"/> N' = N, south of X1. Then
    /// the only open edge round the area is N'-X1, where the shell's far door and its wall stand (StartAreaEdge); every
    /// other outside edge, X2's north one too, is a wall in the outside cell's paper and height. The start lamp groups,
    /// the door's furnishing keep-clear and the stairwell rules (InStairwell, TransitionExcluded) follow the door's side.
    /// Without stair (the title's strip, C22's one-cell stairwell) exactly SetStartArea as before.
    /// </summary>
    public void SetStartArea(RectInt cells, GridCoord doorCell, bool stair)
    {
        startKeepClear.Clear();
        startArea = cells;
        startDoorCell = doorCell;
        hasStartArea = cells.width > 0 && cells.height > 0;
        startStair = stair && hasStartArea;
        transitionStartStairwell = (cells.width == 1 && cells.height == 1) || startStair;   // TRANSITION (T2): see TransitionExcluded
        floorStartArea = hasStartArea;   // C13 (V7a): DeviceWalled
    }

    /// <summary>The start area is the walkable stair's (SetStartArea with stair): X1-X2 with its door N' on X1's south side.</summary>
    public bool StartIsStair => hasStartArea && startStair;

    /// <summary>
    /// Give the start area back to the map, once the stream rooms are gone.
    /// Only while StartAreaBuilt is false: a chunk built round the rooms keeps
    /// their hole and its walls until it is rebuilt. With an exit area set, the
    /// cells it gives back that lie in the exit lamp hold (which SetExitArea could
    /// not reach while they were reserved) are held Steady now (HoldExitLamps).
    /// A26: with a station, its set piece swaps the south liner for the static
    /// entrance (D's south edge is a data wall from the next build of D's chunk).
    /// </summary>
    public void ClearStartArea()
    {
        // H6 (FrontRoomsMapWorld.PlaySteps.cs): a chunk in flight goes (it may have begun round the area's hole).
        LetGoPlayChunk("the start area is given back");
        var givenBack = startArea;
        var hold = hasStartArea && hasExitArea;
        hasStartArea = false;
        startKeepClear.Clear();
        if (hold) HoldExitLamps(givenBack);
        if (stationSet != null) stationSet.StartAreaCleared();
    }

    public bool HasStartArea => hasStartArea;

    public bool InStartArea(GridCoord cell) =>
        hasStartArea && cell.x >= startArea.xMin && cell.x < startArea.xMax && cell.y >= startArea.yMin && cell.y < startArea.yMax;

    // C22: a one-cell start area is a stairwell (NextFloor: the last floor's X), never the title's stream rooms (a strip
    // five cells wide). Its north line is closed by FrontRoomsStairwell.JoinNextFloor's end wall, which runs only between
    // X's side walls (+-1.42 m), so those walls take their north corners by CornerReach, as every other wall end does.
    // The walkable stair's start area (X1-X2, startStair) is a stairwell too: its far-door wall closes X1's south line between
    // X1's side walls, so those take their corners the same way.
    bool StartAreaIsStairwell => hasStartArea && ((startArea.width == 1 && startArea.height == 1) || startStair);

    /// <summary>
    /// True while a built chunk has geometry shaped by the start area: one that
    /// overlaps it or the ring of cells round it (walls on its west and south
    /// sides belong to the neighbours; wall ends and grades change beside it).
    /// </summary>
    public bool StartAreaBuilt
    {
        get
        {
            if (!hasStartArea) return false;
            foreach (var coord in built.Keys)
            {
                var o = MapGrid.ChunkOrigin(coord);
                // The closed ring Build shapes round the area: its walls, the wall ends that stop short of it, the grades left off beside it.
                if (o.x <= startArea.xMax && startArea.xMin - 1 < o.x + MapGrid.ChunkCells
                    && o.y <= startArea.yMax && startArea.yMin - 1 < o.y + MapGrid.ChunkCells) return true;
            }
            return false;
        }
    }

    /// <summary>True when a column or bulkhead between two cell corners would touch the start area or its edge.</summary>
    bool TouchesStartArea(int x0, int y0, int x1, int y1) =>
        hasStartArea && x1 >= startArea.xMin && x0 <= startArea.xMax && y1 >= startArea.yMin && y0 <= startArea.yMax;

    bool RoomInStartArea(MapChunk data, CellRect room)
    {
        if (!hasStartArea) return false;
        var o = data.Origin;
        return o.x + room.x < startArea.xMax && startArea.xMin < o.x + room.x + room.w
            && o.y + room.y < startArea.yMax && startArea.yMin < o.y + room.y + room.h;
    }

    // ---------- Exit area: X, the EXIT's stairwell cell, left out of the map (C22) ----------

    /// <summary>
    /// C22 (Red, 2026-10-22; plan v2 c22_stairwell_plan_v2.md, D3-D7): leave cell X to the EXIT's stairwell,
    /// through which the run goes one floor deeper. X comes from FrontRoomsExitPlanner.ChooseExit, which reads
    /// the cache alone (chunk-local 1..6 on both axes, outside every room, no key, no column on its corners, off
    /// the start area and its ring, its chunk whole without it), and is set before Begin, like SetStartArea,
    /// so X's chunk is built reserved the first time and never has to be rebuilt for it. Render only, as for the
    /// start area: the generated data is not changed. X gets no floor, ceiling, lamp, key, column, grade,
    /// outlet or furniture, and it is no map to the Relay, the autopilot and hearing (IsBuilt false,
    /// PassageBetween Wall: a Relay-free safe cell, D3); the stairwell object stands in it. Its south edge,
    /// from N = X + (0, -1), is the EXIT door: a map door that swings into X, away from the player who opens it
    /// in N (A12), and is never locked by the zone-key rule (D6; its own lock is ExitLocked, A13's floor key: the game
    /// locks it after this call on a floor-key floor, M3); its west, east and north edges are walls in the outside cells' paper and height (EffectiveEdge). X's chunk never shifts (D5), so what the planner
    /// checked stays true for the floor. Lamps within light range of X are the exit group (ExitLamps). C23 step 1:
    /// the lamps within ExitLampHoldCells of N are held Steady for the floor (HoldExitLamps), and the EXIT door
    /// carries the floor's LIT-locked EXIT sign over its header on N's side, built with X's chunk (ExitSign).
    /// C23 round 3: each build of the EXIT door raises ExitDoorBuilt for the visual dressing; a new exit area
    /// starts unlocked (ExitLocked false, with no ExitLockChanged: no door of it is built yet).
    /// </summary>
    public void SetExitArea(GridCoord cell) => SetExitArea(cell, false);

    /// <summary>
    /// SetExitArea, and with <paramref name="stair"/> the walkable stair's exit area (FrontRoomsExitPlanner.ChooseStairExit;
    /// MAP_GENERATION.md "Walkable stair"): <paramref name="cell"/> is X1 and X2 = X1 + (0, 1) is left out too. N-X1 stays
    /// the only map door (the EXIT); X1-X2 is open inside the stair; every other edge of the pair is a wall in the outside
    /// cell's paper and height. InExitArea, IsReserved, the exit lamp group, the column and fixture keep-outs and the device
    /// rules cover both cells; HoldExitLamps is the same 5 x 5 round N. The planner holds X1 to chunk-local j 1..5, so X2
    /// lies in X1's chunk, the one that never shifts. Without stair exactly SetExitArea as before.
    /// </summary>
    public void SetExitArea(GridCoord cell, bool stair)
    {
        exitCell = cell;
        exitFront = new GridCoord(cell.x, cell.y - 1);
        exitEdge = EdgeId(exitFront, cell);
        hasExitArea = true;
        exitStair = stair;
        exitSeal = ExitSeal.None;
        exitLocked = false;
        ExitLamps = 1f;
        // Only chunk-local 1..6 keeps X's four edges, its corners and N in X's own chunk, the one chunk that never shifts.
        // The walkable stair: X1 at j 1..5, so X2 (j 2..6) and the pair's corners stay in it too.
        var o = MapGrid.ChunkOrigin(MapGrid.ChunkOf(cell));
        int i = cell.x - o.x, j = cell.y - o.y;
        if (i < 1 || i > MapGrid.ChunkCells - 2 || j < 1 || j > MapGrid.ChunkCells - (stair ? 3 : 2))
            Debug.LogWarning("[FrontRoomsMap] Exit cell " + cell + " lies on its chunk's outer row or column (local " + i + ", " + j
                + (stair ? "; the walkable stair's X2 one further north" : "")
                + "): a neighbour chunk builds some of its edges, and that chunk may shift. FrontRoomsExitPlanner never chooses such a cell.");
        RegroupExitLamps();
        HoldExitLamps();
    }

    /// <summary>How far round N, in cells (Chebyshev), the exit lamp hold reaches: a 5 x 5 square of cells centred on N.</summary>
    public const int ExitLampHoldCells = 2;

    /// <summary>
    /// The exit lamp hold (C23 step 1; the visual chat, research/stairwell/10_directions.md 1.3 and 7a, measured in 5.4: with
    /// the lamps round the EXIT Dead, a Relay standing at the door no longer reads against the paper): every map
    /// lamp within ExitLampHoldCells of N is set Steady through the per-cell lamp modes (SetLampMode), so it is
    /// built Steady and a lamp already built turns Steady at once. Like any lamp mode it is kept by cell for the
    /// floor (drops, rebuilds and shifts keep it; NextFloor clears every lamp mode; ClearExitArea leaves it).
    /// Never in X, nor in the start area while it stands (SetLampMode leaves reserved cells alone): the start
    /// area's cells in the 5 x 5 take the hold when ClearStartArea gives them back to the map (<paramref name="only"/>:
    /// just those cells; the title strip on floor 1, the stairwell the floor began in after). A cell whose lamp a
    /// module took out stays dark. The hold is a lamp's temperament only: the C22 blackout (ExitLamps) still takes
    /// these lamps down in the swap, since every one of them lies well within its light's range of X, and a Relay
    /// warning still dips them.
    /// </summary>
    void HoldExitLamps(RectInt? only = null)
    {
        for (var dy = -ExitLampHoldCells; dy <= ExitLampHoldCells; dy++)
        for (var dx = -ExitLampHoldCells; dx <= ExitLampHoldCells; dx++)
        {
            var cell = new GridCoord(exitFront.x + dx, exitFront.y + dy);
            if (only.HasValue && !only.Value.Contains(new Vector2Int(cell.x, cell.y))) continue;
            SetLampMode(cell, ModuleLamp.Steady);
        }
    }

    /// <summary>
    /// Give X back to the map, and forget its seal and its lock (NextFloor does both: the stairwell goes with the
    /// old floor). ExitLocked goes back to false with no ExitLockChanged: the door that was the EXIT is no longer
    /// one (or, in NextFloor, is torn down). A chunk built round X keeps its walls and door until it is rebuilt.
    /// </summary>
    public void ClearExitArea()
    {
        hasExitArea = false;
        exitStair = false;
        exitSeal = ExitSeal.None;
        exitLocked = false;
        ExitLamps = 1f;
        RegroupExitLamps();
    }

    public bool HasExitArea => hasExitArea;

    /// <summary>X, the EXIT's stairwell cell (meaningful while HasExitArea); X1 with the walkable stair.</summary>
    public GridCoord ExitCell => exitCell;

    /// <summary>N = X + (0, -1): the map cell in front of the EXIT door, where the player opens it (meaningful while HasExitArea).</summary>
    public GridCoord ExitFrontCell => exitFront;

    /// <summary>The exit area is the walkable stair's (SetExitArea with stair): X1 = ExitCell and X2 = ExitTurnCell.</summary>
    public bool ExitIsStair => hasExitArea && exitStair;

    /// <summary>X2 = X1 + (0, 1), the walkable stair's turn end (meaningful while ExitIsStair).</summary>
    public GridCoord ExitTurnCell => new GridCoord(exitCell.x, exitCell.y + 1);

    /// <summary>The cells the exit area leaves out: X (1 x 1), or X1-X2 (1 x 2) with the walkable stair; empty without an exit area.</summary>
    public RectInt ExitRect => hasExitArea ? new RectInt(exitCell.x, exitCell.y, 1, exitStair ? 2 : 1) : default;

    public bool InExitArea(GridCoord cell) => hasExitArea && (cell == exitCell || (exitStair && cell.x == exitCell.x && cell.y == exitCell.y + 1));

    /// <summary>
    /// A stairwell cell: this floor's X, or the one-cell start area that was the last floor's X (C22). For readers that
    /// treat both stairwells alike (声音设计's stair room tone). With the walkable stair both are 1 x 2 (X1-X2).
    /// </summary>
    public bool InStairwell(GridCoord cell) => InExitArea(cell) || (StartAreaIsStairwell && InStartArea(cell));

    /// <summary>
    /// A cell the map leaves out: the start area (the title's stream rooms, or on later floors the stairwell the
    /// floor began in) or X (the EXIT's stairwell). No floor, ceiling, lamp, key, column or furniture is built
    /// there, and IsBuilt and PassageBetween treat it as no map.
    /// </summary>
    public bool IsReserved(GridCoord cell) => InStartArea(cell) || InExitArea(cell) || (Cache != null && Cache.IsPoolCell(cell));   // pool family: false with no plan (FrontRoomsMapWorld.Pool.cs)

    /// <summary>The built EXIT door (on the edge N to X), or null when there is no exit area or X's chunk is not built.</summary>
    public Door ExitDoor => hasExitArea ? DoorBetween(exitFront, exitCell) : null;

    // ---------- The floor-1 start group's station (A26 step 3; notes/floor1_start_group_plan.md 4.4, 4.7, 9) ----------

    /// <summary>
    /// The station's own Surfaces (Resources/Surfaces, read with FrontRoomsSurfaces.TryGet): the visual chat's walls 2
    /// Post Room set (61 5). Until the wall and floor exist the station's cells take Level 0's (one warning per
    /// SetStation); the ceiling is Level 0's unless a Station_Ceiling is made (61 5: the same tiles as Level 0).
    /// </summary>
    public const string StationWallSurface = "Station_Wall", StationFloorSurface = "Station_Floor", StationCeilingSurface = "Station_Ceiling";

    /// <summary>
    /// True when this floor's station is planned (M4; research/tutorial/README_V4_FloorHasStation.md): SetStation sets
    /// it before Begin, ClearStation and NextFloor set it back to false, a key take never does. The visual chat's
    /// FrontRoomsStationPresence reads it by reflection at MapRunStarted and FloorChanged, so [Preserve] keeps it
    /// through WebGL's High stripping. Settable for a later floor's station, which needs no carve.
    /// </summary>
    [UnityEngine.Scripting.Preserve]
    public bool FloorHasStation { get; set; }

    /// <summary>
    /// Hold the floor-1 start group (A26): <paramref name="plan"/> is FrontRoomsStartGroup.Plan's on this map's cache
    /// (Ready: its carve on Cache, its EXIT found), <paramref name="module"/> the station module its template came from
    /// (its props and markers; null: none). Call after SetStartArea and before Begin, like SetExitArea. Until
    /// ClearStation or NextFloor:
    /// - FloorHasStation is true;
    /// - the station's cells are drawn in the station's skin (MaterialsOf: their faces, floor and ceiling, so a wall
    ///   between the station and the maze is split, station inside, zone paper outside), E1 and E2 keep their authored
    ///   spans (ArchOpening), and the station's chunk c and X's chunk c' never shift (Stream; the carve's pins);
    /// - wall fixtures keep out of the strip, the station, the corridor and X (FixtureKeepOut), no Relay entry lies in
    ///   the station (RelayEntries), and ReadyAround waits for the station's props (StationReady);
    /// - the set piece (FrontRoomsStationSet, a child of the map) stands for the floor: the module's props, spawned in
    ///   dressBudgetMs slices from Update (all at once with Begin's buildAllNow); the south liner over the stream
    ///   facade; the riser chase in the north-east cell, floor to ceiling, as architecture; and, from ClearStartArea,
    ///   the static entrance. It shows while c or c' is built.
    /// A chunk the carve touches that is already built is rebuilt. False, with a warning and nothing changed, for a
    /// plan that is not Ready or whose carve is not the one on this map's cache.
    /// BS2: a floor below the first holds its station the same way, after NextFloor and SetExitArea, before Begin:
    /// <paramref name="plan"/> is FrontRoomsFloorStation.Plan's (layout.floorStation), which has no start door, liner,
    /// riser or corridor (FrontRoomsStationSet.BuildFloor) and whose walk is the way from the arrival door to the room.
    /// </summary>
    public bool SetStation(StartGroupPlan plan, RoomModuleData module)
    {
        // An earlier station's state goes; the cache keeps the carve Plan just set (ClearStation would take it off).
        ForgetStation();
        if (plan == null || !plan.Ready || Cache == null || Cache.Carve == null || Cache.Carve != plan.mapCarve)
        {
            Debug.LogWarning("[FrontRoomsMap] SetStation: " + (plan == null ? "no plan" : !plan.Ready ? "the plan is not ready (" + (plan.error ?? "no EXIT") + ")"
                : "its carve is not on this map's cache (plan on Cache, then SetStation)") + "; no station.");
            return false;
        }
        hasStation = true;
        station = plan.layout;
        stationModule = module;
        // Red 2026-12-09: the station's key cabinet, shut on floor 1 while the game holds it, else open (before any key is hung below).
        CabinetBegin();
        FloorHasStation = true;
        // D: a new station on the map (a floor's, or a re-plan's on the same floor): the cue driver takes it up again (SyncMapStation).
        StationRevision = StationRevision == int.MaxValue ? 1 : StationRevision + 1;
        // M3: a station with a KeySpot puts the floor under the floor key (ValidateStation demands exactly one, so this
        // is every station in practice; a key-less module never locks the EXIT with no key to open it). A13: Floor 1, whose
        // station this is, has no locked inner doors; nor have the floors below for now (C15's 1 in 3 stays off, BS rows).
        floorKey = StationAnchor(ModuleMarkerKind.KeySpot, out _, out _, out _);
        noInteriorLocks = true;
        stationSkin = StationMaterials();
        stationWalk.Clear();
        if (station.floorStation) { if (plan.walk != null) stationWalk.AddRange(plan.walk); }
        else
            for (var y = station.door.y; y <= station.front.y; y++) stationWalk.Add(new GridCoord(station.door.x, y));
        // The player phone: a new station brings its own charging set (FrontRoomsMapWorld.Phone.cs).
        phoneSet = null;
        stationSet = FrontRoomsStationSet.Create(this, station, module, stationSkin.wall, trim, doorLeaf);
        foreach (var coord in Cache.Carve.Touched)
            if (built.ContainsKey(coord)) RebuildChunk(coord);
        UpdateStationVisibility();
        return true;
    }

    /// <summary>
    /// Forget the station (ChangeFloor before NextFloor; a start that falls back to today's): FloorHasStation false,
    /// the set piece and its architecture gone, and the carve off the cache, so the chunks it touched build raw again
    /// (a built one is rebuilt at once, unless <paramref name="rebuild"/> is false: ChangeFloor's call, right before
    /// NextFloor drops every chunk). A map with no station is left as it is.
    /// </summary>
    public void ClearStation(bool rebuild = true)
    {
        ForgetStation();
        var carve = Cache != null ? Cache.Carve : null;
        if (carve == null) return;
        Cache.ClearCarve();
        if (!rebuild) return;
        foreach (var coord in carve.Touched)
            if (built.ContainsKey(coord)) RebuildChunk(coord);
    }

    // The station's state and set piece, without touching the cache (NextFloor makes a new one).
    void ForgetStation()
    {
        FloorHasStation = false;
        stationKeyTaken = false;
        // The reception gate (FrontRoomsMapWorld.Reception.cs): its doors, the door key and the read go with the station.
        ForgetReception();
        // The station's key cabinet (FrontRoomsMapWorld.ReceptionDesk.cs) goes with it too.
        CabinetForget();
        // M3: the floor key's rule goes with the station, and so does a floor key held (no zone ever holds its identity).
        floorKey = noInteriorLocks = false;
        keysHeld.Remove(FloorKeyZone);
        keysAnnounced.Remove(FloorKeyZone);
        if (!hasStation && stationSet == null) return;
        hasStation = false;
        station = default;
        stationModule = null;
        stationSkin = null;
        stationWalk.Clear();
        if (stationSet != null)
        {
            stationSet.Release();
            // Its colliders out of the physics scene at once (a deferred Destroy would leave them this frame).
            stationSet.gameObject.SetActive(false);
            Kill(stationSet.gameObject);
            stationSet = null;
        }
        phoneSet = null;
    }

    /// <summary>The map holds a station (SetStation): the floor-1 start group's room is carved, skinned and dressed.</summary>
    public bool HasStation => hasStation;

    /// <summary>The station's layout (map cells): D, the footprint, E1 and E2, the corridor, N and X, the strip. Default with no station.</summary>
    public StartGroupLayout StationLayout => station;

    /// <summary>The station's footprint in map cells (x D.x-2..D.x+1, y D.y..D.y+H-1); empty with no station.</summary>
    public RectInt StationRect => hasStation ? new RectInt(station.station.x, station.station.y, station.station.w, station.station.h) : default;

    /// <summary>The cell lies in the station's footprint. False with no station.</summary>
    public bool InStation(GridCoord cell) => hasStation && station.InStation(cell);

    /// <summary>The station's module (its props and markers), or null.</summary>
    public RoomModuleData StationModule => stationModule;

    /// <summary>The station's set piece (props, liner, riser block, static entrance), or null with no station.</summary>
    public FrontRoomsStationSet Station => stationSet;

    /// <summary>True with no station, or once every one of the station's props stands (the start door's hold waits for it, through ReadyAround).</summary>
    public bool StationReady => !hasStation || stationSet == null || stationSet.PropsDone;

    /// <summary>
    /// The walk from the start door to the EXIT, D to N (StationExitWalk[0] is D, the last N): the station's entrance
    /// column up to E1, then the corridor C1..N. Empty with no station. M7's first send keeps off it. On a floor station
    /// (StationLayout.floorStation, BS3) it is the walk from the arrival door to the station instead, the door's cell first,
    /// the station's cell it enters last; the run's first send keeps off that (FrontRoomsMapHunter.FirstSendExcluded).
    /// </summary>
    public IReadOnlyList<GridCoord> StationExitWalk => stationWalk;

    /// <summary>
    /// Where a station marker stands, in world space (the module's first marker of that kind: KeySpot, StationBeacon,
    /// Placard, StationEntrance): its point (x, y, z in the module, from the station's south-west corner), its turn
    /// (the marker's yaw), and its map cell. False with no station or no such marker.
    /// </summary>
    public bool StationAnchor(ModuleMarkerKind kind, out Vector3 position, out Quaternion rotation, out GridCoord cell)
    {
        position = Vector3.zero;
        rotation = Quaternion.identity;
        cell = default;
        if (!hasStation || stationModule == null || stationModule.markers == null) return false;
        foreach (var mk in stationModule.markers)
        {
            if (mk.kind != kind) continue;
            var local = new Vector3(station.station.x * MapGrid.CellSize + mk.x, mk.y, station.station.y * MapGrid.CellSize + mk.z);
            position = transform.TransformPoint(local);
            rotation = transform.rotation * Quaternion.Euler(0f, mk.yaw, 0f);
            cell = CellAt(local);
            return true;
        }
        return false;
    }

    /// <summary>The cell of the station's beacon (the TV; M5 and the wayfinding seed), else the station's north-row axis cell (E1's inside).</summary>
    public GridCoord StationBeaconCell => StationAnchor(ModuleMarkerKind.StationBeacon, out _, out _, out var cell) ? cell : station.e1In;

    /// <summary>
    /// M5: the edge of StationBeaconCell the TV hangs on (0 +x, 1 +z, 2 -x, 3 -z, FrontRoomsWayfinding's dirs), from the
    /// beacon marker's turn and place (RoomModuleData.StationBeaconCell), when that edge is a wall on this map; -1 when the
    /// TV hangs on none (the wayfinding's station cell is then message 0: the TV is in view there), and with no station or
    /// no beacon marker.
    /// </summary>
    public int StationBeaconEdge
    {
        get
        {
            if (!hasStation || stationModule == null || Cache == null || !stationModule.StationBeaconCell(out _, out _, out var edge) || edge < 0) return -1;
            var cell = StationBeaconCell;
            var next = new GridCoord(cell.x + FrontRoomsWayfinding.DirX[edge], cell.y + FrontRoomsWayfinding.DirY[edge]);
            return Cache.Edge(cell, next) == EdgeKind.Wall ? edge : -1;
        }
    }

    /// <summary>
    /// Walking cells from the station's footprint to <paramref name="cell"/> (0 inside it), over passages that are Open
    /// now (PassageBetween: walls, shut doors and glass stop it), at most <paramref name="cap"/> deep: cap + 1 when the
    /// cell lies further or cannot be reached, or with no station. M7's gate: StationPathDistance(player, 3) >= 2.
    /// </summary>
    public int StationPathDistance(GridCoord cell, int cap)
    {
        if (!hasStation) return cap + 1;
        if (InStation(cell)) return 0;
        stationSteps.Clear();
        stationQueue.Clear();
        var s = station.station;
        for (var j = s.y; j < s.y + s.h; j++)
        for (var i = s.x; i < s.x + s.w; i++)
        {
            var c = new GridCoord(i, j);
            stationSteps[c] = 0;
            stationQueue.Enqueue(c);
        }
        while (stationQueue.Count > 0)
        {
            var c = stationQueue.Dequeue();
            var d = stationSteps[c];
            if (d >= cap) continue;
            for (var k = 0; k < 4; k++)
            {
                var n = k == 0 ? new GridCoord(c.x + 1, c.y) : k == 1 ? new GridCoord(c.x - 1, c.y) : k == 2 ? new GridCoord(c.x, c.y + 1) : new GridCoord(c.x, c.y - 1);
                if (stationSteps.ContainsKey(n) || PassageBetween(c, n) != Passage.Open) continue;
                if (n == cell) return d + 1;
                stationSteps[n] = d + 1;
                stationQueue.Enqueue(n);
            }
        }
        return cap + 1;
    }

    /// <summary>
    /// M6's seam (A26, plan 4.10): the station's key was taken, with the take point (world space, on the floor). Raised
    /// once a floor by TakeStationKey. The game sends the Relay's first leg there (FrontRoomsMapHunter.HuntStation) and
    /// M7's gate counts the key (StationKeyIsTaken). M3: the floor key's take (TakeKey, E on "Key · floor") raises it,
    /// after KeyPickupStarted and before KeyTaken (the same call on the instant path), at the KeySpot on the floor; the
    /// TV (V2) and the sound (S4) hear it there. A handler that throws is logged and the next one still runs.
    /// </summary>
    public event Action<Vector3> StationKeyTaken;

    /// <summary>The station's key was taken on this floor (TakeStationKey). False with no station, and from ClearStation, NextFloor or the next SetStation.</summary>
    public bool StationKeyIsTaken => hasStation && stationKeyTaken;

    /// <summary>Where the station's key was taken, on the floor (TakeStationKey's point): the first leg's goal. Meaningful while StationKeyIsTaken.</summary>
    public Vector3 StationTakePoint => stationTakePoint;

    /// <summary>C-1 (游戏视觉's station-look-v1 contract): how far in front of the key the take point stands, along the KeySpot's facing.</summary>
    public const float StationTakeStandOff = .5f;

    /// <summary>
    /// C-1: where the player stands to take the station's key, on the floor: StationTakeStandOff in front of the KeySpot
    /// along its facing (Station_FrontDesk_4x4: the key on the riser's plate at x 10.23, yaw 270, so (9.73, 10.40) in the
    /// room, west of the riser block). False with no station or no KeySpot.
    /// </summary>
    public bool StationTakeSpot(out Vector3 point)
    {
        point = Vector3.zero;
        if (!StationAnchor(ModuleMarkerKind.KeySpot, out var anchor, out var turn, out _)) return false;
        point = anchor + turn * Vector3.forward * StationTakeStandOff;
        point.y = CellCenter(CellAt(transform.InverseTransformPoint(point))).y;
        return true;
    }

    /// <summary>
    /// M6's seam: the station's key is taken at <paramref name="at"/> or, by default, at StationTakeSpot (C-1: 0.5 m in
    /// front of the KeySpot, on the floor; never the north-east cell's middle). Raises StationKeyTaken the first time on a floor. False, with nothing raised, with no station, with no
    /// point and no KeySpot, or once taken. The game's only caller is the floor key's take (TakeKey, M3); a call from
    /// tools raises the event but grants no key (the floor key stays at its KeySpot, StationKeyIsTaken turns true).
    /// </summary>
    public bool TakeStationKey(Vector3? at = null)
    {
        if (!hasStation || stationKeyTaken) return false;
        Vector3 point;
        if (at.HasValue) point = at.Value;
        else if (!StationTakeSpot(out point)) return false;
        stationKeyTaken = true;
        stationTakePoint = point;
        if (StationKeyTaken == null) return true;
        foreach (Action<Vector3> handler in StationKeyTaken.GetInvocationList())
        {
            try { handler(point); }
            catch (Exception e) { Debug.LogException(e); }
        }
        return true;
    }

    // ---------- M3: the floor key (A13, C15 as changed 10-22; notes/a26_group_m3_plan.md 2) ----------

    /// <summary>
    /// M3: the floor key's identity wherever a key is named (keysHeld, KeyPickupStarted, KeyTaken, DoorUnlocked, the
    /// key presenter, the HUD's StubIdentity). Never a zone: zones are named by chunk coordinates.
    /// </summary>
    public static readonly GridCoord FloorKeyZone = new GridCoord(int.MinValue, int.MinValue);

    /// <summary>
    /// The one-line prompts on a floor-key floor (A22, FIX_CARD_VL217 B): the locked door without the floor key, and
    /// with it. The same words as FrontRoomsKeyHud.Strings (Locked + NeedsKey joined; Unlock), which draws them as two
    /// lines whenever it owns the prompt; these show only where it does not (no key HUD, or its vector shader failed).
    /// TR16 (narrative 2026-12-17): the lock says where its key is, SECURITY DESK as the plan and the phone name it; the key HUD
    /// adds "THIS FLOOR'S" on a B floor (FrontRoomsKeyHud.NeedsKeyFor), this fallback keeps LEVEL 0's words on every floor.
    /// </summary>
    public const string LockedNeedsStairKey = "LOCKED  ·  STAIR KEY AT SECURITY DESK", UnlockPrompt = "E  ·  UNLOCK";

    // This floor's locks follow one floor key (M3): SetStation with a KeySpot sets it; ForgetStation clears it.
    bool floorKey;
    // A13: Floor 1 has no locked inner doors (the carved start group is floor 1's); SetStation sets it.
    bool noInteriorLocks;

    /// <summary>
    /// M3 is on for this floor: the floor has a station with a KeySpot (SetStation). Then one floor key lies at the
    /// KeySpot (BuildInto, "Key · floor", look+E like every key), the zone keys are not spawned, the floor key opens the
    /// EXIT and every locked door on the floor (KeyFor, Kind), and its take raises StationKeyTaken (M6). The game locks
    /// the EXIT from the floor's start (SetExitLocked, after SetExitArea). False with no station: every key rule is
    /// today's, unchanged.
    /// </summary>
    public bool FloorKeyRule => floorKey;

    /// <summary>The player holds this floor's floor key (M3). False with no floor key rule.</summary>
    public bool FloorKeyHeld => floorKey && keysHeld.Contains(FloorKeyZone);

    // Q1 B (Red 2026-10-29 17:21): this floor builds no zone keys (ZoneKeysOff). NextFloor clears it; the game sets it again.
    bool zoneKeysOff;

    /// <summary>
    /// Q1 B (Red 2026-10-29 17:21): no zone keys on this floor. The game sets it right after NextFloor (which clears it)
    /// on every floor below a station floor 1, so floors 2 and deeper of a station run build no zone key (BuildInto: no
    /// zone key cube), while their data keeps every key site (the carve hash, L5 and the verification are unchanged)
    /// and no inner door waits for a key that is never built (InteriorDoorsLocked false, whatever the keys flag). The
    /// floor key's rule (FloorKeyRule) is untouched; the EXIT stays unlocked. Set it before the floor's chunks build: a
    /// chunk already built keeps its key until it is rebuilt. False on every floor of a run with no station (today's).
    /// </summary>
    public bool ZoneKeysOff
    {
        get => zoneKeysOff;
        set => zoneKeysOff = value;
    }

    /// <summary>
    /// Inner (not EXIT) doors are locked by the level's rule: doors need keys (the profile's doorsNeedKeys, or
    /// DoorsNeedKeysForTools), except on a floor with no locked inner doors (A13: Floor 1, while the station is held;
    /// Q1 B: a floor with ZoneKeysOff). Equals DoorsNeedKeysForTools with no station and ZoneKeysOff false.
    /// </summary>
    public bool InteriorDoorsLocked => doorsNeedKeys && !noInteriorLocks && !zoneKeysOff;

    /// <summary>The key that opens a locked door for a player in <paramref name="cell"/>: the floor key on a floor-key floor, else that cell's zone key.</summary>
    public GridCoord KeyZoneAt(GridCoord cell) => floorKey ? FloorKeyZone : Cache.ZoneOf(cell).id;

    /// <summary>The player holds the key that opens a locked door from <paramref name="cell"/> (KeyZoneAt). False with no cache.</summary>
    public bool HoldsKeyAt(GridCoord cell) => Cache != null && keysHeld.Contains(KeyZoneAt(cell));

    /// <summary>Tools and tests only: lift Floor 1's "no locked inner doors" (A13) to exercise "the floor key opens every locked door on its floor".</summary>
    public bool NoInteriorLocksForTools
    {
        get => noInteriorLocks;
        set
        {
            if (noInteriorLocks == value) return;
            noInteriorLocks = value;
            TouchPassageRevision();
        }
    }

    /// <summary>
    /// A built chunk holding station cells is registered: the chunk, and its renderers drawn in the station's own
    /// Surfaces (none while those fall back to Level 0's). For the visual chat's rendering layers (61 7). The set
    /// piece's renderers are Station.Renderers. A handler that throws is logged and the next one still runs.
    /// </summary>
    public event Action<GridCoord, IReadOnlyList<Renderer>> StationShellBuilt;

    /// <summary>
    /// Count a collider as the map's architecture (IsArchitecture), like a shell wall: the Relay never walks through
    /// it, even where it passes through furniture (FrontRoomsMapHunter.Ignored). For the set pieces the map builds,
    /// the station's riser block first. Forgotten with UnregisterArchitecture, and all of them on NextFloor.
    /// </summary>
    public void RegisterArchitecture(Collider c)
    {
        if (c != null) setPieceColliders.Add(c);
    }

    public void UnregisterArchitecture(Collider c)
    {
        if (c != null) setPieceColliders.Remove(c);
    }

    /// <summary>Tools and tests: the station's wall and floor materials for the next SetStation (null: the Surfaces, as in play), so the skin split can be told from Level 0's.</summary>
    public void StationSkinForTools(Material wall, Material floor)
    {
        stationWallForTools = wall;
        stationFloorForTools = floor;
    }

    // The station's skin: the walls 2 Surfaces (or the tools' materials), Level 0's lens and lamp, Level 0's ceiling
    // unless the station has its own. Missing wall or floor fall back to Level 0's with one warning.
    ThemeMaterials StationMaterials()
    {
        var wall = stationWallForTools != null ? stationWallForTools : FrontRoomsSurfaces.TryGet(StationWallSurface);
        var floor = stationFloorForTools != null ? stationFloorForTools : FrontRoomsSurfaces.TryGet(StationFloorSurface);
        var ceiling = FrontRoomsSurfaces.TryGet(StationCeilingSurface);
        if (wall == null || floor == null)
            Debug.LogWarning("[FrontRoomsMap] Station surfaces " + (wall == null ? StationWallSurface + " " : "") + (floor == null ? StationFloorSurface + " " : "")
                + "missing (Resources/Surfaces): the station's cells take Level 0's until the visual chat's walls 2 set exists.");
        return new ThemeMaterials
        {
            wall = wall != null ? wall : level0.wall,
            floor = floor != null ? floor : level0.floor,
            ceiling = ceiling != null ? ceiling : level0.ceiling,
            lens = level0.lens,
            lampIntensity = level0.lampIntensity,
            lampColor = level0.lampColor,
        };
    }

    // The materials a cell's own faces, floor, ceiling and lamp take: the station's skin on the station's cells
    // (Cache.SkinOf, the carve's footprint), else its zone's theme. With no station: Theme(zone.theme), as before.
    // Run! (CR-3): a Run! room's cells take the Run finish (runSkin is null with runRooms off).
    ThemeMaterials MaterialsOf(GridCoord cell, ZoneInfo zone) =>
        runSkin != null && Cache.Run != null && Cache.Run.IsRunCell(cell) ? runSkin
        : stationSkin != null && Cache.SkinOf(cell) == MapSkin.Station ? stationSkin : Theme(zone.theme);

    // The set piece shows while the station's chunk c or X's chunk c' is built.
    void UpdateStationVisibility()
    {
        if (stationSet == null) return;
        if (station.floorStation)
        {
            // BS1: the footprint may lie across chunk borders: any pinned chunk built shows it (its neighbours are near enough to see in).
            var show = false;
            if (Cache.Carve != null)
                foreach (var pin in Cache.Carve.Pins) show |= built.ContainsKey(pin);
            stationSet.SetVisible(show);
            return;
        }
        stationSet.SetVisible(built.ContainsKey(station.DoorChunk) || built.ContainsKey(station.ExitChunk));
    }

    // One budget of the station's props (Update, before the rooms' furnishing): false when there is nothing to do.
    bool StepStation()
    {
        if (stationSet == null || stationSet.PropsDone) return false;
        stepWatch.Restart();
        stationSet.StepProps(dressBudgetMs);
        NoteWork("station props");
        return true;
    }

    void RaiseStationShellBuilt(GridCoord coord, BuiltChunk chunk)
    {
        if (!hasStation || StationShellBuilt == null || chunk.root == null) return;
        var o = MapGrid.ChunkOrigin(coord);
        var s = station.station;
        if (s.x >= o.x + MapGrid.ChunkCells || o.x >= s.x + s.w || s.y >= o.y + MapGrid.ChunkCells || o.y >= s.y + s.h) return;
        var own = new List<Renderer>();
        foreach (var r in chunk.root.GetComponentsInChildren<Renderer>(true))
        {
            var m = r.sharedMaterial;
            if (m == null) continue;
            if ((m == stationSkin.wall && m != level0.wall) || (m == stationSkin.floor && m != level0.floor) || (m == stationSkin.ceiling && m != level0.ceiling)) own.Add(r);
        }
        foreach (Action<GridCoord, IReadOnlyList<Renderer>> handler in StationShellBuilt.GetInvocationList())
        {
            try { handler(coord, own); }
            catch (Exception e) { Debug.LogException(e); }
        }
    }

    // ---------- The EXIT sign (C23 step 1, Red 2026-10-22; the visual chat, research/exit_sign/70_lit_lock.md) ----------

    /// <summary>The flat wall sign over the EXIT door, and the end-on blade that takes its place where a corridor runs past the door.</summary>
    public const string ExitSignKit = "Kit_ExitSign", ExitSignEndKit = "Kit_ExitSign_End";

    /// <summary>
    /// The steel frame kit's EXIT sign anchor (10_directions.md 1.2, C23 round 2): Kit_DoorFrame_Steel's exit_sign_p,
    /// at (-0.08, 2.18, 0.5) in its door root (origin the hinge-jamb edge on the wall centre line at the floor; +Z
    /// along the opening; +X the swing (pull) face, so -X is the push face, N's). The map mounts its sign there.
    /// </summary>
    public const string ExitSignFrameKit = "Kit_DoorFrame_Steel", ExitSignAnchor = "exit_sign_p";

    /// <summary>
    /// The sign's bottom over the floor: the anchor's height, 2.18 m (C23 round 2; was 2.674 m, the room stream's
    /// door-header placement). The EXIT frame's head ends at DoorHeight + ExitTrimFace = 2.151 m (F4), so the sign sits
    /// 29 mm over it, its top at 2.392 m (Kit_ExitSign and Kit_ExitSign_End are 0.212 m tall).
    /// </summary>
    public const float ExitSignBottom = 2.18f;

    /// <summary>
    /// The sign's back, from the wall's centre line toward N: the anchor's 0.08 m, which is N's face of the map's
    /// 0.16 m wall (ModuleUnits.WallHalf). The back faces into the wall, so nothing of it shows from N.
    /// </summary>
    public const float ExitSignBack = .08f;

    /// <summary>The sign's diffuser emission (FrontRoomsExitSign.EmissionGain): 2.0 with the steel frame (10_directions.md 1.2 and 5.3: T2 2.44).</summary>
    public const float ExitSignEmissionGain = 2f;

    /// <summary>
    /// The floor's EXIT sign: the LIT-locked sign over the EXIT door on N's side, built with X's chunk (rebuilt with
    /// it, gone when it drops or the floor changes); null while that chunk is not built, or with no exit area.
    /// </summary>
    public FrontRoomsExitSign ExitSign => hasExitArea && built.TryGetValue(MapGrid.ChunkOf(exitCell), out var chunk) && chunk.exitSign != null ? chunk.exitSign : null;

    /// <summary>
    /// The corridor rule, from the edges as built (EffectiveEdge): N's west and east edges both let the player
    /// through (neither a wall nor glass), so the corridor runs past the EXIT door in the side of its wall and the
    /// sign over it is the end-on blade (Kit_ExitSign_End), readable down the corridor both ways; otherwise the
    /// flat sign faces the player coming up to the door. FrontRoomsExitPlanner.CorridorPastDoor reads the same
    /// rule from data (ExitPlan.corridor). False with no exit area.
    /// </summary>
    public bool ExitSignIsEnd => hasExitArea
        && FrontRoomsExitPlanner.Walkable(EffectiveEdge(exitFront, new GridCoord(exitFront.x - 1, exitFront.y)))
        && FrontRoomsExitPlanner.Walkable(EffectiveEdge(exitFront, new GridCoord(exitFront.x + 1, exitFront.y)));

    /// <summary>
    /// Mount the EXIT sign on the EXIT door's header (BuildEdge, as X's chunk builds the door): N's side only, the
    /// side the player comes up to the door from (the door's push face), at the steel frame's exit_sign_p anchor:
    /// centred on the opening, its bottom at ExitSignBottom (on the head trim), its back ExitSignBack from the wall's
    /// centre line (on N's face of the wall), its front facing into N. The end-on blade takes the same mount: its
    /// own origin is the wall plane at its housing bottom (Kit_ExitSign_End "wall" anchor), projecting into N.
    /// Spawned through the kit library like the map's other kits (no colliders), so the library gives it its lamp
    /// driver, which gets EmissionGain 2.0 and is locked LIT (LockLit: never HALF, LOOSE or Dead, and deaf to SetMains:
    /// brownouts, W1 and the title fade never dim it) and dealt Lit with no light of its own; none of its renderers
    /// casts a shadow (10_directions 1.2, the strip fix). X's side gets none: the stairwell carries no EXIT sign
    /// (10_directions 1.2). A wall too low for it gets none either, with a warning (the planner only picks a
    /// Standard N).
    /// </summary>
    FrontRoomsExitSign MountExitSign(BuiltChunk chunk, GridCoord a, GridCoord b, Vector3 start, Vector3 along, float c, float height)
    {
        // across points from a into b; the sign goes on N's face, toward N.
        var across = new Vector3(along.z, 0f, along.x);
        var intoN = a == exitFront ? -across : across;
        var end = ExitSignIsEnd;
        var kit = end ? ExitSignEndKit : ExitSignKit;
        var info = FrontRoomsKitLibrary.GetInfo(kit);
        var signHeight = info != null ? info.Size.y : .2124f;
        if (height < ExitSignBottom + signHeight)
        {
            Debug.LogWarning("[FrontRoomsMap] No EXIT sign over " + a + "-" + b + ": N's wall is " + height.ToString("0.00") + " m, the sign needs "
                + (ExitSignBottom + signHeight).ToString("0.000") + " m. FrontRoomsExitPlanner only picks a Standard N.");
            return null;
        }
        var position = start + along * c + intoN * ExitSignBack + Vector3.up * ExitSignBottom;
        var sign = FrontRoomsKitLibrary.Spawn(kit, chunk.root.transform, position, Quaternion.LookRotation(intoN, Vector3.up), null, false,
            "EXIT sign " + (end ? "end " : "") + a + "-" + b);
        if (sign == null)
        {
            Debug.LogWarning("[FrontRoomsMap] No EXIT sign over " + a + "-" + b + ": the kit " + kit + " is missing.");
            return null;
        }
        // The kit library turns shadows on for kits over 0.3 m (both signs are): the sign casts none.
        foreach (var r in sign.GetComponentsInChildren<Renderer>(true)) r.shadowCastingMode = ShadowCastingMode.Off;
        // The kit library attaches the driver to exit_sign kits; the gain before the lock, which applies it, then the deal.
        var driver = sign.GetComponent<FrontRoomsExitSign>();
        if (driver == null) driver = sign.AddComponent<FrontRoomsExitSign>();
        driver.EmissionGain = ExitSignEmissionGain;
        driver.LockLit = true;
        driver.Configure(0u, FrontRoomsExitSign.Temperament.Lit, null, 0f);
        return driver;
    }

    /// <summary>
    /// The map's trim round a door: render-only boxes on the finished wall (F4, Red 2026-10-30, research/door_frame/20_for_red.md).
    /// A dressed door's frame kit is a sleeve round this trim (steel 50.8 x 11.1 mm, wood 57.2 x 17.5 mm + a 4.8 mm reveal), so
    /// the trim sits inside it. ModuleUnits.TrimFace and TrimProud stay: they also size windows, the stairwell walls, the
    /// station set and ClearOfSwing.
    /// </summary>
    public const float DoorTrimFace = .045f, DoorTrimProud = .008f;

    /// <summary>The EXIT door has no frame kit: this trim is its frame, at the period size (2 in x 7/16 in).</summary>
    public const float ExitTrimFace = .0508f, ExitTrimProud = .0111f;

    /// <summary>
    /// The EXIT door's frame (its two jambs and head trim, built as every door's are) as a renderer of its own under
    /// X's chunk, "EXIT frame N-X", that casts no shadow (C23 round 2; 10_directions.md 1.2: the exit frame and the
    /// sign cast no shadow, the strip fix). It still receives shadows; every other door's frame is unchanged.
    /// Returns the object (C23 round 3: ExitDoorBuilt's "frame"): unscaled, at the chunk root's origin with no turn.
    /// </summary>
    Transform BuildExitFrame(BuiltChunk chunk, GridCoord a, GridCoord b, MeshBuilder trims, float height)
    {
        var go = new GameObject("EXIT frame " + a + "-" + b);
        go.transform.SetParent(chunk.root.transform, false);
        var mesh = AddRenderer(go, trim, trims, chunk.root.transform.position.y + HeightOfClass(HeightClass(height)));
        if (mesh == null) return go.transform;
        chunk.meshes.Add(mesh);
        // H17 (handhelds, FrontRoomsMemoryRelease.On): AddRenderer was its last write and nothing reads it back: no CPU copy.
        FrontRoomsMemoryRelease.Seal(mesh);
        foreach (var r in go.GetComponentsInChildren<Renderer>(true)) r.shadowCastingMode = ShadowCastingMode.Off;
        return go.transform;
    }

    /// <summary>The exit device on the EXIT leaf's push face (10_directions.md 1.2).</summary>
    public const string ExitCrossbarKit = "Kit_ExitDevice_Crossbar";

    /// <summary>
    /// Where the crossbar's latch case stands on the leaf: 1.0 m up, and 0.1 m in from the leaf's latch edge (the
    /// kit's door (-0.022, 1.000, 0.900): 0.1 m in from the 1.0 m opening's latch edge; the map's leaf ends 0.01 m
    /// short of it, DoorLeafGap / 2, so its bar runs 0.89 m to 0.05 m from the hinge jamb).
    /// </summary>
    public const float ExitCrossbarHeight = 1f, ExitCrossbarLatchInset = .1f;

    static bool exitCrossbarMissingLogged;

    /// <summary>The crossbar's name under the EXIT door's leaf rig (C23 round 3: exactly this, so the dressing finds it with leaf.Find).</summary>
    public const string ExitCrossbarName = "EXIT crossbar";

    /// <summary>The name of the EXIT door's leaf rig under its hinge (ExitDoorBuilt's "leaf").</summary>
    public const string ExitLeafRigName = "Leaf rig";

    /// <summary>
    /// The EXIT door's leaf rig (C23 round 2; round 3: every EXIT door has one, crossbar kit or not): an unscaled
    /// object "Leaf rig" under the hinge that PoseLeaf keeps on the leaf child (the swing through the hinge, a jolt,
    /// a crooked hang); shut and still it is the hinge's own frame. Hardware on the leaf hangs here, never on the
    /// cube "Door leaf", which is scaled to the leaf's size.
    /// </summary>
    Transform MountLeafRig(Door door)
    {
        var rig = new GameObject(ExitLeafRigName).transform;
        rig.SetParent(door.hinge, false);
        door.leafRig = rig;
        // A door rebuilt open, broken or crooked: the rig takes the leaf's pose at once.
        PoseLeaf(door);
        return rig;
    }

    /// <summary>
    /// Mount Kit_ExitDevice_Crossbar on the EXIT leaf's push face, N's side (BuildEdge, right after the EXIT sign).
    /// The kit places it at (-0.022, 1.000, 0.900), Euler (0, -90, 0), scale (-1, 1, 1) in its door root: origin the
    /// hinge-jamb edge on the wall's centre line at the floor, +Z along the opening, +X the swing (pull) face. The
    /// map's hinge has the same origin, +Z along the opening and +Y up, but its +X is the push face when the door
    /// swings +1 (the EXIT always does: ExitSwing), so the kit's frame is the hinge's mirrored in X, and the same
    /// placement reads, in the hinge's frame, (+leaf face, 1.0, latch end) at Euler (0, 90, 0), scale (1, 1, 1): the
    /// bar from the latch case toward the hinge (-Z), its face out of the push face (+X), never mirrored (for a door
    /// swinging -1 the frames agree and the kit's own rotation and scale stand). The kit's 0.022 is its own leaf's
    /// face: the map's cube leaf is 0.05 m thick, so the case stands on its face at 0.025, 1.0 m up, its latch end
    /// ExitCrossbarLatchInset in from the leaf's latch edge. It hangs on the door's leaf rig (MountLeafRig, made just
    /// before it), named exactly ExitCrossbarName, so it swings, jolts and hangs crooked with the leaf, and it goes
    /// with X's chunk (dropped, rebuilt, NextFloor). No colliders, no EXAMINE. A missing kit is logged once and skipped
    /// (the leaf rig stays: the dressing hangs on it).
    /// </summary>
    GameObject MountExitCrossbar(Door door, float width)
    {
        if (!FrontRoomsKitLibrary.Has(ExitCrossbarKit))
        {
            if (!exitCrossbarMissingLogged) Debug.LogWarning("[FrontRoomsMap] No crossbar on the EXIT door: the kit " + ExitCrossbarKit + " is missing.");
            exitCrossbarMissingLogged = true;
            return null;
        }
        var rig = door.leafRig != null ? door.leafRig : MountLeafRig(door);
        // The push face is the hinge's +X when the leaf swings +1 (into b for a north edge), its -X when it swings -1.
        var push = door.swing >= 0f ? 1f : -1f;
        var position = new Vector3(push * ModuleUnits.DoorLeafThickness * .5f, ExitCrossbarHeight, width - ModuleUnits.DoorLeafGap * .5f - ExitCrossbarLatchInset);
        var scale = push > 0f ? Vector3.one : new Vector3(-1f, 1f, 1f);
        return FrontRoomsKitLibrary.Spawn(ExitCrossbarKit, rig, position, Quaternion.Euler(0f, 90f * push, 0f), scale, false, ExitCrossbarName, false);
    }

    /// <summary>The EXIT leaf's crossbar (MountExitCrossbar), or null while X's chunk is not built, with no exit area, or with no kit.</summary>
    public Transform ExitCrossbar => hasExitArea && built.TryGetValue(MapGrid.ChunkOf(exitCell), out var chunk) && chunk.exitCrossbar != null ? chunk.exitCrossbar.transform : null;

    // ---------- The EXIT door for the visual dressing, and its lock (C23 round 3, agreed with the visual chat) ----------

    /// <summary>
    /// C23 round 3 (agreed with the visual chat, 10_directions.md 7: a map event instead of more map-spawned kits): the
    /// EXIT door was built, for the dressing that hangs the steel leaf and frame materials, the closer, the NO RE-ENTRY
    /// plate and A13's chain and padlock on it. Arguments (door, hinge, leaf, frame):
    /// <list type="bullet">
    /// <item><description>door: the map's Door for the EXIT edge (N to X), the one ExitDoor returns now.</description></item>
    /// <item><description>hinge: door.hinge, unscaled, on the hinge-jamb edge at the wall's centre line and the floor; +Z
    /// along the opening, +Y up, +X the push face (N's side: the EXIT always swings +1, into X). It turns with the swing
    /// (its shut pose is door.closed), so frame hardware never hangs on it.</description></item>
    /// <item><description>leaf: the door's "Leaf rig" (ExitLeafRigName), an UNSCALED transform under the hinge that the map
    /// keeps on the leaf (PoseLeaf: the swing, a rattle's or a blow's jolt, a broken leaf's crooked hang); shut and still
    /// it is the hinge's own frame. Dressing on the leaf parents here. It is not door.leaf: that is the cube "Door
    /// leaf", scaled to the leaf's size (0.05 m thick), which would stretch anything under it. The map's crossbar is
    /// the rig's child ExitCrossbarName ("EXIT crossbar"; none when its kit is missing).</description></item>
    /// <item><description>frame: the "EXIT frame N-X" object under X's chunk root (the jambs and head trim, C23 round 2),
    /// unscaled, at the chunk root's origin with no turn; it never moves. Its space is the hinge's parent's, so the
    /// door's shut frame there is (door.hinge.localPosition, door.closed). Frame hardware parents here.</description></item>
    /// </list>
    /// When: once for every build of the EXIT edge: X's chunk's first build, RebuildChunk (a module swap), its return
    /// after a drop (a revisit), and every floor's EXIT after NextFloor (SetExitArea, then Begin builds it). BuildEdge
    /// makes the frame, the leaf, the leaf rig, the crossbar and the sign; the event goes out as that chunk's build
    /// completes and it is registered (where WindowBuilt goes out), so ExitDoor, ExitSign, ExitCrossbar and ExitLocked
    /// already answer inside the handler. A chunk whose build throws is undone and raises nothing. Read ExitLocked in
    /// the handler for the lock's state at the build; ExitLockChanged carries later changes.
    /// Lifetime: whatever the handler parents under leaf or frame is destroyed with X's chunk: when the chunk drops out
    /// of range, when it is rebuilt, and when the floor changes (NextFloor). No release event is raised; the next build
    /// makes fresh transforms and raises this again, so a handler dresses every build from scratch (idempotent per
    /// build) and keeps nothing from an earlier one (those objects are destroyed: Unity's == null says so). Subscribe
    /// before Begin: a handler added later hears the next build only.
    /// Handlers are called one at a time; one that throws is logged (Debug.LogException) and never breaks the build,
    /// the map's bookkeeping or the other handlers.
    /// </summary>
    public event Action<Door, Transform, Transform, Transform> ExitDoorBuilt;

    // ExitDoorBuilt for a chunk that built the EXIT edge, one handler at a time (as RaiseWindowBuilt).
    void RaiseExitDoorBuilt(BuiltChunk chunk)
    {
        var door = chunk.exitDoor;
        if (door == null || ExitDoorBuilt == null) return;
        foreach (Action<Door, Transform, Transform, Transform> handler in ExitDoorBuilt.GetInvocationList())
        {
            try { handler(door, door.hinge, door.leafRig, chunk.exitFrame); }
            catch (Exception e) { Debug.LogException(e); }
        }
    }

    /// <summary>
    /// C23 round 3 (A13's lock seam): the EXIT door is locked by its floor key. Locked, it is a locked map door: E rattles
    /// it without the key (UseResult.Rattled with DoorLocked, DoorRattled and the leaf's jolt, which the leaf rig and its
    /// chain follow), TryOpenDoor leaves it and LockedByRule is true for it. No zone key fits it (Kind Locked, KeyFor
    /// none, the zone keys' prompt). M3: on a floor-key floor (FloorKeyRule) the game locks it from the floor's start
    /// (after SetExitArea, before Begin) and the floor key opens it: Describe LockedNeedsStairKey, then with the
    /// key Kind LockedHaveKey, "E  ·  UNLOCK", and E's key turn (the unlock shot) lifts the lock at its commit
    /// (CommitUnlock). False on every floor without a station. Kept by the map, not the door, so rebuilds and
    /// revisits keep it (read it in ExitDoorBuilt). A new or cleared exit area (SetExitArea, ClearExitArea, so every
    /// NextFloor) starts it false with no ExitLockChanged. Separate from the seal (ExitSealing, ExitSealed,
    /// ExitDoorSealed: the leaf latched behind the player at the floor's end), which works locked or not and is not
    /// changed by it. False with no exit area.
    /// </summary>
    public bool ExitLocked => hasExitArea && exitLocked;

    /// <summary>
    /// The EXIT's lock (ExitLocked) changed: the door (null when X's chunk is not built; its next ExitDoorBuilt reads
    /// ExitLocked) and the new state. Raised only on a real change, by SetExitLocked; never by SetExitArea,
    /// ClearExitArea or NextFloor, which put it back to false for a door that is not built yet or is gone. For A13's
    /// chain and padlock (locked: the chain round the crossbar; unlocked: dropped) and their sound. Handlers are
    /// called one at a time; one that throws is logged and never stops the change or the other handlers.
    /// </summary>
    public event Action<Door, bool> ExitLockChanged;

    /// <summary>
    /// A13 / C15's lock seam: lock or unlock the EXIT door (ExitLocked). True when the state changed, with one
    /// ExitLockChanged; false when it was so already (nothing raised), or with no exit area. Locking a door that is open
    /// or opening leaves it so (E still shuts it, the seal still shuts it); shut, it opens for nobody until it is
    /// unlocked. Locking never seals, and the seal never locks. M3: the game locks it on a floor-key floor; the floor
    /// key's committed key turn unlocks it (CommitUnlock: this, then DoorUnlocked, then the open). A direct
    /// SetExitLocked(false) (tools) only lifts the lock, and E opens it as any door.
    /// </summary>
    public bool SetExitLocked(bool locked)
    {
        if (!hasExitArea || exitLocked == locked) return false;
        exitLocked = locked;
        var door = ExitDoor;
        if (ExitLockChanged != null)
            foreach (Action<Door, bool> handler in ExitLockChanged.GetInvocationList())
            {
                try { handler(door, locked); }
                catch (Exception e) { Debug.LogException(e); }
            }
        return true;
    }

    /// <summary>True for the EXIT door (this map's exit edge, whichever chunk build made the Door object).</summary>
    public bool IsExitDoor(Door door) => hasExitArea && door != null && door.edge == exitEdge;

    bool IsExitEdge(GridCoord a, GridCoord b) => hasExitArea && ((a == exitFront && b == exitCell) || (a == exitCell && b == exitFront));

    /// <summary>
    /// The one place the EXIT door's side is decided (D6): it swings into X, away from the player, who opens it
    /// from N (A12's rule, Red 2026-10-22, holds for it before and after the double-acting doors land). X is N's
    /// north neighbour, so the edge is N's north edge, and Door.swing +1 sends a north edge's leaf north, into X.
    /// FixedSwing returns it for the exit edge; nothing else of the door changes.
    /// </summary>
    const float ExitSwing = 1f;

    bool IsExitChunk(GridCoord coord) => hasExitArea && MapGrid.ChunkOf(exitCell) == coord;

    // The sealed EXIT door: no prompt, no kind, nothing on E or from TryOpenDoor, from SealExit on.
    bool IsSealedExit(Door door) => exitSeal != ExitSeal.None && IsExitDoor(door);

    bool RoomHoldsExit(MapChunk data, CellRect room)
    {
        if (!hasExitArea) return false;
        var o = data.Origin;
        // The walkable stair: X2 too (the planner never chooses a pair in a room either).
        return room.Contains(exitCell.x - o.x, exitCell.y - o.y) || (exitStair && room.Contains(exitCell.x - o.x, exitCell.y + 1 - o.y));
    }

    /// <summary>
    /// The start area's rules for a room (not furnished, no Relay entries, its key back at the site cell), and the
    /// same for a room holding X, which FrontRoomsExitPlanner never chooses (a stairwell in a carved room would
    /// stand among its furniture).
    /// </summary>
    bool RoomInReserved(MapChunk data, CellRect room) => RoomInStartArea(data, room) || RoomHoldsExit(data, room);

    /// <summary>True when a column or bulkhead between two cell corners would touch the start area, X, or their edges.</summary>
    bool TouchesReserved(int x0, int y0, int x1, int y1) =>
        TouchesStartArea(x0, y0, x1, y1) || (hasExitArea && x1 >= exitCell.x && x0 <= exitCell.x + 1 && y1 >= exitCell.y && y0 <= exitCell.y + (exitStair ? 2 : 1));

    /// <summary>The chunk holding the cell is built, reserved cells included (IsBuilt is false for those): the stairwell shows itself while X's chunk stands.</summary>
    public bool IsChunkBuiltAt(GridCoord cell) => built.ContainsKey(MapGrid.ChunkOf(cell));

    /// <summary>
    /// The paper the map hangs on a cell's side of its walls (its zone's theme; the map owns the material), for
    /// a wall another object builds where the map leaves a gap: the stairwell's north end wall on the floor
    /// that starts in it, seen from its door cell (FrontRoomsStairwell.JoinNextFloor, C22 D8).
    /// </summary>
    public Material WallPaperOf(GridCoord cell) => MaterialsOf(cell, Cache.ZoneOf(cell)).wall;

    /// <summary>
    /// What crossing the EXIT door costs a sound right now, by the hearing field's door rule (OpeningCostBetween's
    /// for any other door): 0 while it is open past DoorPassableDegrees (or broken), AjarOpening while it is open
    /// short of that, ShutOpening while it is shut (sealed or not); a door whose chunk is not built reads its record.
    /// OpeningCostBetween itself reads N to X as no way (X is no map), so the Relay's hearing adds this to a noise
    /// made inside X, with the step from X to N. Infinity when the map has no exit area.
    /// </summary>
    public float ExitOpeningCost() => hasExitArea ? DoorOpeningCost(exitEdge) : float.PositiveInfinity;

    /// <summary>SealExit was called: the EXIT door is shut, or shutting, for good: no prompt, no kind, nothing on E.</summary>
    public bool ExitSealing => hasExitArea && exitSeal != ExitSeal.None;

    /// <summary>The EXIT door latched after SealExit and is locked: the floor can change.</summary>
    public bool ExitSealed => hasExitArea && exitSeal == ExitSeal.Locked;

    /// <summary>
    /// The EXIT door locked (SealExit): as it latched (right after DoorLatched), or at once when it was already
    /// shut and latched. The door (null when X's chunk is not built, sealed by its record alone) and the middle
    /// of the door's line. The sound layer's lock beat and the game's swap can key on it.
    /// </summary>
    public event Action<Door, Vector3> ExitDoorSealed;

    /// <summary>
    /// The seal (D7): the map shuts the EXIT door for the player, if it is open, and locks it once it has
    /// latched: from this call on, Use, Describe, Kind and TryOpenDoor leave it alone (no prompt, nothing on E),
    /// so nothing opens it again between the call and the latch. A body in the leaf's way holds the shut as a
    /// player's E would (the game only seals with the player well inside X). The shut is a door move like any
    /// other (DoorMoved: the Relay hears it, from N). A door already shut and latched locks at once; one whose
    /// chunk is not built is shut by its record and locked at once (it is rebuilt shut). True when the door is
    /// locked or will lock at its latch; false with no exit area, or for a broken door, which never shuts again
    /// (the Relay never reaches the EXIT door, X being no map to it, so that is only a guard). Option A's floor
    /// key locks it by rule instead (ExitLocked, SetExitLocked: LockedByRule's seam, C23 round 3), which this
    /// neither reads nor changes; this seal is the end of a floor either way.
    /// </summary>
    public bool SealExit()
    {
        if (!hasExitArea) return false;
        if (exitSeal == ExitSeal.Locked) return true;
        var door = ExitDoor;
        if (door == null)
        {
            if (brokenDoors.Contains(exitEdge)) return false;
            openDoors.Remove(exitEdge);
            LockExit(null);
            return true;
        }
        if (door.broken || IsBeingBroken(door)) return false;
        exitSeal = ExitSeal.Shutting;
        // It needs no key, so no key turn ever holds it; none may outlive the seal either way.
        keyTurns.Remove(exitEdge);
        // V5: the map's own move (World), never the player's verb.
        if (door.open) ShutDoor(door, player != null ? player.position : door.position, DoorSwingKind.World);
        else if (door.motion == DoorMotion.None) LockExit(door);
        // Otherwise it is shutting already (or resting on a body on its way shut): its latch locks it (TickSwing).
        return true;
    }

    void LockExit(Door door)
    {
        exitSeal = ExitSeal.Locked;
        ExitDoorSealed?.Invoke(door, door != null ? door.position : CrossingPoint(exitFront, exitCell));
    }

    /// <summary>
    /// Map lamps within their light's range of X (the exit group), held by the game like the start groups: a lamp
    /// with no shadow lights straight through the stairwell's walls, so the blackout swap (D9) takes them down
    /// with the stairwell's own lamp and the floor changes in the dark. 0 is dark, 1 normal; a new or cleared
    /// exit area starts at 1.
    /// </summary>
    public float ExitLamps { get; set; } = 1f;

    bool ExitLampGroup(GridCoord cell, float range)
    {
        if (!hasExitArea) return false;
        var cs = MapGrid.CellSize;
        var cx = (cell.x + .5f) * cs;
        var cz = (cell.y + .5f) * cs;
        var dx = Mathf.Max(exitCell.x * cs - cx, 0f, cx - (exitCell.x + 1) * cs);
        var dz = Mathf.Max(exitCell.y * cs - cz, 0f, cz - (exitCell.y + (exitStair ? 2 : 1)) * cs);
        return dx * dx + dz * dz < range * range;
    }

    // The exit group of the lamps already built (an exit area set or cleared while chunks stand; normally none are).
    void RegroupExitLamps()
    {
        foreach (var chunk in built.Values)
            foreach (var f in chunk.fixtures)
                f.exitGroup = f.light != null && ExitLampGroup(f.cell, f.light.range);
        RefreshForcedShadows();
    }

    // ---------- The walkable stair's forced lamp shadows (contract 60 v1.1 section 4, Light; desktop only) ----------

    /// <summary>
    /// With a walkable-stair exit area the old floor's exit lamps stay lit through the walk down (no blackout on desktop),
    /// and a shadowless map lamp lights straight through the shell's walls. So while the exit area stands, the
    /// ForcedExitShadows exit-group lamps nearest the stair's two cells (within ForcedExitShadowMetres of them, XZ) cast
    /// soft shadows whenever they are lit, whatever their own castsShadow and shadowRadius say. Desktop only (WebGL and
    /// handheld keep their light budgets; WebGL takes the exit lamps to 0 at the seal instead, as C22 does). The pick is
    /// refreshed when the exit area changes and every ForcedShadowRefreshFrames frames while it stands (new chunks bring
    /// new lamps). No lamp is ever forced without a walkable-stair exit area. Tools set ForcedExitShadowsForTools (-1:
    /// from the platform, 0 off, 1 on).
    /// </summary>
    public const int ForcedExitShadows = 6;
    public const float ForcedExitShadowMetres = 10f;
    const int ForcedShadowRefreshFrames = 30;
    public static int ForcedExitShadowsForTools { get; set; } = -1;
    static bool ForcedExitShadowsOn => ForcedExitShadowsForTools >= 0 ? ForcedExitShadowsForTools > 0
        : Application.platform != RuntimePlatform.WebGLPlayer && !FrontRoomsHandheld.Active;
    readonly List<Fixture> forcedPick = new List<Fixture>();
    readonly List<Fixture> forcedWas = new List<Fixture>();
    int forcedShadowFrame;

    /// <summary>How many lamps carry the walkable stair's forced shadows now (tools and tests).</summary>
    public int ForcedShadowLamps
    {
        get
        {
            var count = 0;
            foreach (var chunk in built.Values)
                foreach (var f in chunk.fixtures)
                    if (f.forceShadow) count++;
            return count;
        }
    }

    // Metres (XZ) from a cell's centre to the nearest point of the exit area's rect.
    float ExitRectMetres(GridCoord cell)
    {
        var cs = MapGrid.CellSize;
        var cx = (cell.x + .5f) * cs;
        var cz = (cell.y + .5f) * cs;
        var dx = Mathf.Max(exitCell.x * cs - cx, 0f, cx - (exitCell.x + 1) * cs);
        var dz = Mathf.Max(exitCell.y * cs - cz, 0f, cz - (exitCell.y + (exitStair ? 2 : 1)) * cs);
        return Mathf.Sqrt(dx * dx + dz * dz);
    }

    void RefreshForcedShadows()
    {
        forcedPick.Clear();
        forcedWas.Clear();
        var on = hasExitArea && exitStair && ForcedExitShadowsOn;
        foreach (var chunk in built.Values)
            foreach (var f in chunk.fixtures)
            {
                if (f.forceShadow) forcedWas.Add(f);
                f.forceShadow = false;
                if (on && f.exitGroup && f.light != null && ExitRectMetres(f.cell) <= ForcedExitShadowMetres) forcedPick.Add(f);
            }
        if (forcedPick.Count > 0)
        {
            forcedPick.Sort((a, b) =>
            {
                var c = ExitRectMetres(a.cell).CompareTo(ExitRectMetres(b.cell));
                return c != 0 ? c : a.cell.x != b.cell.x ? a.cell.x.CompareTo(b.cell.x) : a.cell.y.CompareTo(b.cell.y);
            });
            for (var k = 0; k < forcedPick.Count && k < ForcedExitShadows; k++) forcedPick[k].forceShadow = true;
            forcedPick.Clear();
        }
        // M2: a lamp no longer forced hands its shadow to the pick, which keeps it if the lamp is among the nearest or fades it.
        foreach (var f in forcedWas)
        {
            if (f.forceShadow || f.light == null || f.shadowMode == LightShadows.None || !NearestShadows) continue;
            f.shadowShare = 1f;
            f.shadowWanted = false;
            if (!shadowHeld.Contains(f)) shadowHeld.Add(f);
        }
        forcedWas.Clear();
    }

    // ---------- The next floor, in place (C22, D1) ----------

    /// <summary>
    /// C22 (plan v2 D1): go one floor deeper in place. The same map object reseeds instead of a second map being
    /// made, so everything bound to it stays bound (the game's handlers, the Relay, the warning lamps, the door
    /// shot, the sound layer, EXAMINE, the glass kit). Every built chunk goes as a drop takes it (its windows'
    /// WindowReleased, its doors, colliders, lamps and keys forgotten, its meshes freed), out of the physics
    /// scene at once (a deferred Destroy would leave its colliders standing this frame). The furnishing job and
    /// queue are cancelled. Every record of the floor goes: open, broken and unlocked doors, doors being broken,
    /// key turns, broken windows, glass breaks and sash pries, lamp modes, overrides and holds (ambient and look), keys held and announced, dropped
    /// and failed chunks, the start keep-clears, and the exit area with its seal and its lock (ExitLocked back to
    /// false with no ExitLockChanged for the torn-down door; the EXIT dressing went with X's chunk, and the next
    /// floor's EXIT raises ExitDoorBuilt when Begin builds it). Then the profile is taken again
    /// with <paramref name="seed"/> (the run's keys flag, which tools may set for the run, is kept) and a new
    /// cache made (hand-placed modules kept) that generates at <paramref name="tier"/> from its first chunk (the
    /// tier carries over: set before anything probes the cache, D13); the start area is set (floors 2 and up: the
    /// previous X, its door X + (0, 1)); and PassageRevision moves on, so every path cache of the old floor is
    /// stale. The root transform stays where it is (D2: the floor's seed is searched so the root need not move
    /// under the player). Run-wide state stays: KeyPickupNeedsE, the key presenter and turn owner, DoorsPaused,
    /// RelayBody, StreamFocus and the start lamp factors (the game's floor start sets both), the doors' clock,
    /// ShiftedChunks and the map's own materials. The map stops streaming until the caller, having chosen the
    /// floor's EXIT on Cache and set it (SetExitArea), calls Begin(player, false).
    /// </summary>
    public void NextFloor(int seed, int tier, RectInt startArea, GridCoord startDoorCell) => NextFloor(seed, tier, startArea, startDoorCell, false);

    /// <summary>
    /// NextFloor, and with <paramref name="stair"/> the walkable stair's next floor: <paramref name="startArea"/> is the old
    /// X1-X2 (1 x 2) and <paramref name="startDoorCell"/> N' = N, south of X1 (SetStartArea with stair). The map root never
    /// moves (variant B): the game moves the shell and the player up by FloorToFloor instead.
    /// </summary>
    public void NextFloor(int seed, int tier, RectInt startArea, GridCoord startDoorCell, bool stair)
    {
        // H6 (FrontRoomsMapWorld.PlaySteps.cs): the chunk in flight goes, and a floor that stepped has the stair queue's EXIT pieces
        // finished now, before the next floor's first frame.
        PlayStepsFloorEnds();
        // Run! (71 s.9, card 2): one floor deeper for the deck's floor gates and history (the deck itself is the run's).
        runFloor++;
        ForgetBodyDoors();
        // A26: the station and its set piece go with the floor (FloorHasStation false); its carve dies with the old cache.
        ForgetStation();
        // Q1 B: the new floor's zone keys are today's unless the game sets ZoneKeysOff again (before Begin).
        zoneKeysOff = false;
        // The open furnishing job first: what it made goes with its chunk.
        if (currentJob != null) currentJob.Cancel();
        currentJob = null;
        currentRoom = default;
        dressQueue.Clear();
        // Run! (CR-4): the rig lets go of every room it was told about; the new floor's cache plans its own.
        DropRunRoomsAll();
        // As Drop does: unregistered while still listed as built, then forgotten.
        var chunks = new List<BuiltChunk>(built.Values);
        foreach (var chunk in chunks)
        {
            if (chunk.root != null) chunk.root.SetActive(false);
            Unregister(chunk);
        }
        built.Clear();
        // Unregister forgets what each chunk built; these go too, whatever a chunk left behind.
        doorByCollider.Clear();
        doorByEdge.Clear();
        windowByCollider.Clear();
        latchByCollider.Clear();
        shellColliders.Clear();
        setPieceColliders.Clear();
        keyByCollider.Clear();
        fixtureByCell.Clear();
        movingDoors.Clear();
        droppedAt.Clear();
        failedChunks.Clear();
        openDoors.Clear();
        ajarDoors.Clear();
        doorSides.Clear();
        brokenDoors.Clear();
        keptBlows.Clear();
        unlockedDoors.Clear();
        breakingDoors.Clear();
        keyTurns.Clear();
        brokenWindows.Clear();
        glassBreaks.Clear();
        priedWindows.Clear();
        sashHolds.Clear();
        trippedFoils.Clear();
        trippedAlarmDoors.Clear();
        toolAlarmDoors.Clear();
        lampModes.Clear();
        decayDead.Clear();
        floorBands = null;
        floorBandsStation = default;
        // D: the retired bands' held lamps and piles go with the floor.
        ForgetRetiredBands();
        lampOverrides.Clear();
        overridesByCell.Clear();
        ambientHolds.Clear();
        lampHolds.Clear();
        keysHeld.Clear();
        keysAnnounced.Clear();
        ClearExitArea();
        var keys = doorsNeedKeys;
        TakeProfile(Profile, seed);
        doorsNeedKeys = keys;
        CreateCache();
        GenerationTier = tier;
        SetStartArea(startArea, startDoorCell, stair);
        begun = false;
        TouchPassageRevision();
    }

    /// <summary>
    /// Edit-mode build of the chunks around the spawn, used for captures.
    /// Returns the eye position. The caller restores render settings.
    /// </summary>
    public Vector3 BuildForCapture()
    {
        TakeProfile(Profile, Profile.generation.seed);
        CreateCache();
        block = new MaterialPropertyBlock();
        BuildMaterials();
        ApplyRenderSettings();
        var eye = new GameObject("CAPTURE / eye").transform;
        eye.SetParent(transform, false);
        eye.localPosition = SpawnPoint();
        Begin(eye);
        return transform.TransformPoint(SpawnPoint() + Vector3.up * ModuleUnits.PlayerEye);
    }

    void FreeMeshes(BuiltChunk chunk)
    {
        foreach (var mesh in chunk.meshes) Kill(mesh);
        chunk.meshes.Clear();
    }

    // Materials this map made for itself (lens, key, glass, fallbacks): freed with it.
    readonly List<Material> ownedMaterials = new List<Material>();

    Material Own(Material material)
    {
        if (material != null) ownedMaterials.Add(material);
        return material;
    }

    void OnDestroy()
    {
        // Run! (M8): the kit's member hook goes with the map that set it.
        if (runMemberHook != null && FrontRoomsInteractableKit.DoorMemberFromMap == runMemberHook) FrontRoomsInteractableKit.DoorMemberFromMap = null;
        // The reception terminal's static MemoRead hook goes with the map (FrontRoomsMapWorld.ReceptionDesk.cs).
        ReceptionDeskUnhook();
        WallRowsRelease();
        Release();
    }

    /// <summary>
    /// Free the meshes and materials this map made. Runs on destroy in Play
    /// mode; edit-mode tools (the Level Designer preview) call it before
    /// DestroyImmediate, since edit mode never calls OnDestroy here.
    /// </summary>
    public void Release()
    {
        // H6 (FrontRoomsMapWorld.PlaySteps.cs): a chunk in flight is undone first (its collision job completed, its meshes freed).
        LetGoPlayChunk("the map is released");
        foreach (var chunk in built.Values) FreeMeshes(chunk);
        foreach (var material in ownedMaterials) Kill(material);
        ownedMaterials.Clear();
    }

    void CreateCache()
    {
        Cache = new FrontRoomsMapCache(settings, moduleLibrary);
        foreach (var p in placedModules) Cache.Place(p.chunk, p.module, p.x, p.y);
        // Run! (L7): the planner, only with the profile's runRooms on (else today's map, byte for byte).
        if (runRules != null) AttachRunRooms();
        // C13 (V7a): the foil planner, only with the profile's foil on (else today's map, byte for byte); it shares the one
        // trigger budget with the Run! planner (the cache's, made by whichever attaches first: the same profile table).
        if (foilRules != null) Cache.SetFoil(new FrontRoomsFoil(foilRules));
        // C16 (V7b): the alarm-door planner, only with the profile's alarmDoor on (else today's map, byte for byte); the same
        // one budget (Run! rooms keep the first claim on a Standard zone's slot: they are decided when the zone is met).
        if (alarmRules != null) Cache.SetAlarmDoors(new FrontRoomsAlarmDoors(alarmRules));
    }

    /// <summary>
    /// Stamp a room module into chunk <paramref name="chunk"/> with its
    /// south-west cell at chunk-local (x, y), whenever that chunk is built.
    /// Call before the map starts (Awake, BuildForCapture). See RoomModuleStamp.
    /// </summary>
    public void PlaceModule(RoomModuleData module, GridCoord chunk, int x, int y)
    {
        placedModules.Add((module, chunk, x, y));
        Cache?.Place(chunk, module, x, y);
    }

    /// <summary>The Level Designer sets this: module props get a FrontRoomsModulePropTag (module, prop index, room origin).</summary>
    public bool TagModuleProps { get; set; }

    /// <summary>Start the walker or capture eye here (map space) instead of the middle of chunk (0, 0).</summary>
    public void OverrideSpawn(Vector3 mapPosition, float yaw = 0f)
    {
        spawnOverride = mapPosition;
        spawnYaw = yaw;
    }

    static void Kill(UnityEngine.Object target)
    {
        if (target == null) return;
        if (Application.isPlaying) Destroy(target); else DestroyImmediate(target);
    }

    /// <summary>
    /// The test scene shares the game's ambient bounce and haze
    /// (FrontRoomsLook), so the maze looks the same there as in the game.
    /// </summary>
    void ApplyRenderSettings()
    {
        FrontRoomsLook.ApplyAmbient();
        RenderSettings.skybox = null;
    }

    Vector3 SpawnPoint()
    {
        if (spawnOverride.HasValue) return spawnOverride.Value;
        var mid = MapGrid.ChunkCells / 2;
        return new Vector3((mid + .5f) * MapGrid.CellSize, .05f, (mid + .5f) * MapGrid.CellSize);
    }

    /// <summary>Where the player starts: the middle of chunk (0, 0), in world space.</summary>
    public Vector3 SpawnWorldPosition => transform.TransformPoint(SpawnPoint());

    /// <summary>Map cell under a point given in map space (this object's local space).</summary>
    public static GridCoord CellAt(Vector3 mapPosition) =>
        new GridCoord(Mathf.FloorToInt(mapPosition.x / MapGrid.CellSize), Mathf.FloorToInt(mapPosition.z / MapGrid.CellSize));

    /// <summary>Map cell under a world-space point.</summary>
    public GridCoord CellOf(Vector3 worldPosition) => CellAt(transform.InverseTransformPoint(worldPosition));

    GridCoord ChunkOf(Vector3 worldPosition) => MapGrid.ChunkOf(CellOf(worldPosition));

    /// <summary>Centre of a cell on the floor, in world space.</summary>
    public Vector3 CellCenter(GridCoord cell) =>
        transform.TransformPoint(new Vector3((cell.x + .5f) * MapGrid.CellSize, 0f, (cell.y + .5f) * MapGrid.CellSize));

    /// <summary>The cell's chunk is built. Reserved cells never are: the stream rooms, or a stairwell, stand there (IsChunkBuiltAt reads the chunk alone).</summary>
    public bool IsBuilt(GridCoord cell) => !IsReserved(cell) && built.ContainsKey(MapGrid.ChunkOf(cell));

    /// <summary>
    /// The zone a cell belongs to. The start area reads as the zone its door opens onto (Standard Level 0, like
    /// the stream rooms), not the generated zone hidden under it; X reads as N's, the zone its door opens from
    /// (stepping into the stairwell is no new zone).
    /// </summary>
    public ZoneInfo ZoneOf(GridCoord cell) => Cache.ZoneOf(InStartArea(cell) ? startDoorCell : InExitArea(cell) ? exitFront : cell);

    /// <summary>
    /// True for the map's own architecture: chunk walls, floors and ceilings,
    /// doors and glass, and the set pieces it registers (RegisterArchitecture:
    /// the station's riser block). False for furniture and anything else the kits add.
    /// </summary>
    public bool IsArchitecture(Collider c) => c != null && (shellColliders.Contains(c) || doorByCollider.ContainsKey(c) || windowByCollider.ContainsKey(c) || latchByCollider.ContainsKey(c) || setPieceColliders.Contains(c));

    /// <summary>True when two side-by-side cells share a window whose glass is broken: an opening to climb through.</summary>
    public bool IsBrokenWindow(GridCoord a, GridCoord b) =>
        Mathf.Abs(a.x - b.x) + Mathf.Abs(a.y - b.y) == 1 && Cache.Edge(a, b) == EdgeKind.Window && brokenWindows.Contains(EdgeId(a, b));

    /// <summary>True when two side-by-side cells share an open window, its glass broken or its sash pried: an opening to climb through.</summary>
    public bool IsOpenWindow(GridCoord a, GridCoord b) =>
        Mathf.Abs(a.x - b.x) + Mathf.Abs(a.y - b.y) == 1 && Cache.Edge(a, b) == EdgeKind.Window && WindowOpen(EdgeId(a, b));

    /// <summary>C12: this edge's sash has been pried (with WindowBuilt, for the raised-sash pose: its record says only how the glass stands).</summary>
    public bool IsSashPried(long edge) => priedWindows.Contains(edge);

    bool WindowOpen(long edge) => brokenWindows.Contains(edge) || priedWindows.Contains(edge);

    /// <summary>True for the leaf of a door that is open, opening or broken.</summary>
    public bool IsOpenDoorLeaf(Collider c) => c != null && doorByCollider.TryGetValue(c, out var door) && door.open;

    /// <summary>
    /// The v2 §7 cost of crossing a side-by-side edge. This stays separate
    /// from PassageBetween so an opening in motion can measure as Ajar (+4)
    /// before it is wide enough to pass (+0).
    /// </summary>
    public float OpeningCostBetween(GridCoord a, GridCoord b)
    {
        if (Mathf.Abs(a.x - b.x) + Mathf.Abs(a.y - b.y) != 1) return float.PositiveInfinity;
        if (IsReserved(a) || IsReserved(b)) return float.PositiveInfinity;
        switch (Cache.Edge(a, b))
        {
            case EdgeKind.Open:
            case EdgeKind.Arch:
                return 0f;
            case EdgeKind.Door:
                return DoorOpeningCost(EdgeId(a, b));
            case EdgeKind.Window:
                return WindowOpen(EdgeId(a, b)) ? 0f : FrontRoomsMapPathField.ShutOpening;
            default:
                return float.PositiveInfinity;
        }
    }

    // A door's crossing cost as it stands: 0 broken or open past DoorPassableDegrees, Ajar while it is open short of
    // that, Shut otherwise; a door whose chunk is not built reads its record. OpeningCostBetween's and ExitOpeningCost's.
    float DoorOpeningCost(long id)
    {
        if (brokenDoors.Contains(id)) return 0f;
        if (doorByEdge.TryGetValue(id, out var door))
        {
            if (door.broken || door.angle >= DoorPassableDegrees) return 0f;
            return door.open || ajarDoors.Contains(id) ? FrontRoomsMapPathField.AjarOpening : FrontRoomsMapPathField.ShutOpening;
        }
        return openDoors.Contains(id) || ajarDoors.Contains(id) ? FrontRoomsMapPathField.AjarOpening : FrontRoomsMapPathField.ShutOpening;
    }

    public bool HasKeyFor(GridCoord zone) => keysHeld.Contains(zone);

    /// <summary>
    /// A held key is announced: KeyTaken, once per zone. The instant pickup calls it at contact; a key
    /// presenter calls it when the shown key reaches the held pose (KeyPickup.Arrive), or sooner when its
    /// presentation is cut short. A zone the player does not hold, or one already announced: nothing.
    /// </summary>
    public void KeyArrived(GridCoord zone)
    {
        if (keysHeld.Contains(zone) && keysAnnounced.Add(zone)) KeyTaken?.Invoke(zone);
    }

    /// <summary>
    /// The look+E key query (KeyPickupNeedsE): the trigger of a key on <paramref name="ray"/> within
    /// <paramref name="reach"/>, the nearest one, when nothing solid is nearer; null otherwise. Other
    /// triggers are skipped, and so is <paramref name="self"/> (the asking body's own colliders). The game's
    /// aim and the walker use it beside their solid ray (QueryTriggerInteraction.Ignore).
    /// </summary>
    public Collider KeyOnRay(Ray ray, float reach, Transform self)
    {
        if (keyByCollider.Count == 0) return null;
        var count = Physics.RaycastNonAlloc(ray, keyHits, reach, ~0, QueryTriggerInteraction.Collide);
        Collider key = null;
        float keyDistance = float.MaxValue, solid = float.MaxValue;
        for (var i = 0; i < count; i++)
        {
            var c = keyHits[i].collider;
            if (c == null || (self != null && c.transform.IsChildOf(self))) continue;
            if (!c.isTrigger) solid = Mathf.Min(solid, keyHits[i].distance);
            else if (keyByCollider.ContainsKey(c) && keyHits[i].distance < keyDistance)
            {
                key = c;
                keyDistance = keyHits[i].distance;
            }
        }
        return key != null && keyDistance < solid ? key : null;
    }

    void Update()
    {
        if (!begun || player == null) return;
        // A prebuilt slot's own Update, measured for the title-start trace (FrontRooms3DGame.TraceTitleStartFrame).
        long updateBytesFrom = 0;
        if (Prebuilding)
        {
            updateWatch.Restart();
            updateBytesFrom = GC.GetTotalMemory(false);
        }
        UpdateBody();
        if (Prebuilding)
        {
            LastUpdateMs = updateWatch.Elapsed.TotalMilliseconds;
            LastUpdateBytes = GC.GetTotalMemory(false) - updateBytesFrom;
        }
    }

    /// <summary>A prebuilt slot's last Update: its milliseconds and the managed heap's growth over it (the title-start trace; Unity's
    /// Boehm GC reports 0 for GC.GetAllocatedBytesForCurrentThread, so this is GC.GetTotalMemory's difference, at heap-block grain).</summary>
    public double LastUpdateMs { get; private set; }
    public long LastUpdateBytes { get; private set; }
    readonly System.Diagnostics.Stopwatch updateWatch = new System.Diagnostics.Stopwatch();

    void UpdateBody()
    {
        // Surface bevels and the pool's wet band follow FrontRoomsSurfaceDetail.Today (a change rebuilds the built chunks); not while
        // the slot's budgeted build is part way (it would rebuild under it).
        if (!stepBuildActive) PollSurfaceDetail();
        frameWork.Clear();
        workWatch.Restart();
        // A prebuilt slot (Prebuilding) is built only by PrebuildWindow or PrebuildSteps, never by streaming: a streamed chunk
        // would share the budgeted build's state (transition, wallFaces, the pool and bevel passes), and the slot's stand-in never
        // moves, so there is nothing else to build or furnish.
        if (!Prebuilding)
        {
            // H6 (FrontRoomsMapWorld.PlaySteps.cs): on a handheld in play the frame's budget, the chunk in flight and the prefetch
            // row round Stream; elsewhere PlayFrameBegin finds nothing to do and Stream builds as before.
            PlayFrameBegin(Time.deltaTime);
            Stream(ChunkOf(StreamCenter), chunksPerFrame);
            PlayFrameEnd();
            // While the game streams round a focus (the player still in the
            // title's stream room, watching), a heavy chunk build and a room's
            // furniture never share a frame. A26: the station's props, which the start door waits for, come first.
            if (StreamFocus == null || workWatch.Elapsed.TotalMilliseconds < FocusFrameBudgetMs)
                if (!StepStation()) DressNext();
        }
        TickFixtures(Time.deltaTime);
        TickDoors(Time.deltaTime);
        // Run! (CR-2): the alarm's trip test (nothing with runRooms off). A prebuilt slot's stand-in (Prebuilding) trips
        // nothing and takes no key.
        if (Cache.Run != null && !Prebuilding) TickRunRooms();
        if (!Prebuilding) CollectKeys();
        if (frameWork.Length > 0) frameWork.Append(" = ").Append(workWatch.Elapsed.TotalMilliseconds.ToString("0.0")).Append(" ms");
        previousWork = lastWork;
        previousWorkFrame = lastWorkFrame;
        lastWork = frameWork.ToString();
        lastWorkFrame = Time.frameCount;
    }

    // What streaming did in the last Update, for frame-time reports (the autopilot's spikes).
    readonly System.Text.StringBuilder frameWork = new System.Text.StringBuilder();
    readonly System.Diagnostics.Stopwatch workWatch = new System.Diagnostics.Stopwatch(), stepWatch = new System.Diagnostics.Stopwatch();
    string lastWork = "", previousWork = "";
    int lastWorkFrame = -1, previousWorkFrame = -1;

    /// <summary>The chunks built and rooms furnished in the Update of the given frame, with their times; empty when it did neither or is too old.</summary>
    public string WorkInFrame(int frame) => frame == lastWorkFrame ? lastWork : frame == previousWorkFrame ? previousWork : "";

    void NoteWork(string what)
    {
        if (frameWork.Length > 0) frameWork.Append(", ");
        frameWork.Append(what).Append(' ').Append(stepWatch.Elapsed.TotalMilliseconds.ToString("0.0")).Append(" ms");
    }

    void Stream(GridCoord center, int budget)
    {
        scratch.Clear();
        // A prebuilt slot (Prebuilding) keeps every chunk PrebuildWindow built round its still stand-in.
        // H6 (FrontRoomsMapWorld.PlaySteps.cs): a handheld's play drops one chunk a frame instead, farthest first (PlayDrop).
        if (!Prebuilding && !playStepping)
        {
            foreach (var coord in built.Keys)
                if (Mathf.Abs(coord.x - center.x) > buildRadius || Mathf.Abs(coord.y - center.y) > buildRadius) scratch.Add(coord);
            foreach (var coord in scratch) Drop(coord);
            failedChunks.RemoveWhere(c => Mathf.Abs(c.x - center.x) > buildRadius || Mathf.Abs(c.y - center.y) > buildRadius);
        }
        if (playStepping) PlayDrop();
        // Nearest ring first, so the chunk the player walks into is never the one still waiting.
        // H6: a handheld's play also reaches the prefetch row one ring out (playPrefetchRing is 0 everywhere else).
        for (var ring = 0; ring <= buildRadius + playPrefetchRing && budget > 0; ring++)
        for (var dy = -ring; dy <= ring && budget > 0; dy++)
        for (var dx = -ring; dx <= ring && budget > 0; dx++)
        {
            if (Mathf.Max(Mathf.Abs(dx), Mathf.Abs(dy)) != ring) continue;
            var coord = new GridCoord(center.x + dx, center.y + dy);
            if (built.ContainsKey(coord) || failedChunks.Contains(coord)) continue;
            // H6: on a handheld in play a chunk not needed now waits for the chunk in flight, or becomes it (PlayStepFor).
            var play = playStepping ? PlayStepFor(coord, ring) : 0;
            if (play < 0) continue;
            // Decision 2: a chunk the player left long enough ago comes back
            // rearranged. It is always at least one chunk (24 m) away when it
            // is rebuilt, so the change is never seen. C22 (D5): X's chunk
            // never shifts: X stays a cell that passed the planner's rules (no
            // room, key or column there, and its chunk whole without it) for
            // as long as the floor lasts. A26: nor do the carve's pins (the
            // station's chunk and X's), which keep the revision it was planned on.
            var shifted = false;
            if (droppedAt.TryGetValue(coord, out var left) && Time.time - left >= shiftAfterSeconds && !IsExitChunk(coord) && !Cache.IsPinned(coord))
            {
                Cache.Shift(coord);
                ShiftedChunks++;
                // D: a retired band's lamps and piles held for this chunk end with its old interior.
                RetiredBandsShifted(coord);
                shifted = true;
            }
            droppedAt.Remove(coord);
            // A97 item 6: the territory lamps release this chunk's circuits and work its partition out again (after the map's
            // own bookkeeping for the shift; a handler that throws is logged).
            if (shifted) RaiseChunkShifted(coord);
            stepWatch.Restart();
            if (play > 0) { PlayBegin(coord); continue; }
            Build(coord);
            NoteWork("chunk " + coord);
            // H6: a chunk built at once while a handheld steps: its time counts against the frame's budget; X's EXIT dressed whole.
            if (playStepping) PlayBuiltAtOnce(coord);
            budget--;
        }
    }

    // ChunkShifted one handler at a time (as RaiseExitDoorBuilt): a handler that throws is logged and never breaks the stream,
    // the shift's bookkeeping or the other handlers.
    void RaiseChunkShifted(GridCoord chunk)
    {
        if (ChunkShifted == null) return;
        foreach (Action<GridCoord> handler in ChunkShifted.GetInvocationList())
        {
            try { handler(chunk); }
            catch (Exception e) { Debug.LogException(e); }
        }
    }

    void Drop(GridCoord coord)
    {
        if (!built.TryGetValue(coord, out var chunk)) return;
        Unregister(chunk);
        built.Remove(coord);
        droppedAt[coord] = Time.time;
        TouchPassageRevision();
        UpdateStationVisibility();
        // Run! (CR-4): a room with a chunk gone is let go (the rig drops its lamps); nothing with runRooms off.
        if (Cache.Run != null) DropRunRooms(coord);
    }

    /// <summary>Forget a chunk's doors, windows and shell colliders, and free its meshes and objects.</summary>
    void Unregister(BuiltChunk chunk)
    {
        foreach (var f in chunk.fixtures)
            if (fixtureByCell.TryGetValue(f.cell, out var current) && current == f) fixtureByCell.Remove(f.cell);
        foreach (var door in chunk.doors)
        {
            movingDoors.Remove(door);
            if (doorByEdge.TryGetValue(door.edge, out var current) && current == door) doorByEdge.Remove(door.edge);
            if (door.leaf != null) doorByCollider.Remove(door.leaf);
        }
        if (chunk.root != null)
            foreach (var c in chunk.root.GetComponentsInChildren<Collider>(true))
            {
                windowByCollider.Remove(c);
                latchByCollider.Remove(c);
                shellColliders.Remove(c);
                keyByCollider.Remove(c);
            }
        // The glass kit cleans up after the map's own bookkeeping, while the objects still exist.
        foreach (var window in chunk.windows) RaiseWindowReleased(window);
        FreeMeshes(chunk);
        if (chunk.root != null) Kill(chunk.root);
    }

    /// <summary>Tools and tests: make the build of the chunks it returns true for throw, to check the guard round Build.</summary>
    public Func<GridCoord, bool> FailBuildForTools { get; set; }

    ThemeMaterials Theme(ZoneTheme theme) => theme == ZoneTheme.Office ? office : PoolRules.IsPool(theme) ? PoolTheme(theme) : level0;

    /// <summary>
    /// Build one chunk. A build that throws is undone (nothing half built
    /// stays registered or in the scene), logged, and the chunk is left out
    /// until it leaves the build radius, instead of being tried again every frame.
    /// </summary>
    void Build(GridCoord coord)
    {
        var chunk = new BuiltChunk();
        try
        {
            BuildInto(coord, chunk);
        }
        catch (Exception e)
        {
            FailBuild(coord, chunk, e);
            return;
        }
        // Announced once the chunk is registered, outside the guard round the build.
        var announce = AnnounceSteps(coord, chunk);
        while (announce.MoveNext()) { }
    }

    // A build that threw: undone (nothing half built stays registered or in the scene), logged, and left out until it leaves range.
    void FailBuild(GridCoord coord, BuiltChunk chunk, Exception e)
    {
        Unregister(chunk);
        built.Remove(coord);
        failedChunks.Add(coord);
        Debug.LogError("[FrontRoomsMap] Chunk " + coord + " failed to build and is left out until it leaves range: " + e);
    }

    // A built chunk's announcements, one step each (Build runs them through; the slot's budgeted build, PrebuildSteps, a frame's
    // budget at a time).
    IEnumerator AnnounceSteps(GridCoord coord, BuiltChunk chunk)
    {
        foreach (var window in chunk.windows)
        {
            StepIs("window dressed and announced", coord);
            RaiseWindowBuilt(window);
            yield return null;
        }
        // C23 round 3: the EXIT door, with its leaf rig, crossbar, frame and sign all standing (BuildEdge).
        StepIs("EXIT door announced", coord);
        RaiseExitDoorBuilt(chunk);
        yield return null;
        // A26: the station's shell for the rendering layers, and the set piece shown with c or c'.
        StepIs("station shell, Run! rooms and chunk announced", coord);
        RaiseStationShellBuilt(coord, chunk);
        UpdateStationVisibility();
        TouchPassageRevision();
        // Run! (CR-4): a room whose chunks are both built is announced (RunRoomBuilt); nothing with runRooms off.
        if (Cache.Run != null) AnnounceRunRooms(coord);
        // C (lost-player help, FrontRoomsMapWorld.LostSheet.cs): a seen evacuation sheet on this chunk's wall hangs again.
        RaiseChunkBuiltAt(coord);
    }

    // One chunk, built at once (streaming, Begin's build-all, PrebuildWindow, the tools): BuildSteps run through.
    void BuildInto(GridCoord coord, BuiltChunk chunk)
    {
        var steps = BuildSteps(coord, chunk, false);
        while (steps.MoveNext()) { }
    }

    /// <summary>
    /// One chunk's build as steps (技术美术's split, 12-05, for the slot built behind the running title): the chunk's data, every
    /// cell, the transition kits and the pool pass, each renderer, the collision, the keys, the Relay entries, the grades and the
    /// wall fixtures, with a yield between them. BuildInto runs it through in one call, so a streamed chunk is built exactly as
    /// before. With <paramref name="stepped"/> (PrebuildSteps), each renderer's mesh is uploaded to the GPU at once and the
    /// collision is cooked on a worker (Physics.BakeMesh) before it is assigned; a yield of <see cref="EndFrame"/> asks the frame
    /// driver to stop for this frame. Throws as BuildInto did (the caller undoes the chunk).
    /// </summary>
    IEnumerator BuildSteps(GridCoord coord, BuiltChunk chunk, bool stepped)
    {
        StepIs("chunk data", coord);
        const int n = MapGrid.ChunkCells;
        var cs = MapGrid.CellSize;
        var data = Cache.Get(coord);
        var origin = new Vector3(coord.x * MapGrid.ChunkSize, 0f, coord.y * MapGrid.ChunkSize);
        chunk.root = new GameObject("Chunk " + coord + " · revision " + data.revision);
        chunk.root.transform.SetParent(transform, false);
        chunk.root.transform.localPosition = origin;
        if (FailBuildForTools != null && FailBuildForTools(coord)) throw new InvalidOperationException("tools: forced build failure");
        yield return null;

        // One set of meshes per 6 m block and ceiling height, so each renderer
        // can carry its own _CeilingHeight for the surface shader's grime band.
        const int blocks = n / BlockCells;
        const int heights = 3;
        var builders = new Dictionary<Material, MeshBuilder>[blocks * blocks * heights];
        for (var b = 0; b < builders.Length; b++) builders[b] = new Dictionary<Material, MeshBuilder>();
        MeshBuilder Get(int blockIndex, Material material)
        {
            if (!builders[blockIndex].TryGetValue(material, out var builder)) builders[blockIndex][material] = builder = new MeshBuilder();
            return builder;
        }
        var collision = new MeshBuilder();
        poolCollision = Cache.HasPool ? collision : null;   // pool family: read only by the pool pass (FrontRoomsMapWorld.Pool.cs)
        BeginBevelChunk(collision);   // surface bevels (FrontRoomsMapWorld.Bevel.cs): on unless FrontRoomsSurfaceDetail.Today or WebGL
        wallFaces.Clear();
        int BlockOf(int i, int j, float ceiling) => (i / BlockCells + j / BlockCells * blocks) * heights + HeightClass(ceiling);

        void Solid(int blockIndex, Material material, Vector3 center, Vector3 size, float repeat)
        {
            Get(blockIndex, material).Box(center, size, origin, repeat);
            collision.Box(center, size, origin, 1f);
        }

        // TRANSITION (T4a): the level-transition kits for this chunk; null when they are off (the map builds as before).
        // Render-only props never stand in a room Furnish dresses (its own test: RoomInReserved, C22), a module room,
        // another chunk's room, or a cell the kits leave alone. A26: the carve dropped every room over the station, so
        // rooms[] no longer knows it; TransitionExcluded does. C33: a Tall hall behind its arch is a room like any other.
        bool TransitionFurnished(GridCoord at)
        {
            int li = at.x - data.Origin.x, lj = at.y - data.Origin.y;
            if (li < 0 || lj < 0 || li >= n || lj >= n || TransitionExcluded(at)) return true;
            for (var r = 0; r < data.rooms.Length; r++)
                if (data.rooms[r].Contains(li, lj) && (data.ModuleOf(r) != null || (data.RoomIntact(r) && Cache.Generator.Uniform(data, data.rooms[r]) && !RoomInReserved(data, data.rooms[r]))))
                    return true;
            return false;
        }
        transition = FrontRoomsTransitionKit.BeginChunk(TransitionView(), coord, chunk.root.transform, BlockOf, blk => HeightOfClass(blk % heights),
            (c, s) => collision.Box(c, s, origin, 1f), TransitionFurnished);

        for (var j = 0; j < n; j++)
        for (var i = 0; i < n; i++)
        {
            StepIs("cell floor and east edge", coord, i + j * n);
            var index = MapGrid.LocalIndex(i, j);
            var cell = data.Cell(i, j);
            var zone = Cache.ZoneOf(cell);
            // A26: a station cell takes the station's skin (MaterialsOf), its zone stays Level 0.
            var theme = MaterialsOf(cell, zone);
            var height = MapGrid.CeilingHeight(data.height[index]);
            var b = BlockOf(i, j, height);
            var cellCenter = new Vector3((i + .5f) * cs, 0f, (j + .5f) * cs);
            // The title's stream rooms stand in the start area, and the EXIT's stairwell in X: no map there.
            var reserved = IsReserved(cell);
            if (!reserved)
            {
                // TRANSITION (T4b): a Level 0 cell of a renovated crossing is built in pieces by the kit (render only); collision keeps both full slabs.
                if (transition != null && transition.TakesCell(cell, new Vector3(i * cs, 0f, j * cs), height, b, theme.floor, theme.ceiling))
                {
                    collision.Box(cellCenter + Vector3.down * (ModuleUnits.FloorSlab * .5f), new Vector3(cs, ModuleUnits.FloorSlab, cs), origin, 1f);
                    collision.Box(cellCenter + Vector3.up * (height + ModuleUnits.CeilingSlab * .5f), new Vector3(cs, ModuleUnits.CeilingSlab, cs), origin, 1f);
                }
                else
                {
                    Solid(b, theme.floor, cellCenter + Vector3.down * (ModuleUnits.FloorSlab * .5f), new Vector3(cs, ModuleUnits.FloorSlab, cs), CarpetRepeat);
                    Solid(b, theme.ceiling, cellCenter + Vector3.up * (height + ModuleUnits.CeilingSlab * .5f), new Vector3(cs, ModuleUnits.CeilingSlab, cs), CeilingRepeat);
                }
            }

            // East and north edges of every cell. Chunk borders on the east and
            // north belong to this chunk; west and south ones to the neighbour.
            var east = new GridCoord(cell.x + 1, cell.y);
            var north = new GridCoord(cell.x, cell.y + 1);
            var eastZone = Cache.ZoneOf(east);
            var northZone = Cache.ZoneOf(north);
            var eastHeight = Mathf.Max(height, MapGrid.CeilingHeight(eastZone.height));
            var northHeight = Mathf.Max(height, MapGrid.CeilingHeight(northZone.height));
            Material eastA = theme.wall, eastB = MaterialsOf(east, eastZone).wall, northA = theme.wall, northB = MaterialsOf(north, northZone).wall;
            var eastKind = ReservedEdge(data.east[index], cell, east, false, ref eastHeight, ref eastA, ref eastB);
            var northKind = ReservedEdge(data.north[index], cell, north, true, ref northHeight, ref northA, ref northB);
            // A wall's ends reach half a thickness past its corner, except into the start area.
            // The start area's side walls also stop on the door line, where the stream room's end wall closes the corner.
            // (X is one cell: no wall of its own runs inside it, and its north wall closes its corners.)
            // C22: a stairwell's start area (floors 2+) is closed by its own end wall, which stops between its side
            // walls: they end at their north corners like any wall (CornerReach), so no notch is left there.
            var startSide = InStartArea(cell) != InStartArea(east) && !StartAreaIsStairwell;
            // N1/B0.2: a height-border wall face is assigned to its own block so the
            // grime band uses that side's ceiling height. -1 keeps the edge's block.
            // An edge of a reserved cell keeps one block: its walls take the outside cell's height.
            var sideBlocks = FrontRoomsTransitionKit.B0 && !IsReserved(cell);
            var eastSide = sideBlocks && !IsReserved(east);
            var northSide = sideBlocks && !IsReserved(north);
            BuildEdge(chunk, eastKind, cell, east, new Vector3((i + 1) * cs, 0f, j * cs), Vector3.forward,
                eastHeight, eastA, eastB, BlockOf(i, j, eastHeight), Get, Solid, origin,
                !BothInStartArea(new GridCoord(cell.x, cell.y - 1), new GridCoord(cell.x + 1, cell.y - 1)),
                !BothInStartArea(new GridCoord(cell.x, cell.y + 1), new GridCoord(cell.x + 1, cell.y + 1)) && !(startSide && cell.y + 1 == startArea.yMax),
                eastSide ? BlockOf(i, j, height) : -1, eastSide ? BlockOf(i, j, MapGrid.CeilingHeight(eastZone.height)) : -1,
                data, wallFaces);
            // A door or window and its kit dressing is the heaviest part of a cell (技术美术 12-05: cell steps of 35-87 ms): each edge
            // its own step.
            yield return null;
            StepIs("cell north edge", coord, i + j * n);
            BuildEdge(chunk, northKind, cell, north, new Vector3(i * cs, 0f, (j + 1) * cs), Vector3.right,
                northHeight, northA, northB, BlockOf(i, j, northHeight), Get, Solid, origin,
                !BothInStartArea(new GridCoord(cell.x - 1, cell.y), new GridCoord(cell.x - 1, cell.y + 1)),
                !BothInStartArea(new GridCoord(cell.x + 1, cell.y), new GridCoord(cell.x + 1, cell.y + 1)),
                northSide ? BlockOf(i, j, height) : -1, northSide ? BlockOf(i, j, MapGrid.CeilingHeight(northZone.height)) : -1,
                data, wallFaces);
            transition?.Corner(cell);   // TRANSITION (T4c): this cell's south-west lattice point (each point once)
            yield return null;
            StepIs("cell column and lamp", coord, i + j * n);

            if (!reserved && data.pillar[i + j * (n + 1)] && !TouchesReserved(cell.x, cell.y, cell.x, cell.y))
            {
                // No column, cove or bulkhead reaches into the start area or X.
                var style = data.pillarStyle[i + j * (n + 1)];
                if (TouchesReserved(cell.x, cell.y, cell.x + 2, cell.y)) style &= unchecked((byte)~MapChunk.ColumnBeamEast);
                if (TouchesReserved(cell.x, cell.y, cell.x, cell.y + 2)) style &= unchecked((byte)~MapChunk.ColumnBeamNorth);
                BuildColumn(style, new Vector3(i * cs, 0f, j * cs), height, zone.theme, theme, b, Get, Solid, origin);
            }

            if (!reserved) BuildFixture(chunk, cell, cellCenter, height, theme, data.lamp[index], data.tier, BackOfHouse(data, i, j));
            yield return null;
        }

        // TRANSITION (T4d): the kits' pieces join the blocks, their own renderers and props are made, and each
        // free post gets a collider box (LT16 default; the only collision the kits add).
        StepIs("transition kits and pool", coord);
        if (transition != null)
        {
            foreach (var post in transition.Finish((blk, m, c, s, r) => Get(blk, m).Box(c, s, origin, r), (blk, m, v, nn, uv, t) => Get(blk, m).Append(v, nn, uv, t), chunk.meshes))
                collision.Box(post.center, post.size, origin, 1f);
            transition = null;
            yield return null;
        }

        // Pool family: the pool cells' floors, ceilings, water, lamps, columns and stand-ins (no plan: never called).
        if (Cache.HasPool)
        {
            BuildPoolChunk(chunk, data, BlockOf, Get, Solid, collision, origin);
            yield return null;
        }

        for (var b = 0; b < builders.Length; b++)
        {
            if (builders[b].Count == 0) continue;
            var ceiling = HeightOfClass(b % heights);
            var go = new GameObject("Block " + b / heights + " · " + ceiling.ToString("0.0") + " m");
            go.transform.SetParent(chunk.root.transform, false);
            foreach (var pair in builders[b])
            {
                StepIs("renderer", coord, b);
                var mesh = AddRenderer(go, pair.Key, pair.Value, chunk.root.transform.position.y + ceiling);
                if (mesh != null)
                {
                    chunk.meshes.Add(mesh);
                    // The slot's build: the vertex buffers reach the GPU now, not at the first draw after Space (the CPU copy stays).
                    // H17 (handhelds, FrontRoomsMemoryRelease.On), both paths: sealed after its last write, uploaded now with no CPU
                    // copy kept (nothing reads a block's vertices back; the collision below keeps its own readable mesh).
                    if (FrontRoomsMemoryRelease.On) FrontRoomsMemoryRelease.Seal(mesh);
                    else if (stepped) mesh.UploadMeshData(false);
                }
                yield return null;
            }
        }
        StepIs("collision", coord);
        var col = new GameObject("Collision");
        col.transform.SetParent(chunk.root.transform, false);
        var shell = col.AddComponent<MeshCollider>();
        var shellMesh = collision.ToCollisionMesh("Chunk collision " + coord);
        chunk.meshes.Add(shellMesh);
        if (stepped)
        {
            // Cooked on a worker (Physics.BakeMesh is thread-safe), so the assignment below finds the cooking done and the main
            // thread pays almost nothing (技术美术 12-05). AbortPrebuildSteps completes the job before the mesh can go.
            stepBake = new BakeJob { mesh = shellMesh.GetEntityId(), options = shell.cookingOptions }.Schedule();
            stepBaking = true;
            while (!stepBake.IsCompleted) yield return EndFrame;
            stepBake.Complete();
            stepBaking = false;
        }
        shell.sharedMesh = shellMesh;
        shellColliders.Add(shell);
        yield return null;

        StepIs("keys", coord);
        SpawnKeyHost(chunk, data);   // D1.6 (contract M3): the key's host on every build, held key or not
        // M3: a floor-key floor has no zone keys (the data keeps them: the carve hash, L5 and the verification are unchanged).
        // Q1 B: nor has a floor below a station floor (ZoneKeysOff).
        if (data.hasKey && !floorKey && !zoneKeysOff && !keysHeld.Contains(data.ownZone.id))
        {
            // A key spot in a room the start area cuts (not furnished, maybe under the stream rooms): back to the site cell.
            var atSpot = data.keySpot && !KeyRoomInStartArea(data);
            if (!IsReserved(atSpot ? data.keyCell : data.keySiteCell)) SpawnKey(chunk, data, atSpot);
        }
        yield return null;
        // M3: the floor key at the station's KeySpot, in the chunk holding that cell (c or c', both pinned), until taken: a
        // drop or a rebuild brings it back once, never twice.
        // Red 2026-12-09: a shut key cabinet holds no key (floor 1's until the sign-in; FrontRoomsMapWorld.ReceptionDesk.cs).
        if (floorKey && !CabinetShutNow && !keysHeld.Contains(FloorKeyZone) && StationAnchor(ModuleMarkerKind.KeySpot, out var floorKeyAt, out var floorKeyTurn, out var floorKeyCell)
            && MapGrid.ChunkOf(floorKeyCell) == coord)
            SpawnFloorKey(chunk, floorKeyAt, floorKeyTurn);
        // The reception gate (FrontRoomsMapWorld.Reception.cs): the door key on the SECURITY counter, until taken.
        StepIs("door key and relay entries", coord);
        SpawnDoorKeyIn(chunk, coord);
        RegisterRelayEntries(chunk, data);
        yield return null;
        StepIs("zone grades and pool looks", coord);
        AddZoneGrades(chunk, data);
        AddPoolLooks(chunk, data);
        yield return null;
        StepIs("wall fixtures", coord);
        if (!Cache.HasPool || !PoolChunkHasCells(data)) FrontRoomsWallFixtures.Install(chunk.root.transform, wallFaces, Cache.Generator.Seed, data, FixtureKeepOut(coord), chunk.meshes);
        yield return null;
        StepIs("furnishing queue", coord);
        Furnish(chunk, data);
        built[coord] = chunk;
    }

    static readonly int CeilingHeightId = Shader.PropertyToID("_CeilingHeight");

    static int HeightClass(float ceiling) => ceiling < 2.65f ? 0 : ceiling < 4f ? 1 : 2;
    static float HeightOfClass(int c) => c == 0 ? ModuleUnits.LowCeiling : c == 1 ? ModuleUnits.StandardCeiling : ModuleUnits.TallCeiling;

    /// <summary>
    /// A shell renderer. <paramref name="ceilingWorldY"/> is the world height
    /// of its ceiling plane: the surface shader grimes the 1.6 m under it.
    /// </summary>
    Mesh AddRenderer(GameObject parent, Material material, MeshBuilder builder, float ceilingWorldY)
    {
        if (builder.vertices.Count == 0 || material == null) return null;
        var go = new GameObject(material.name);
        go.transform.SetParent(parent.transform, false);
        var mesh = builder.ToMesh(parent.name + " " + material.name, NeedsTangents(material));
        go.AddComponent<MeshFilter>().sharedMesh = mesh;
        var r = go.AddComponent<MeshRenderer>();
        r.sharedMaterial = material;
        r.shadowCastingMode = ShadowCastingMode.On;
        // Surface bevels: a renderer with rounds takes FrontRooms/Surface's planar snap in the same block (flat faces draw the same,
        // probe Q2). While the chunk rounds, every shell renderer takes it, so the blocks of one height keep one block content
        // (snap on some renderers only split them: SetPass +26-73 % in the editor counters, build log LOOK 2).
        var snap = (builder.planarSnap || bevelChunk) && material.HasProperty(PlanarSnapId);
        if (material.HasProperty(CeilingHeightId) || snap)
        {
            // H5 (handhelds): the ceiling and the snap in the renderer's user value (FrontRoomsUserValue), so every shell of a
            // material stays in the SRP batcher; else (desktop, WebGL, the Editor, a ceiling outside the value's +-32.767 m, a
            // material with the snap and no _CeilingHeight) the block as before.
            if (FrontRoomsUserValue.Enabled && material.HasProperty(CeilingHeightId) && FrontRoomsUserValue.ShellFits(ceilingWorldY))
                FrontRoomsUserValue.Write(r, FrontRoomsUserValue.Shell(ceilingWorldY, snap));
            else
            {
                var props = new MaterialPropertyBlock();
                if (material.HasProperty(CeilingHeightId)) props.SetFloat(CeilingHeightId, ceilingWorldY);
                if (snap) props.SetFloat(PlanarSnapId, 1f);
                r.SetPropertyBlock(props);
            }
        }
        return mesh;
    }

    // Real tangents only where the material reads them (技术美术 12-05: RecalculateTangents made a block renderer a 20-25 ms step);
    // elsewhere ToMesh fills the channel with a constant. FrontRooms/Surface reads them only with _FR_MESH_UV: in its world-planar
    // projection the forward pass builds its own frame from the position and normal (FrontRoomsSurface.shader, PlanarFrame), and its
    // DepthNormals pass has no normal map. URP Lit and Simple Lit read them only with a normal, detail or height map. Any other
    // shader keeps real tangents. Decided once per material: a chunk renderer gets a shared material asset (its own values go in a
    // MaterialPropertyBlock), and nothing switches those keywords at run time.
    static readonly Dictionary<Material, bool> tangentsWanted = new Dictionary<Material, bool>();

    static bool NeedsTangents(Material material)
    {
        if (material == null) return true;
        if (tangentsWanted.TryGetValue(material, out var wanted)) return wanted;
        var shader = material.shader != null ? material.shader.name : "";
        if (shader == "FrontRooms/Surface") wanted = material.IsKeywordEnabled("_FR_MESH_UV");
        else if (shader == "Universal Render Pipeline/Lit" || shader == "Universal Render Pipeline/Simple Lit")
            wanted = material.IsKeywordEnabled("_NORMALMAP") || material.IsKeywordEnabled("_DETAIL_MULX2") || material.IsKeywordEnabled("_DETAIL_SCALED")
                || material.IsKeywordEnabled("_PARALLAXMAP");
        else wanted = true;
        tangentsWanted[material] = wanted;
        return wanted;
    }

    delegate MeshBuilder BuilderFn(int blockIndex, Material material);
    delegate void SolidFn(int blockIndex, Material material, Vector3 center, Vector3 size, float repeat);

    /// <summary>
    /// An edge as built round the start area: nothing inside it, nothing on
    /// its north side (the stream room's end wall and door stand there), and
    /// a plain wall in the outside cell's paper and height where it meets the
    /// map on its west, east and south sides. Other edges pass through.
    /// </summary>
    EdgeKind StartAreaEdge(EdgeKind kind, GridCoord a, GridCoord b, bool northward, ref float height, ref Material wallA, ref Material wallB)
    {
        var inA = InStartArea(a);
        var inB = InStartArea(b);
        if (!inA && !inB) return kind;
        if (inA && inB) return EdgeKind.Open;
        if (startStair)
        {
            // The walkable stair's start (X1-X2, door N' south of X1): only N'-X1 is left open, for the shell's far door and
            // its wall; X2's north edge and every other outside edge is a wall.
            if (northward && inB && a == startDoorCell) return EdgeKind.Open;
        }
        else if (northward && inA) return EdgeKind.Open;
        var outside = Cache.ZoneOf(inA ? b : a);
        height = MapGrid.CeilingHeight(outside.height);
        wallA = wallB = MaterialsOf(inA ? b : a, outside).wall;
        return EdgeKind.Wall;
    }

    /// <summary>
    /// An edge as built round X (C22): the EXIT door on the edge from N, and a plain wall on X's west, east and
    /// north sides, all in the outside cell's paper and height, as round the start area (the stairwell's inner
    /// shell stands inside them, inset, so nothing of X's own is built here). Other edges pass through.
    /// </summary>
    EdgeKind ExitAreaEdge(EdgeKind kind, GridCoord a, GridCoord b, ref float height, ref Material wallA, ref Material wallB)
    {
        var inA = InExitArea(a);
        if (!inA && !InExitArea(b)) return kind;
        // The walkable stair: X1-X2 lies inside the stair, open, and nothing of the map is built on it.
        if (exitStair && inA && InExitArea(b)) return EdgeKind.Open;
        var outside = Cache.ZoneOf(inA ? b : a);
        height = MapGrid.CeilingHeight(outside.height);
        wallA = wallB = MaterialsOf(inA ? b : a, outside).wall;
        return ExitKind(a, b, kind);
    }

    // The exit rule on an edge's kind: N to X is the EXIT door, X's other edges are walls, every other edge is as it was.
    // The walkable stair: N to X1 is the EXIT door, X1-X2 open, the pair's other edges walls.
    EdgeKind ExitKind(GridCoord a, GridCoord b, EdgeKind kind)
    {
        if (!InExitArea(a) && !InExitArea(b)) return kind;
        if (exitStair && InExitArea(a) && InExitArea(b)) return EdgeKind.Open;
        return a == exitFront || b == exitFront ? EdgeKind.Door : EdgeKind.Wall;
    }

    // The start-area rule, then (for an edge that does not touch the start area) the exit rule. a is the west or
    // south cell; northward is true for its north edge. X never touches the start area or its ring (the planner).
    EdgeKind ReservedEdge(EdgeKind kind, GridCoord a, GridCoord b, bool northward, ref float height, ref Material wallA, ref Material wallB)
    {
        if (InStartArea(a) || InStartArea(b)) return StartAreaEdge(kind, a, b, northward, ref height, ref wallA, ref wallB);
        return ExitAreaEdge(kind, a, b, ref height, ref wallA, ref wallB);
    }

    /// <summary>
    /// The edge between two side-by-side cells as this map builds it (C22): the generated edge, with the start
    /// area's rule (nothing inside it; Open on its north side, where the stream room's end wall and door stand,
    /// or on later floors the stairwell's north door; a wall where it meets the map) and the exit rule (the EXIT
    /// door from N into X; walls on X's west, east and north sides). The build, the corner posts, CrossingPoint
    /// and the lamps' border rule read it; KeepClear reads the exit rule alone. For the stairwell and the
    /// autopilot. Not what the Relay walks: PassageBetween is Wall for every edge of a reserved cell.
    /// </summary>
    public EdgeKind EffectiveEdge(GridCoord a, GridCoord b)
    {
        if (b.x < a.x || b.y < a.y) { var t = a; a = b; b = t; }
        var height = 0f;
        Material wallA = null, wallB = null;
        return ReservedEdge(Cache.Edge(a, b), a, b, b.y > a.y, ref height, ref wallA, ref wallB);
    }

    /// <summary>
    /// The one rect FrontRoomsWallFixtures keeps its column plates and floor boxes out of (the visual chat's
    /// signature takes one RectInt): the start area, as before; in X's chunk, X as well. When the start area also
    /// reaches X's chunk the two are joined into their bounding rect, which can only leave out a few plates or
    /// floor boxes between them in that one chunk (a list parameter would be the visual chat's change to make).
    /// A26: on a station floor, in every chunk, the bounding rect of the strip (while it stands), the station, the
    /// corridor and X (plan 4.4), so no plate or box lands in the room, on its walk or round the EXIT.
    /// </summary>
    RectInt FixtureKeepOut(GridCoord coord)
    {
        if (hasStation && station.floorStation)
        {
            // BS1: only in the chunks round a floor station: its footprint, joined with the start area or X when they lie there too.
            var near = new RectInt(MapGrid.ChunkOrigin(coord).x - 1, MapGrid.ChunkOrigin(coord).y - 1, MapGrid.ChunkCells + 1, MapGrid.ChunkCells + 1);
            var room = new RectInt(station.station.x, station.station.y, station.station.w, station.station.h);
            if (room.Overlaps(near))
            {
                if (hasStartArea && startArea.Overlaps(near)) room = JoinRects(room, startArea);
                return IsExitChunk(coord) ? JoinRects(room, new RectInt(exitCell.x, exitCell.y, 1, exitStair ? 2 : 1)) : room;
            }
        }
        else if (hasStation)
        {
            var s = station.station;
            int sx0 = s.x, sy0 = s.y, sx1 = s.x + s.w, sy1 = station.exit.y + 1;
            if (hasStartArea)
            {
                sx0 = Mathf.Min(sx0, startArea.xMin);
                sy0 = Mathf.Min(sy0, startArea.yMin);
                sx1 = Mathf.Max(sx1, startArea.xMax);
                sy1 = Mathf.Max(sy1, startArea.yMax);
            }
            return new RectInt(sx0, sy0, sx1 - sx0, sy1 - sy0);
        }
        var area = hasStartArea ? startArea : default;
        if (!IsExitChunk(coord)) return area;
        var x = new RectInt(exitCell.x, exitCell.y, 1, exitStair ? 2 : 1);
        var o = MapGrid.ChunkOrigin(coord);
        // The planner's 2 x 2 blocks start one cell west and south of the chunk.
        if (!hasStartArea || !startArea.Overlaps(new RectInt(o.x - 1, o.y - 1, MapGrid.ChunkCells + 1, MapGrid.ChunkCells + 1))) return x;
        int xMin = Mathf.Min(x.xMin, startArea.xMin), yMin = Mathf.Min(x.yMin, startArea.yMin);
        int xMax = Mathf.Max(x.xMax, startArea.xMax), yMax = Mathf.Max(x.yMax, startArea.yMax);
        return new RectInt(xMin, yMin, xMax - xMin, yMax - yMin);
    }

    // The bounding rect of two rects of cells.
    static RectInt JoinRects(RectInt a, RectInt b)
    {
        int xMin = Mathf.Min(a.xMin, b.xMin), yMin = Mathf.Min(a.yMin, b.yMin), xMax = Mathf.Max(a.xMax, b.xMax), yMax = Mathf.Max(a.yMax, b.yMax);
        return new RectInt(xMin, yMin, xMax - xMin, yMax - yMin);
    }

    bool BothInStartArea(GridCoord a, GridCoord b) => InStartArea(a) && InStartArea(b);

    // ---------- Level transitions (TRANSITION, CONTRACT_map.diff; Red 2026-10-21: Frame on every border, Renovation on about 3 in 10) ----------

    // The BorderRenovated hash's salt (MapHash uses 11-73, this map 89, 97, 211, 223, 307).
    const int RenovationSalt = 977;

    /// <summary>
    /// TRANSITION (T3): is the border crossing between two side-by-side cells under renovation? A pure,
    /// seeded rule with no revision, tier or build order, so both chunks, every rebuild and every revisit
    /// shift agree while the edge is a crossing: an Office | Level 0 open, arch, door or window edge, both
    /// cells outside what TransitionExcluded names (the reserved areas, the EXIT approach, the station's group, the start stairwell's door), drawn at the
    /// profile's renovationShare (salt 977 over the edge key). C33: a Tall zone's arch to an Office is a crossing like any arch (Office zones are Standard, so a Low or Tall border is Level 0).
    /// The renovation kit draws it; nothing else reads it.
    /// </summary>
    public bool BorderRenovated(GridCoord a, GridCoord b)
    {
        if (Cache == null || Mathf.Abs(a.x - b.x) + Mathf.Abs(a.y - b.y) != 1) return false;
        var lo = a;
        var hi = b;
        if (hi.x < lo.x || hi.y < lo.y) { lo = b; hi = a; }
        if (Cache.ZoneOf(lo).theme == Cache.ZoneOf(hi).theme || TransitionExcluded(lo) || TransitionExcluded(hi)) return false;
        if (Cache.Edge(lo, hi) == EdgeKind.Wall) return false;
        var share = FrontRoomsTransitionKit.RenovationShare(renovationShare);
        if (share <= 0f) return false;
        return MapHash.Unit(MapHash.Hash(Cache.Generator.Seed, lo.x * 2 + (hi.x > lo.x ? 1 : 0), lo.y, RenovationSalt)) < share;
    }

    /// <summary>TRANSITION (T2): the kits' read-only view of this map, one per cache (null while the profile has them off).</summary>
    FrontRoomsTransitionKit.View TransitionView()
    {
        if (!transitions || Cache == null) return null;
        if (transitionView != null && transitionViewCache == Cache && transitionView.officeWall == office.wall && transitionView.level0Wall == level0.wall) return transitionView;
        transitionViewCache = Cache;
        return transitionView = new FrontRoomsTransitionKit.View
        {
            theme = c => Cache.ZoneOf(c).theme,
            ceiling = c => MapGrid.CeilingHeight(Cache.ZoneOf(c).height),
            edge = TransitionEdgeKind,
            excluded = TransitionExcluded,
            renovated = BorderRenovated,
            arch = ArchOpening,
            seed = Cache.Generator.Seed,
            officeWall = office.wall, level0Wall = level0.wall, officeFloor = office.floor, level0Floor = level0.floor,
            officeCeiling = office.ceiling, level0Ceiling = level0.ceiling, trim = trim, wallpaperRepeat = WallpaperRepeat,
        };
    }

    /// <summary>TRANSITION (T2): the edge kind the map builds between two side-by-side cells (EffectiveEdge, C22).</summary>
    EdgeKind TransitionEdgeKind(GridCoord a, GridCoord b)
    {
        var lo = a;
        var hi = b;
        if (hi.x < lo.x || hi.y < lo.y) { lo = b; hi = a; }
        return EffectiveEdge(lo, hi);
    }

    /// <summary>
    /// TRANSITION (T2, after C22, A26): cells the kits leave exactly as the map builds them: no frame, no base, no post,
    /// no renovation, no prop, and a crossing that touches one is never renovated. Pure for the floor: nothing here
    /// changes with ClearStartArea, so chunks built before and after it agree.
    /// - The start area and X (IsReserved), which take in both stairwells: InStairwell is X or a one-cell start area.
    /// - Every cell within ExitLampHoldCells (Chebyshev) of the EXIT's N cell (C22's exit-lamp hold zone, where C23 mounts
    ///   the LIT sign). The EXIT door edge (N | X) touches X, so it is covered.
    /// - The same square round the door of the stairwell a floor began in (floors 2 and up, startDoorCell): its north
    ///   door is no map door (the edge is Open to the kits, so they keep no sweep), and its leaf swings into that cell.
    /// - A26, floor 1's group for the whole floor: the station (the first room, its own skin and set piece), the
    ///   corridor C1..N, X, and the strip, which ClearStartArea gives back to the map.
    /// The walkable stair's X2 is in both reserved areas (InExitArea, InStartArea), so IsReserved takes it in; the square round
    /// its start door is the one round N' (startDoorCell), whose far door is no map door either.
    /// </summary>
    bool TransitionExcluded(GridCoord c) =>
        IsReserved(c) || (hasExitArea && TransitionHold(c, exitFront)) || (transitionStartStairwell && TransitionHold(c, startDoorCell))
        || (hasStation && (station.Protected(c) || station.InStrip(c)));

    static bool TransitionHold(GridCoord c, GridCoord centre) =>
        Mathf.Max(Mathf.Abs(c.x - centre.x), Mathf.Abs(c.y - centre.y)) <= ExitLampHoldCells;

    // N1/B0.1: describe the four wall pieces around a lattice corner and ask
    // the pure transition rule how each skin owns the 0.16 m post.
    readonly FrontRoomsTransitionKit.PostPiece[] postPieces = new FrontRoomsTransitionKit.PostPiece[4];

    void CornerReach(GridCoord k, int role, out int reachA, out int reachB)
    {
        GridCoord sw = new GridCoord(k.x - 1, k.y - 1), se = new GridCoord(k.x, k.y - 1), nw = new GridCoord(k.x - 1, k.y), ne = k;
        postPieces[FrontRoomsTransitionKit.South] = PostPieceAt(sw, se, false);
        postPieces[FrontRoomsTransitionKit.North] = PostPieceAt(nw, ne, false);
        postPieces[FrontRoomsTransitionKit.West] = PostPieceAt(sw, nw, true);
        postPieces[FrontRoomsTransitionKit.East] = PostPieceAt(se, ne, true);
        FrontRoomsTransitionKit.CornerReach(postPieces, role, out reachA, out reachB);
    }

    FrontRoomsTransitionKit.PostPiece PostPieceAt(GridCoord a, GridCoord b, bool northward)
    {
        var za = Cache.ZoneOf(a);
        var zb = Cache.ZoneOf(b);
        var ha = MapGrid.CeilingHeight(za.height);
        var hb = MapGrid.CeilingHeight(zb.height);
        var h = Mathf.Max(ha, hb);
        Material wa = MaterialsOf(a, za).wall, wb = MaterialsOf(b, zb).wall;
        var kind = ReservedEdge(Cache.Edge(a, b), a, b, northward, ref h, ref wa, ref wb);
        if (kind == EdgeKind.Open) return default;
        // A reserved cell's edge is built at the outside cell's height on both faces (StartAreaEdge, ExitAreaEdge).
        var reservedEdge = IsReserved(a) || IsReserved(b);
        var ca = HeightClass(reservedEdge ? h : ha);
        var cb = HeightClass(reservedEdge ? h : hb);
        return new FrontRoomsTransitionKit.PostPiece
        {
            present = true,
            finishA = ((long)FrontRoomsObjectId.Of(wa) << 4) | (long)ca,
            finishB = ((long)FrontRoomsObjectId.Of(wb) << 4) | (long)cb,
            officeA = wa == office.wall,
            officeB = wb == office.wall,
        };
    }

    /// <summary>
    /// One 3 m edge from <paramref name="start"/> along <paramref name="along"/>.
    /// Where the two sides are different themes the wall is split in two
    /// halves, each faced in its own room's paper. Doorway width and position
    /// come from the edge's hash, so no two doorways line up.
    /// </summary>
    void BuildEdge(BuiltChunk chunk, EdgeKind kind, GridCoord a, GridCoord b, Vector3 start, Vector3 along, float height,
        Material wallA, Material wallB, int blockIndex, BuilderFn get, SolidFn solid, Vector3 origin,
        bool mayExtendStart = true, bool mayExtendEnd = true, int blockA = -1, int blockB = -1,
        MapChunk faceData = null, List<FrontRoomsWallFixtures.WallFace> faces = null)
    {
        // Pool family: an edge with a pool cell on a side is the pool pass's (doors and windows stay below; no plan: never called).
        if (Cache.HasPool && BuildPoolEdge(chunk, kind, a, b, start, along, height, wallA, wallB, blockIndex, blockA >= 0 ? blockA : blockIndex, blockB >= 0 ? blockB : blockIndex, get, solid, origin, mayExtendStart, mayExtendEnd)) return;
        if (kind == EdgeKind.Open) { transition?.Open(a, b, start, along, height); return; }   // TRANSITION (T5a): a border portal
        var length = MapGrid.CellSize;
        // Positive "across" points from cell a into cell b.
        var across = new Vector3(along.z, 0f, along.x);
        var sideA = blockA >= 0 ? blockA : blockIndex;
        var sideB = blockB >= 0 ? blockB : blockIndex;
        var startA = WallThickness * .5f;
        var startB = startA;
        var endA = startA;
        var endB = startA;
        // Surface bevels (FrontRoomsMapWorld.Bevel.cs): an edge with a face the rounds may touch holds its render boxes back
        // (collision goes in at once, as Solid writes it) and FinishBevelEdge draws them, rounded unless the kit took a piece.
        // Off (FrontRoomsSurfaceDetail.Today, WebGL): the pieces go in exactly as before.
        var bevel = bevelChunk && (BevelMaterial(wallA) || BevelMaterial(wallB)) ? new List<BevelPiece>() : null;
        var kitTook = false;
        int bevelStart = BevelEndNone, bevelEnd = BevelEndNone;
        float outStart = 0f, outEnd = 0f;
        bool ownStart = false, ownEnd = false;
        if (FrontRoomsTransitionKit.B0)
        {
            var alongX = along.x > .5f;
            var startPoint = alongX ? new GridCoord(a.x, a.y + 1) : new GridCoord(a.x + 1, a.y);
            var startRole = alongX ? FrontRoomsTransitionKit.East : FrontRoomsTransitionKit.North;
            CornerReach(startPoint, startRole, out var sa, out var sb);
            if (bevel != null) bevelStart = BevelEndAt(startPoint, startRole, alongX, out outStart, out ownStart);
            var endPoint = new GridCoord(a.x + 1, a.y + 1);
            var endRole = alongX ? FrontRoomsTransitionKit.West : FrontRoomsTransitionKit.South;
            CornerReach(endPoint, endRole, out var ea, out var eb);
            if (bevel != null) bevelEnd = BevelEndAt(endPoint, endRole, alongX, out outEnd, out ownEnd);
            startA *= sa; startB *= sb; endA *= ea; endB *= eb;
        }
        void Piece(float from, float to, float bottom, float top, bool extendStart, bool extendEnd, int bevelRole = 0)
        {
            if (from > 0f || !mayExtendStart) extendStart = false;
            if (to < length || !mayExtendEnd) extendEnd = false;
            if (top - bottom < .05f) return;
            var fA = from - (extendStart ? startA : 0f);
            var tA = to + (extendEnd ? endA : 0f);
            var fB = from - (extendStart ? startB : 0f);
            var tB = to + (extendEnd ? endB : 0f);
            // TRANSITION (T5b): a piece the kit renders (bead or end-cap insets, a renovation band, a band post): the
            // collision boxes exactly as below, in the same order; the render geometry is the kit's.
            if (transition != null && transition.Piece(from, to, bottom, top, fA, tA, fB, tB, blockIndex))
            {
                kitTook = true;
                if (wallA == wallB && sideA == sideB && fA == fB && tA == tB)
                {
                    if (tA - fA < .05f) return;
                    transition.Collide(start + along * ((fA + tA) * .5f) + Vector3.up * ((bottom + top) * .5f), Abs(along * (tA - fA) + across * WallThickness + Vector3.up * (top - bottom)));
                    return;
                }
                void Hit(float f, float t, float side)
                {
                    if (t - f < .05f) return;
                    transition.Collide(start + along * ((f + t) * .5f) + Vector3.up * ((bottom + top) * .5f) + across * (WallThickness * .25f * side), Abs(along * (t - f) + across * (WallThickness * .5f) + Vector3.up * (top - bottom)));
                }
                Hit(fA, tA, -1f);
                Hit(fB, tB, 1f);
                return;
            }
            if (wallA == wallB && sideA == sideB && fA == fB && tA == tB)
            {
                if (tA - fA < .05f) return;
                var center = start + along * ((fA + tA) * .5f) + Vector3.up * ((bottom + top) * .5f);
                var size = along * (tA - fA) + across * WallThickness + Vector3.up * (top - bottom);
                if (bevel != null)
                {
                    bevelCollision.Box(center, Abs(size), origin, 1f);
                    bevel.Add(new BevelPiece { block = blockIndex, material = wallA, from = fA, to = tA, bottom = bottom, top = top, side = 0f, role = bevelRole, atStart = extendStart, atEnd = extendEnd });
                    return;
                }
                solid(blockIndex, wallA, center, Abs(size), WallpaperRepeat);
                return;
            }
            void Skin(int block, Material material, float f, float t, float side)
            {
                if (t - f < .05f) return;
                var center = start + along * ((f + t) * .5f) + Vector3.up * ((bottom + top) * .5f) + across * (WallThickness * .25f * side);
                if (bevel != null)
                {
                    bevelCollision.Box(center, Abs(along * (t - f) + across * (WallThickness * .5f) + Vector3.up * (top - bottom)), origin, 1f);
                    bevel.Add(new BevelPiece { block = block, material = material, from = f, to = t, bottom = bottom, top = top, side = side, role = bevelRole, atStart = extendStart, atEnd = extendEnd });
                    return;
                }
                solid(block, material, center, Abs(along * (t - f) + across * (WallThickness * .5f) + Vector3.up * (top - bottom)), WallpaperRepeat);
            }
            Skin(sideA, wallA, fA, tA, -1f);
            Skin(sideB, wallB, fB, tB, 1f);
        }

        if (kind == EdgeKind.Wall)
        {
            transition?.Edge(kind, a, b, start, along, height, 0f, 0f, 0f, 0f, sideA, sideB, wallA, wallB, mayExtendStart, mayExtendEnd);   // TRANSITION (T5d)
            Piece(0f, length, 0f, height, true, true);
            FinishBevelEdge(bevel, kitTook, kind, a, b, start, along, across, height, 0f, 0f, 0f, wallA, wallB, sideA, sideB, get, origin, bevelStart, outStart, ownStart, bevelEnd, outEnd, ownEnd);
            AddWallFaces(faces, faceData, kind, a, b, start, along, 0f, 0f, 0f, 0f);
            return;
        }

        float width, c, openingTop, sill = 0f;
        if (kind == EdgeKind.Arch)
        {
            ArchOpening(a, along.x > .5f, out width, out c);
            openingTop = Mathf.Min(ModuleUnits.ArchTop, height - ModuleUnits.ArchHeaderMin);
        }
        else if (kind == EdgeKind.Door)
        {
            width = DoorWidth;
            c = length * .5f;
            openingTop = DoorOpeningTop(a, b);   // RG7 A8: the reception doors' 8'0" opening where both ceilings clear it; DoorHeight elsewhere
        }
        else
        {
            width = WindowWidth;
            c = length * .5f;
            openingTop = WindowTop;
            sill = WindowSill;
        }
        // TRANSITION (T5d): the kit's frame, halo and band for this edge, with the map's own computed opening.
        transition?.Edge(kind, a, b, start, along, height, c, width, openingTop, sill, sideA, sideB, wallA, wallB, mayExtendStart, mayExtendEnd);
        // Surface bevels: an arch's jambs and soffit round (roles 1-3); a door's and a window's are under their casings.
        var archRole = kind == EdgeKind.Arch ? 1 : 0;
        Piece(0f, c - width * .5f, 0f, height, true, false, archRole);
        Piece(c + width * .5f, length, 0f, height, false, true, archRole * 2);
        Piece(c - width * .5f, c + width * .5f, openingTop, height, false, false, archRole * 3);
        if (sill > 0f) Piece(c - width * .5f, c + width * .5f, 0f, sill, false, false);
        FinishBevelEdge(bevel, kitTook, kind, a, b, start, along, across, height, c, width, openingTop, wallA, wallB, sideA, sideB, get, origin, bevelStart, outStart, ownStart, bevelEnd, outEnd, ownEnd);
        AddWallFaces(faces, faceData, kind, a, b, start, along, c - width * .5f, c + width * .5f, sill, openingTop);

        if (kind == EdgeKind.Arch) return;

        // Frame: two jambs and a head in the trim colour. The EXIT door's frame is a renderer of its own that casts
        // no shadow (C23 round 2; 10_directions.md 1.2, the strip fix); every other frame joins its block's trim mesh.
        var exitFrame = kind == EdgeKind.Door && IsExitEdge(a, b);
        var trims = exitFrame ? new MeshBuilder() : get(blockIndex, trim);
        var frame = exitFrame ? ExitTrimFace : kind == EdgeKind.Door ? DoorTrimFace : ModuleUnits.TrimFace;
        var jambDepth = WallThickness + (exitFrame ? ExitTrimProud : kind == EdgeKind.Door ? DoorTrimProud : ModuleUnits.TrimProud) * 2f;
        foreach (var s in new[] { -1f, 1f })
        {
            var jc = start + along * (c + s * (width * .5f + frame * .5f)) + Vector3.up * ((sill + openingTop) * .5f);
            trims.Box(jc, Abs(along * frame + across * jambDepth + Vector3.up * (openingTop - sill)), origin, 1f);
        }
        trims.Box(start + along * c + Vector3.up * (openingTop + frame * .5f), Abs(along * (width + frame * 2f) + across * jambDepth + Vector3.up * frame), origin, 1f);
        if (exitFrame) chunk.exitFrame = BuildExitFrame(chunk, a, b, trims, height);

        var edge = EdgeId(a, b);
        var openingCenter = chunk.root.transform.TransformPoint(start + along * c);
        if (kind == EdgeKind.Door)
        {
            // The hinge sits on one jamb and faces along the wall, so the leaf
            // spans the opening on its local Z and swings about the hinge's Y.
            var hinge = new GameObject("Door hinge " + a + "-" + b).transform;
            hinge.SetParent(chunk.root.transform, false);
            // Alternate jambs in body mode so perpendicular leaves never share a cell's corner pocket.
            // The EXIT keeps its dedicated swing/rig contract; map connectivity and locks are unchanged.
            var reverseHinge = BodyDoors && !IsExitEdge(a, b) && BodyDoorReverseHinge(a, b);
            hinge.localPosition = start + along * (c + (reverseHinge ? 1f : -1f) * width * .5f);
            hinge.localRotation = Quaternion.LookRotation(reverseHinge ? -along : along, Vector3.up);
            var leaf = GameObject.CreatePrimitive(PrimitiveType.Cube);
            leaf.name = "Door leaf";
            leaf.transform.SetParent(hinge, false);
            // RG7 A8: the leaf (the collider) as tall as its opening (DoorHeight but on a guarded 8'0" reception door); the kit reads
            // this height as the map's word on the opening (FrontRoomsInteractableKit.DoorOpeningTop) and hangs the 8'0" or the 2.1 m pair
            leaf.transform.localPosition = new Vector3(0f, (openingTop - ModuleUnits.DoorLeafGap) * .5f, width * .5f);
            leaf.transform.localScale = new Vector3(ModuleUnits.DoorLeafThickness, openingTop - ModuleUnits.DoorLeafGap, width - ModuleUnits.DoorLeafGap);
            leaf.GetComponent<Renderer>().sharedMaterial = doorLeaf;
            var door = new Door { hinge = hinge, closed = hinge.localRotation, leaf = leaf.GetComponent<Collider>(), a = a, b = b, edge = edge, position = openingCenter,
                swing = doorSides.TryGetValue(edge, out var side) ? side : FixedSwing(a, b), leafHome = leaf.transform.localPosition,
                // C16 (V7b): an alarm push-bar door, known before the kit dresses it below (false with alarmDoor off).
                alarm = IsAlarmEdge(a, b) };
            // Rebuilt as it was left, on the side it went to: open at rest, or broken at rest and hanging crooked.
            if (brokenDoors.Contains(edge))
            {
                door.broken = door.open = true;
                door.angle = FrontRoomsShotTimings.DoorBreak.BounceRestDeg;
                door.crooked = FrontRoomsShotTimings.DoorBreak.CrookedDeg;
            }
            else if (openDoors.Contains(edge))
            {
                door.open = true;
                door.angle = ModuleUnits.DoorSwingDegrees;
            }
            // Relay v2: left Ajar by the Relay's OPEN (not open: E opens it fully).
            else if (ajarDoors.Contains(edge)) door.angle = bodyRestAngles.TryGetValue(edge, out var rest) ? rest : AjarDegrees;
            if (BodyDoors && !door.broken && bodyRestAngles.TryGetValue(edge, out var keptAngle))
            {
                door.angle = keptAngle;
                door.open = keptAngle >= DoorPassableDegrees;
            }
            if (door.angle > 0f) PoseDoor(door);
            chunk.doors.Add(door);
            doorByCollider[door.leaf] = door;
            doorByEdge[edge] = door;
            // C23 step 1: the EXIT door carries the floor's LIT-locked EXIT sign over its header, on N's side;
            // round 2: and the crossbar on its leaf's push face (N's side); round 3: on its leaf rig, which every
            // EXIT door gets, and the chunk notes the door for ExitDoorBuilt (Build raises it once registered).
            if (IsExitEdge(a, b))
            {
                MountLeafRig(door);
                chunk.exitSign = MountExitSign(chunk, a, b, start, along, c, height);
                chunk.exitCrossbar = MountExitCrossbar(door, width);
                chunk.exitDoor = door;
            }
            // D1.6 (contract M1): every other map door gets the visual kit's double-acting door on its cube leaf (render
            // only; null keeps the cube). The EXIT door is the stairwell production's (ExitDoorBuilt), so not here.
            else
            {
                try { door.rig = FrontRoomsInteractableKit.DressDoor(this, door, chunk.root.transform); }
                catch (Exception e) { Debug.LogException(e); }
            }
        }
        else
        {
            // The window root: unscaled, at the opening's centre on the wall line at floor level, +Z into cell b.
            var root = new GameObject("Window " + a + "-" + b).transform;
            root.SetParent(chunk.root.transform, false);
            root.localPosition = start + along * c;
            var intoB = new Vector3(b.x - a.x, 0f, b.y - a.y);
            root.localRotation = Quaternion.LookRotation(intoB, Vector3.up);
            var window = new Window { root = root, a = a, b = b, edge = edge, position = openingCenter, foiled = FoilEdge(a, b) };
            var record = GlassBreakOf(window);
            window.stage = record.stage;
            if (!WindowOpen(edge))
            {
                // The gameplay box, as before (world transform unchanged), now under the root.
                var pane = GameObject.CreatePrimitive(PrimitiveType.Cube);
                pane.name = "Window pane " + a + "-" + b;
                pane.transform.SetParent(root, false);
                pane.transform.localPosition = Vector3.up * ((sill + openingTop) * .5f);
                pane.transform.localScale = new Vector3(width, openingTop - sill, ModuleUnits.GlassThickness);
                pane.GetComponent<Renderer>().sharedMaterial = glass;
                pane.AddComponent<FrontRoomsMetalGlassTarget>();
                window.pane = pane;
                // A struck pane resumes from the progress it reached (never below its stage: cracks do not heal).
                window.hold = Mathf.Max(StageFloor(window.stage), record.hold);
                windowByCollider[pane.GetComponent<Collider>()] = window;
                if (sashPry) AddSashLatch(window, (sill + openingTop) * .5f);
            }
            // The visual chat's glass draws the slab and every stage on the root; the box keeps only its collider.
            var breakable = GlassBreakableType();
            if (breakable != null)
            {
                root.gameObject.AddComponent(breakable);
                if (window.pane != null) window.pane.GetComponent<Renderer>().enabled = false;
            }
            chunk.windows.Add(window);
        }
    }

    // The glass kit hears of windows one handler at a time: a handler that throws is logged and never
    // breaks the map's own building or bookkeeping (that code is not the map's).
    void RaiseWindowBuilt(Window window)
    {
        window.announced = true;
        var record = GlassBreakOf(window);
        try { FrontRoomsInteractableKit.DressWindow(this, window, record); }
        catch (Exception e) { Debug.LogException(e); }
        if (WindowBuilt == null) return;
        foreach (Action<Window, GlassBreakRecord> handler in WindowBuilt.GetInvocationList())
        {
            try { handler(window, record); }
            catch (Exception e) { Debug.LogException(e); }
        }
    }

    void RaiseWindowReleased(Window window)
    {
        // A pane torn down mid-hold keeps what it reached (a release normally stored it already).
        KeepHold(window);
        KeepSash(window);
        if (!window.announced || WindowReleased == null) return;
        window.announced = false;
        foreach (Action<Window> handler in WindowReleased.GetInvocationList())
        {
            try { handler(window); }
            catch (Exception e) { Debug.LogException(e); }
        }
    }

    static Type GlassBreakableType()
    {
        if (glassBreakableResolved) return glassBreakable;
        glassBreakableResolved = true;
        foreach (var assembly in AppDomain.CurrentDomain.GetAssemblies())
        {
            var type = assembly.GetType("FrontRoomsGlassBreakable");
            if (type != null && typeof(Component).IsAssignableFrom(type)) { glassBreakable = type; break; }
        }
        return glassBreakable;
    }

    /// <summary>
    /// Outlets: list both faces of an edge BuildEdge just built, for
    /// FrontRoomsWallFixtures. Faces round the start area are left out. Side 0
    /// faces into a (this chunk's cell), side 1 into b; b is in the next chunk
    /// on the east and north border ("foreign": no room, seed-pure inputs only).
    /// Door and Window faces are listed with their kind; the planner puts nothing on them.
    /// </summary>
    void AddWallFaces(List<FrontRoomsWallFixtures.WallFace> faces, MapChunk data, EdgeKind kind, GridCoord a, GridCoord b,
        Vector3 start, Vector3 along, float openFrom, float openTo, float openBottom, float openTop)
    {
        if (faces == null || data == null || InStartArea(a) || InStartArea(b)) return;
        var across = new Vector3(along.z, 0f, along.x);
        var edge = EdgeId(a, b);
        var o = data.Origin;
        for (var side = 0; side < 2; side++)
        {
            var cell = side == 0 ? a : b;
            // C22: nothing on X's side of its walls and the EXIT door (the stairwell's inner shell stands there); the maze side keeps its own.
            if (InExitArea(cell)) continue;
            var zone = Cache.ZoneOf(cell);
            var normal = side == 0 ? -across : across;
            int li = cell.x - o.x, lj = cell.y - o.y;
            var own = li >= 0 && li < MapGrid.ChunkCells && lj >= 0 && lj < MapGrid.ChunkCells;
            var room = -1;
            if (own) for (var r = data.rooms.Length - 1; r >= 0; r--) if (data.rooms[r].Contains(li, lj)) { room = r; break; }
            faces.Add(new FrontRoomsWallFixtures.WallFace
            {
                start = start + normal * ModuleUnits.WallHalf, direction = along, length = MapGrid.CellSize, normal = normal,
                kind = kind, openFrom = openFrom, openTo = openTo, openBottom = openBottom, openTop = openTop,
                edgeId = edge, side = (byte)side, cell = cell, foreign = !own, room = room,
                zone = zone.id, theme = zone.theme, height = zone.height, ceiling = MapGrid.CeilingHeight(zone.height),
                // TRANSITION (T6): Office faces get the kit's 0.10 rubber base; outlets keep BaseClear above it.
                zoneBorder = Cache.ZoneOf(side == 0 ? b : a).id != zone.id, baseTop = transition != null && zone.theme == ZoneTheme.Office ? ModuleUnits.CoveHeight : 0f,
            });
        }
    }

    static Vector3 Abs(Vector3 v) => new Vector3(Mathf.Abs(v.x), Mathf.Abs(v.y), Mathf.Abs(v.z));

    /// <summary>
    /// A structural column on a 6 m grid corner (see MapSettings): faced in
    /// the room's wall material, on a cove base. Office columns carry a
    /// bulkhead to the next column on the grid. The bulkhead is
    /// above every head, so it has no collision.
    /// </summary>
    void BuildColumn(byte style, Vector3 at, float height, ZoneTheme zoneTheme, ThemeMaterials theme, int blockIndex, BuilderFn get, SolidFn solid, Vector3 origin)
    {
        var w = (style & MapChunk.ColumnLarge) != 0 ? ModuleUnits.ColumnLarge : ModuleUnits.ColumnSmall;
        // Surface bevels: a papered or painted column's four arrises round (render; its collision box as Solid writes it). The
        // Office's (a _FR_DETAIL board meeting its bulkheads) waits for package B2.
        if (bevelChunk && zoneTheme != ZoneTheme.Office && BevelMaterial(theme.wall))
        {
            var centre = at + Vector3.up * (height * .5f);
            var size = new Vector3(w, height, w);
            BevelBoxInto(get(blockIndex, theme.wall), theme.wall, centre, size, BevelColumnEdges, BevelWallRadius, BevelWallSegments, origin, WallpaperRepeat);
            bevelCollision.Box(centre, size, origin, 1f);
        }
        else solid(blockIndex, theme.wall, at + Vector3.up * (height * .5f), new Vector3(w, height, w), WallpaperRepeat);
        var cove = w + ModuleUnits.CoveProud * 2f;
        get(blockIndex, trim).Box(at + Vector3.up * (ModuleUnits.CoveHeight * .5f), new Vector3(cove, ModuleUnits.CoveHeight, cove), origin, 1f);
        if (zoneTheme != ZoneTheme.Office) return;
        var span = ModuleUnits.ColumnGrid - w;
        var y = height - ModuleUnits.BulkheadDepth * .5f;
        if ((style & MapChunk.ColumnBeamEast) != 0)
            get(blockIndex, theme.wall).Box(at + new Vector3(ModuleUnits.ColumnGrid * .5f, y, 0f), new Vector3(span, ModuleUnits.BulkheadDepth, w), origin, WallpaperRepeat);
        if ((style & MapChunk.ColumnBeamNorth) != 0)
            get(blockIndex, theme.wall).Box(at + new Vector3(0f, y, ModuleUnits.ColumnGrid * .5f), new Vector3(w, ModuleUnits.BulkheadDepth, span), origin, WallpaperRepeat);
    }

    /// <summary>
    /// The built span (metres) of the arch between two side-by-side cells, as CrossingPoint and the build read it (ArchOpening: the
    /// carve's override, else the edge's hash), or 0 when that edge is not an arch as built (EffectiveEdge). Read only: A97 item 7's
    /// main-opening query (FrontRoomsLampCircuits.MainOpening).
    /// </summary>
    public float ArchWidthBetween(GridCoord a, GridCoord b)
    {
        if (Mathf.Abs(a.x - b.x) + Mathf.Abs(a.y - b.y) != 1 || EffectiveEdge(a, b) != EdgeKind.Arch) return 0f;
        var lo = a;
        var hi = b;
        if (hi.x < lo.x || hi.y < lo.y) { lo = b; hi = a; }
        ArchOpening(lo, hi.y > lo.y, out var width, out _);
        return width;
    }

    /// <summary>
    /// Width and position (metres from the edge's start) of a doorless
    /// doorway, from the edge's hash. <paramref name="a"/> is the west or
    /// south cell; <paramref name="alongX"/> is true for its north edge.
    /// A26: the start group's E1 and E2 keep the spans the carve authors
    /// (Cache.ArchOverride), read before the hash; every other arch is hashed.
    /// BS1: a floor station's E1 and E2 likewise, the module's archWidth among
    /// them (FrontRoomsMapCarve.FromFloorStation, MapArch's overload).
    /// </summary>
    void ArchOpening(GridCoord a, bool alongX, out float width, out float center)
    {
        if (Cache.ArchOverride(a, alongX ? new GridCoord(a.x, a.y + 1) : new GridCoord(a.x + 1, a.y), out width, out center)) return;
        var edgeHash = MapHash.Hash(Cache.Generator.Seed, a.x * 2 + (alongX ? 1 : 0), a.y, 97);
        width = ModuleUnits.ArchMinWidth + ModuleUnits.ArchWidthSpread * MapHash.Unit(edgeHash);
        var margin = ModuleUnits.ArchCornerMargin + width * .5f;
        center = Mathf.Lerp(margin, MapGrid.CellSize - margin, MapHash.Unit(MapHash.Hash((int)edgeHash, 3, 7, 11)));
    }

    // The door swing hash's salt (MapHash uses 11-73, this map 97, 211, 223, 307).
    const int DoorSwingSalt = 89;

    /// <summary>
    /// The starting side of a door on the edge between two neighbouring cells,
    /// as Door.swing (+1 or -1), until its leaf first moves: a hash of the
    /// seed and the edge, with no revision, so every build, rebuild and revisit
    /// shift agrees. Since A12 it only says which way a shut leaf rests; every
    /// open picks the far side of its opener (SwingAwayFrom).
    /// </summary>
    float FixedSwing(GridCoord a, GridCoord b)
    {
        // C22 (D6): the EXIT door has its own side (ExitSwing), whatever the hash says.
        if (IsExitEdge(a, b)) return ExitSwing;
        var lo = a;
        var hi = b;
        if (hi.x < lo.x || hi.y < lo.y) { lo = b; hi = a; }
        var eastEdge = hi.x != lo.x;
        var intoHi = MapHash.Unit(MapHash.Hash(Cache.Generator.Seed, lo.x * 2 + (eastEdge ? 0 : 1), lo.y, DoorSwingSalt)) < .5f;
        // Swing +1 sends an east edge's leaf west (into lo) and a north edge's leaf north (into hi).
        return eastEdge ? (intoHi ? -1f : 1f) : (intoHi ? 1f : -1f);
    }

    /// <summary>
    /// Where to cross from one cell into its neighbour, in world space: the
    /// middle of the doorway, door or window, or of the shared edge when it is
    /// open. Doorways sit off-centre, so walking centre to centre can hit wall.
    /// </summary>
    public Vector3 CrossingPoint(GridCoord a, GridCoord b)
    {
        var lo = a;
        var hi = b;
        if (hi.x < lo.x || hi.y < lo.y) { lo = b; hi = a; }
        var cs = MapGrid.CellSize;
        var eastward = hi.x > lo.x;
        var start = eastward ? new Vector3((lo.x + 1) * cs, 0f, lo.y * cs) : new Vector3(lo.x * cs, 0f, (lo.y + 1) * cs);
        var along = eastward ? Vector3.forward : Vector3.right;
        var center = cs * .5f;
        // As built (EffectiveEdge): the EXIT door is centred whatever was generated on its edge.
        if (EffectiveEdge(lo, hi) == EdgeKind.Arch) ArchOpening(lo, !eastward, out _, out center);
        return transform.TransformPoint(start + along * center);
    }

    /// <summary>RG7 A8 (游戏视觉 2026-11-22, research/double_doors/20_design.md Part R; with Red's A8 pick only): the opening of a door
    /// edge. The reception doors (E1, E2 on floor 1) are 8'0" (2.438 m) for the Reception member's tall leaf and frame
    /// (Kit_DoorLeaf_ReceptionTall_DA, Kit_DoorFrame_SteelTall_DA), so the lit EXIT stays in their glass from every
    /// AutoStationSight origin; every other door keeps DoorHeight.
    /// The guard (总控's condition for A8, 2026-11-22 22:2x): a door opening is not clamped as an arch's is (BuildEdge), and a Low
    /// ceiling (2.4 m) is under 2.438 m, so a reception edge is 8'0" only where the LOWER of its two cells' ceilings clears the
    /// opening, its head trim and an arch's header (ReceptionDoorMinCeiling, 2.683 m), each edge by its own two cells; else it
    /// is DoorHeight, its leaf collider follows, and the kit hangs A's 2.1 m leaf and frame (same lite, paint and lock). Today
    /// the planner already keeps both sides Standard (FrontRoomsStartGroup.ZoneFitsStation / ZoneFitsCorridor: the station,
    /// C1 = E1's outside cell and E2's outside cell; the validator's CheckStartGroup asserts it), so on every seed both doors are
    /// 8'0"; the guard holds if that rule ever moves. MIT: ReceptionGateRows (ReceptionTallOpenings, ReceptionTallGuard).</summary>
    public const float ReceptionDoorHeight = 2.438f;

    /// <summary>RG7 A8 guard: the header kept between the 8'0" door's head trim and the lower ceiling: an arch's own minimum header
    /// under a lower ceiling (ModuleUnits.ArchHeaderMin, BuildEdge's arch clamp), so a door opening never comes closer to a
    /// ceiling than an arch may. Also clears the dressed frame's head (Kit_DoorFrame_SteelTall_DA tops at 2.489 m, 6 mm over
    /// the map's trim) and the kit library's own 0.05 m (the frame's sidecar minCeiling 2.539 m).</summary>
    public const float ReceptionDoorHeaderMin = ModuleUnits.ArchHeaderMin;

    /// <summary>RG7 A8 guard: the lowest ceiling, on both sides of the edge, that takes the 8'0" opening: ReceptionDoorHeight +
    /// DoorTrimFace + ReceptionDoorHeaderMin = 2.438 + 0.045 + 0.2 = 2.683 m. Standard (2.9) and Tall (5.4) clear it, Low (2.4)
    /// never does (any margin from 0 to 0.417 m sorts the three heights the same way).</summary>
    public const float ReceptionDoorMinCeiling = ReceptionDoorHeight + DoorTrimFace + ReceptionDoorHeaderMin;

    /// <summary>RG7 A8 guard, pure (the MIT's forced Low side; tools): a reception door edge's opening top from its two cells'
    /// ceiling heights: ReceptionDoorHeight when the lower clears ReceptionDoorMinCeiling, else DoorHeight.</summary>
    public static float ReceptionOpeningTop(float ceilingA, float ceilingB) =>
        Mathf.Min(ceilingA, ceilingB) >= ReceptionDoorMinCeiling ? ReceptionDoorHeight : ModuleUnits.DoorHeight;

    float DoorOpeningTop(GridCoord a, GridCoord b)
    {
        if (!receptionDoors || Cache == null) return DoorHeight;
        var id = EdgeId(a, b);
        if (id != receptionE1Edge && id != receptionE2Edge) return DoorHeight;
        // The two cells' own ceilings (as the chunk build reads them), never the edge's build height: a reserved edge is built at
        // the outside cell's height alone (StartAreaEdge, ExitAreaEdge), so the lower of the two is the one that must clear.
        return ReceptionOpeningTop(MapGrid.CeilingHeight(Cache.ZoneOf(a).height), MapGrid.CeilingHeight(Cache.ZoneOf(b).height));
    }

    /// <summary>RG7 A8: the opening top this map builds for a door (read only; MIT ReceptionGateRows, tools): ReceptionDoorHeight on
    /// a reception door whose two ceilings clear the guard, else DoorHeight.</summary>
    public float DoorOpeningTopOf(Door door) => door != null ? DoorOpeningTop(door.a, door.b) : DoorHeight;

    /// <summary>RG7 A8: true where a reception door is built 8'0" tall (both its cells clear ReceptionDoorMinCeiling).</summary>
    public bool IsTallReceptionOpening(Door door) => door != null && IsReceptionDoor(door) && DoorOpeningTop(door.a, door.b) > DoorHeight + .01f;

    static long EdgeId(GridCoord a, GridCoord b)
    {
        if (b.x < a.x || b.y < a.y) { var t = a; a = b; b = t; }
        var dir = b.x > a.x ? 1L : 0L;
        return ((long)a.x << 33) ^ ((long)(a.y & 0x7fffffff) << 1) ^ dir;
    }

    // ---------- Passage, for the Relay and the autopilot ----------

    /// <summary>What lies between two side-by-side cells right now.</summary>
    public Passage PassageBetween(GridCoord a, GridCoord b)
    {
        // Only side-by-side cells share an edge; anything else is no way through.
        if (Mathf.Abs(a.x - b.x) + Mathf.Abs(a.y - b.y) != 1) return Passage.Wall;
        // The start area is walled off from the map (its door is the stream's), and so is X (C22, D3: the
        // EXIT door is the player's way into the stairwell, never the Relay's or the autopilot's route).
        if (IsReserved(a) || IsReserved(b)) return Passage.Wall;
        // Run! (71 s.9, card 4): a receding room's cells past its end's line and its goal door before the last seat are shut
        // for the passage (the Relay's graph, the autopilot, the path field; nothing with no receding room). The walk side (the
        // hidden cells' colliders, the blind panel at L_max) waits for the recede rig: the profile cannot switch it on yet.
        if (Cache.Run != null && Cache.Run.HeldShut(a, b)) return Passage.Wall;
        switch (Cache.Edge(a, b))
        {
            case EdgeKind.Open:
            case EdgeKind.Arch:
                return Passage.Open;
            case EdgeKind.Door:
                var id = EdgeId(a, b);
                // A built door by its leaf, broken or not: swung far enough for a body to pass. A broken
                // leaf still falling, or resting on a body short of 70°, is no way through yet.
                // Relay v2: a door the Relay left Ajar, short of 70 deg (only OpenAjar makes one).
                if (doorByEdge.TryGetValue(id, out var door))
                    return door.angle >= DoorPassableDegrees ? Passage.Open : ajarDoors.Contains(id) ? Passage.Ajar : Passage.ClosedDoor;
                // Not built: as it was left.
                return brokenDoors.Contains(id) || openDoors.Contains(id) ? Passage.Open : ajarDoors.Contains(id) ? Passage.Ajar : Passage.ClosedDoor;
            case EdgeKind.Window:
                return WindowOpen(EdgeId(a, b)) ? Passage.Open : Passage.Glass;
            default:
                return Passage.Wall;
        }
    }

    /// <summary>The built door between two cells, or null.</summary>
    public Door DoorBetween(GridCoord a, GridCoord b) => doorByEdge.TryGetValue(EdgeId(a, b), out var door) ? door : null;

    /// <summary>
    /// The Relay forces a door from where it stands: it stays open for good.
    /// A shut leaf is burst away from the Relay, into the room it breaks into
    /// (A12); a leaf caught partly open keeps its side. Thrown past its rest in
    /// DoorBreak.ThrowSeconds, it bounces back to rest at
    /// DoorBreak.BounceRestDeg, hanging crooked, on that side for the run.
    /// </summary>
    public void BreakDoor(Door door, Vector3 from)
    {
        if (door == null) return;
        // The chunk was rebuilt mid-break: the edge's new Door is the one to break.
        if (doorByEdge.TryGetValue(door.edge, out var current)) door = current;
        breakingDoors.Remove(door.edge);
        if (door.broken) return;
        SwingAwayFrom(door, from);
        var fromSwingSide = OnSwingSide(door, from);
        door.broken = true;
        door.open = true;
        brokenDoors.Add(door.edge);
        keptBlows.Remove(door.edge);
        ajarDoors.Remove(door.edge);
        doorSides[door.edge] = door.swing;
        door.wait = 0f;
        RelaySwing(door);
        door.motion = DoorMotion.Throw;
        door.from = door.angle;
        door.clock = 0f;
        if (!movingDoors.Contains(door)) movingDoors.Add(door);
        TouchPassageRevision();
        DoorBroken?.Invoke(door.position);
        DoorBrokenFrom?.Invoke(door, from, fromSwingSide);
    }

    /// <summary>M2 (door break, Red 2026-10-30 Q2): the blows this door has taken and kept while it still stands (0 once it breaks). A half-broken door stays weak: the Relay strikes on from them.</summary>
    public int BlowsKept(Door door) => door != null && keptBlows.TryGetValue(door.edge, out var blows) ? blows : 0;

    /// <summary>M2: the Relay leaves this door having struck this many blows in all (FrontRoomsMapHunter.StopBreaking).</summary>
    public void KeepBlows(Door door, int blows)
    {
        if (door == null) return;
        if (blows > 0 && !door.broken) keptBlows[door.edge] = blows;
        else keptBlows.Remove(door.edge);
    }

    /// <summary>
    /// Tools only (the autopilot, tests): open a door without aiming at it,
    /// standing in cell <paramref name="a"/>. Respects the key rule, but never
    /// starts a key turn: with the key, the door unlocks (DoorUnlocked at once)
    /// and opens in this call, with no shot. True when this call started it
    /// opening; false when it is locked (the EXIT door too while ExitLocked: no
    /// key opens it yet), already open or opening, held by a
    /// key turn, being broken, sealed (the EXIT door after SealExit), or not built.
    /// V5: it stands in for the player's E, so its open is a BARGE while PlayerFast (else an EASE), and with SwingLock
    /// it is refused while a player swing still runs (a door mid-shut).
    /// </summary>
    public bool TryOpenDoor(GridCoord a, GridCoord b)
    {
        var door = DoorBetween(a, b);
        if (door == null || door.open || door.broken || IsBeingBroken(door) || IsSealedExit(door)) return false;
        if (door.motion == DoorMotion.Lever || IsHeldForKey(door) || IsSwingLocked(door)) return false;
        var from = player != null && CellOf(player.position) == a ? player.position : CellCenter(a);
        if (NeedsKey(door))
        {
            var zone = KeyFor(door, from);
            if (!zone.HasValue) return false;
            UnlockAtOnce(door, zone.Value, from, true);
            return true;
        }
        OpenDoor(door, from, DoorOpenSource.Tools, false, PlayerFast ? DoorSwingKind.Barge : DoorSwingKind.Ease);
        return true;
    }

    /// <summary>
    /// Relay v2's OPEN (RELAY_PURSUIT_REDESIGN 5, 10; the V3b hunter calls it, nothing does before
    /// FRONTROOMS_RELAY_V2): the Relay standing at <paramref name="relayFeet"/> frees the latch and pushes the
    /// leaf out of the frame to AjarDegrees over RelayOpenSeconds, on the far side from it (A12). The door is
    /// then Ajar: PassageBetween answers Passage.Ajar and OpeningCostBetween AjarOpening at once, it is not
    /// open (Describe and Kind offer OPEN; the player's E opens it fully, an ease), and it stays Ajar by edge
    /// through drops, rebuilds and revisit shifts until that E, a break, ResetDoorForTools or NextFloor.
    /// Raises DoorOpenBegan(door, DoorOpenSource.Relay, false) and nothing else: no DoorHandleTurned (the
    /// game jolts the player's camera on it) and no DoorMoved (the game's door noise), because nothing the
    /// Relay does is a noise to the Relay or the director; the sound layer plays the latch and the push from
    /// DoorOpenBegan's source and the hinge. A body in the way stops the leaf on it, and it then goes on at
    /// the open's own speed. False, with nothing changed, for a door that is not built, open, Ajar already,
    /// broken, being broken, not latched in its frame, in its lever, held by a key turn, the EXIT door, or
    /// locked to the player (NeedsKey).
    /// </summary>
    public bool OpenAjar(Door door, Vector3 relayFeet)
    {
        if (door == null) return false;
        if (doorByEdge.TryGetValue(door.edge, out var current)) door = current;
        else return false;
        if (door.open || door.broken || ajarDoors.Contains(door.edge) || IsBeingBroken(door) || !IsLatched(door)
            || door.motion == DoorMotion.Lever || IsHeldForKey(door) || IsExitDoor(door) || NeedsKey(door)) return false;
        SwingAwayFrom(door, relayFeet);
        ajarDoors.Add(door.edge);
        doorSides[door.edge] = door.swing;
        door.pull = false;
        door.wait = 0f;
        RelaySwing(door);
        StartSwing(door, AjarDegrees, false);
        door.seconds = RelayOpenSeconds;
        if (!movingDoors.Contains(door)) movingDoors.Add(door);
        TouchPassageRevision();
        LastSwingKind = DoorSwingKind.Relay;
        LastSwingDoor = door;
        DoorOpenBegan?.Invoke(door, DoorOpenSource.Relay, false);
        return true;
    }

    // V5: a swing the Relay makes (OPEN, push, settle, break): its own speed, never held by the swing lock.
    static void RelaySwing(Door door)
    {
        door.swingKind = DoorSwingKind.Relay;
        door.fastSwing = door.swingLocked = false;
        door.bodySeconds = 0f;
    }

    /// <summary>Relay v2: true while the door on this edge is Ajar (the Relay OPENed it and nobody has opened it fully since).</summary>
    public bool IsAjar(Door door) => door != null && ajarDoors.Contains(door.edge);

    /// <summary>Relay v2's push through an Ajar door (RELAY 10: "the Relay pushes through in 0.4 s", source Relay; step V3b), in seconds.</summary>
    public const float RelayPushSeconds = .4f;

    /// <summary>
    /// Relay v2 (V3b): a door the Relay may OPEN at all: built, not the EXIT door and not locked to the player (NeedsKey).
    /// The rest of OpenAjar's refusals pass with time (a leaf still moving, a key turn, a break). Nothing calls it before
    /// FRONTROOMS_RELAY_V2.
    /// </summary>
    public bool RelayMayOpen(Door door)
    {
        if (door == null) return false;
        if (doorByEdge.TryGetValue(door.edge, out var current)) door = current;
        else return false;
        return !IsExitDoor(door) && !NeedsKey(door);
    }

    /// <summary>
    /// Relay v2's push (RELAY 10; the V3b hunter calls it, nothing does before FRONTROOMS_RELAY_V2): the Relay at
    /// <paramref name="relayFeet"/> pushes an Ajar door's leaf on to its open rest (ModuleUnits.DoorSwingDegrees) over
    /// RelayPushSeconds, on the side it already hangs to (a leaf back in its frame turns away from the Relay first, A12),
    /// so its body passes once the leaf is past DoorPassableDegrees. The door stays Ajar by edge (not open: no openDoors,
    /// Describe still offers OPEN) and SettleAjar brings the leaf back to AjarDegrees once the Relay has gone through, so
    /// a door the Relay came through rests Ajar (RELAY 10: "the rest state of a door the Relay OPENed"). No event: nothing
    /// the Relay does is a noise to the Relay or the director; the sound layer hears the hinge (and the hunter raises its
    /// own RelayDoorPushed). A body in the way stops the leaf on it. False, with nothing changed, for a door that is not
    /// built, not Ajar, open, broken, being broken, in its lever or held by a key turn.
    /// </summary>
    public bool PushAjar(Door door, Vector3 relayFeet)
    {
        if (door == null) return false;
        if (doorByEdge.TryGetValue(door.edge, out var current)) door = current;
        else return false;
        if (door.open || door.broken || !ajarDoors.Contains(door.edge) || IsBeingBroken(door) || door.motion == DoorMotion.Lever || IsHeldForKey(door)) return false;
        if (BodyDoors) { bodyRelayTouched.Add(door.edge); bodyRestAngles.Remove(door.edge); }
        SwingAwayFrom(door, relayFeet);
        doorSides[door.edge] = door.swing;
        door.pull = false;
        door.wait = 0f;
        RelaySwing(door);
        // Animator's pass (natural swing on): the shove gathers the leaf's speed over RelayPush, meets the stop at RelayContact
        // (the passage turns Open sooner than the ease-out did), knocks and floats back onto it; off: today's ease-out.
        StartSwing(door, ModuleUnits.DoorSwingDegrees, NaturalDoorSwing);
        door.seconds = RelayPushSeconds;
        if (NaturalDoorSwing) door.pushSeconds = FrontRoomsDoorSwing.RelayPush;
        if (!movingDoors.Contains(door)) movingDoors.Add(door);
        return true;
    }

    /// <summary>
    /// Relay v2 (V3b): after its push the leaf of a door still Ajar by edge swings back to AjarDegrees over
    /// RelayOpenSeconds, stopping on any body in its way. False, with nothing changed, when the door is not built, no
    /// longer Ajar (the player opened or shut it), broken, being broken, in its lever, held by a key turn, or already
    /// at AjarDegrees or less.
    /// </summary>
    public bool SettleAjar(Door door)
    {
        if (door == null) return false;
        if (doorByEdge.TryGetValue(door.edge, out var current)) door = current;
        else return false;
        if (door.open || door.broken || !ajarDoors.Contains(door.edge) || IsBeingBroken(door) || door.motion == DoorMotion.Lever || IsHeldForKey(door)) return false;
        if (BodyDoors && bodyRestAngles.ContainsKey(door.edge) && !bodyRelayTouched.Contains(door.edge)) return false;
        if (door.angle <= AjarDegrees + LatchedDegrees) return false;
        door.wait = 0f;
        RelaySwing(door);
        StartSwing(door, AjarDegrees, false);
        door.seconds = RelayOpenSeconds;
        if (!movingDoors.Contains(door)) movingDoors.Add(door);
        return true;
    }

    // ---------- Fixtures: each lamp keeps its own state ----------

    // Zone lamps (Lo-C): the cell lies in a stamped module marked back-of-house (later rooms win an overlap, as the stamp).
    static bool BackOfHouse(MapChunk data, int i, int j)
    {
        if (data.rooms == null) return false;
        for (var r = data.rooms.Length - 1; r >= 0; r--)
        {
            if (!data.rooms[r].Contains(i, j)) continue;
            var module = data.ModuleOf(r);
            return module != null && module.backOfHouse;
        }
        return false;
    }

    /// <summary>
    /// Tools and tests (Q2, A111): 1 hangs the square lamps (two L11 a cell) wherever the map would hang L03 under a non-Tall
    /// ceiling, when FrontRoomsTrofferKit.SquareAvailable, ahead of FrontRoomsLampKit.ForCell (the game visual line's Q3); -1
    /// hangs L03 there even where ForCell says Square (the baseline a test compares with); 0, the default, lets ForCell alone
    /// decide. Clones that film Q2 set 1 instead of the zone-look proto's Q branch.
    /// </summary>
    public static int SquareLampsForTools { get; set; }

    /// <summary>The lamp a map cell hangs: FrontRoomsLampKit.ForCell (the one decision; the Office room markers read it too), or
    /// SquareLampsForTools' choice. The plan view asks the same.</summary>
    public static FrontRoomsLampKit.MapLamp LampFor(ZoneTheme theme, ZoneHeight height, float ceiling, bool backOfHouse)
    {
        var kind = FrontRoomsLampKit.ForCell(theme, height, ceiling, backOfHouse);
        if (SquareLampsForTools < 0 && kind == FrontRoomsLampKit.MapLamp.Square) return FrontRoomsLampKit.MapLamp.Troffer;
        if (SquareLampsForTools > 0 && kind == FrontRoomsLampKit.MapLamp.Troffer && height != ZoneHeight.Tall && FrontRoomsTrofferKit.SquareAvailable)
            return FrontRoomsLampKit.MapLamp.Square;
        return kind;
    }

    /// <summary>Q2 is on for the game: the tools switch's choice (SquareLampsForTools), else ForCell's answer for a plain Level 0
    /// Standard troffer cell, which the game visual line's Q3 flips when it lands after this package. Scene 4's pairs
    /// (FrontRoomsStructuresKit.SquarePairRoot) follow it, so the package stays inert until then.</summary>
    public static bool SquareLampsOn => LampFor(ZoneTheme.Level0, ZoneHeight.Standard, MapGrid.CeilingHeight(ZoneHeight.Standard), false) == FrontRoomsLampKit.MapLamp.Square;

    void BuildFixture(BuiltChunk chunk, GridCoord cell, Vector3 localCenter, float height, ThemeMaterials theme, ModuleLamp lamp, int tier, bool backOfHouse = false)
    {
        // A module can take a lamp out altogether.
        if (lamp == ModuleLamp.Off) return;
        var seed = Cache.Generator.Seed;
        var fixture = new Fixture { rng = MapHash.Hash(seed, cell.x, cell.y, 211) | 1u, cell = cell };
        var root = new GameObject("Fixture " + cell);
        root.transform.SetParent(chunk.root.transform, false);
        // The lens fills whole 0.6 m ceiling tiles: X [1.2, 1.8], Z [1.2, 2.4] of the cell.
        root.transform.localPosition = localCenter + new Vector3(0f, height, ModuleUnits.TrofferOffsetZ);
        // The zone's lamp (zone lamps, Red 2026-10-31; FrontRoomsLampKit.ForCell): the Office's Standard rooms hang O-C's
        // lensed-indirect pendant, a back-of-house Low module the 4 ft wraparound, every other cell L03 (FrontRoomsTrofferKit),
        // centred on this root on the ceiling plane: "Lens" (a direct child, the one renderer TickFixtures drives, beside
        // "Light" for GlassRT), unlit housings (desktop), the pendant's lit ceiling ("Lens glow", written the same block); no
        // colliders, shadows off. Its drive is the zone lens's colour at the lamp's own level as seen (LensDrive). Without
        // the kits it builds nothing and returns null: the flat lens as before. Q2 (A111): a non-Tall troffer cell hangs two
        // L11 on a centred root (ModuleUnits.SquareLensOffsetZ), one lamp still: one Light, one mode, one drive. LampFor
        // decides: ForCell, or the tools switch (SquareLampsForTools).
        var zone = Cache.ZoneOf(cell);
        var kind = LampFor(zone.theme, zone.height, height, backOfHouse);
        // Q2 (A111 ruling 1): a square-lamp cell's root on the cell centre (its two L11 hang ModuleUnits.SquareLensOffsetZ -Z and
        // +Z of it: cell-local (1.5, 0.9) and (1.5, 2.1)). Set before the lenses are built: BuildSquare reads the plane and each
        // lens's place as it registers the lens for the Relay's body.
        if (kind == FrontRoomsLampKit.MapLamp.Square)
            root.transform.localPosition = localCenter + new Vector3(0f, height, 0f);
        // O-C's 8 ft pendant (ZL_PEND, ends at +-1.224 m, long side along z) at the troffers' +0.3 m would put its north end
        // 0.10 m into a north wall's face (1.42 m) and, at the EXIT, through the top of the sign (游戏视觉, 11-04: 26 of 60
        // Office floors). It keeps the offset only where its north edge is open into a cell of the same height; else it
        // hangs centred, both ends about 0.20 m clear of the faces.
        if (kind == FrontRoomsLampKit.MapLamp.Pendant && !PendantNorthClear(cell, zone.height))
            root.transform.localPosition = localCenter + new Vector3(0f, height, 0f);
        // At the EXIT front N (its north edge the EXIT door, the sign over it on N's side) the centred pendant still pointed
        // at the sign: its north end 0.196 m off the wall face, its body's bottom (2.30 m) under the sign's top (2.392 m).
        // It cut 0.165 m into the end-on blade (0.361 m deep) and hung 0.13 m in front of the flat sign's legend, hiding up
        // to a third of it from the approach (map line 11-11, MIT's exit sign row; integration/exit_pendant_clear: Office N
        // on 10 % of floors 2+ with the blade, 19 % with the flat sign). As a facility crew hangs a pendant clear of an exit
        // sign, N's turns a quarter on the same centre: its long side along the EXIT wall (and along the corridor that runs
        // past the door), 0.92 m clear of the blade's tip and 1.22 m of the flat sign, its ends 0.20 m clear of N's west and
        // east faces as any pendant's ends are; its light, lamp, mode and groups as before. Desktop and handheld alike, C22
        // and the walkable stair alike (one EXIT door on N's north edge in both).
        if (kind == FrontRoomsLampKit.MapLamp.Pendant && PendantAtExitFront(cell))
        {
            root.transform.localPosition = localCenter + new Vector3(0f, height, 0f);
            root.transform.localRotation = Quaternion.Euler(0f, 90f, 0f);
        }
        MeshRenderer pr, pr2 = null, glow = null;
        if (kind == FrontRoomsLampKit.MapLamp.Square)
        {
            // Q2: two L11, one FrontRoomsTrofferKit.BuildSquare each, ModuleUnits.SquareLensOffsetZ -Z and +Z of the root: the centre
            // column's 2nd and 4th tiles, not turned (identity, as filmed), both "Lens". The south (-Z) one first, so it is `panel`
            // and the root's first "Lens" child (FrontRoomsAir and GlassRT find children by name); the north one only if the south
            // one was built. No lens or a half pair is no pair: everything the two calls added comes off the root (hidden and
            // detached now, so nothing draws or finds it, then destroyed), and the cell hangs L03 at its +0.3 m exactly as before Q2.
            var before = root.transform.childCount;
            pr = FrontRoomsTrofferKit.BuildSquare(root.transform, new Vector3(0f, 0f, -ModuleUnits.SquareLensOffsetZ), Quaternion.identity, FrontRoomsTrofferKit.LensName);
            if (pr != null)
                pr2 = FrontRoomsTrofferKit.BuildSquare(root.transform, new Vector3(0f, 0f, ModuleUnits.SquareLensOffsetZ), Quaternion.identity, FrontRoomsTrofferKit.LensName);
            if (pr == null || pr2 == null)
            {
                for (var i = root.transform.childCount - 1; i >= before; i--)
                {
                    var added = root.transform.GetChild(i).gameObject;
                    added.SetActive(false);
                    added.transform.SetParent(null, false);
                    Kill(added);
                }
                kind = FrontRoomsLampKit.MapLamp.Troffer;
                root.transform.localPosition = localCenter + new Vector3(0f, height, ModuleUnits.TrofferOffsetZ);
                pr2 = null;
                pr = FrontRoomsLampKit.BuildMapLamp(kind, root.transform, out glow);
            }
        }
        else pr = FrontRoomsLampKit.BuildMapLamp(kind, root.transform, out glow);
        if (pr != null)
        {
            fixture.panel = pr;
            fixture.panel2 = pr2;
            // Q2: a whole pair only (its own Dead burns Dim below); a lens with more than one material slot keeps the block.
            fixture.square = pr2 != null;
            fixture.blockOnly = pr2 != null && pr.sharedMaterials.Length > 1;
            fixture.glow = glow;
            // Square: L03's drive (FrontRoomsLampKit.LensDrive), no gain.
            fixture.emission = FrontRoomsLampKit.LensDrive(kind, theme.lens);
        }
        else
        {
            // A box with metre UVs, so the lens textures tile as authored (0.6 x 1.2 m); a scaled cube stretched them.
            var panel = new GameObject("Lens");
            panel.transform.SetParent(root.transform, false);
            panel.transform.localPosition = new Vector3(0f, -ModuleUnits.TrofferDrop, 0f);
            panel.AddComponent<MeshFilter>().sharedMesh = FrontRoomsFilmMesh.GetPlanarBox(new Vector3(ModuleUnits.TrofferShort, ModuleUnits.TrofferLens, ModuleUnits.TrofferLong));
            pr = panel.AddComponent<MeshRenderer>();
            pr.sharedMaterial = theme.lens;
            pr.shadowCastingMode = ShadowCastingMode.Off;
            fixture.panel = pr;
            fixture.emission = theme.lens.HasProperty("_EmissionColor") ? theme.lens.GetColor("_EmissionColor") : Color.black;
        }

        // A troffer only throws light downward: a wide spot under the lamp, as
        // in the room stream, so the lit lens reads against the ceiling.
        // M1 (Lighting 12-04, research/light_design/20_light_leaks.md §1, VL527): the Light hangs over the cell's centre, whatever
        // offset the lens takes (TrofferOffsetZ, a centred or turned pendant). At the lens's +0.30 m the 162° cone put a hot band
        // at 1.8-2.2 m on every north wall, so a doorway's head lit up from a lamp its header hid (Red 12-04 15:28); over the
        // centre a north wall's head band falls from 1.15 to 0.46, as an east or west wall's. The lens stays where the tiles want it.
        var lightGo = new GameObject("Light");
        lightGo.transform.SetParent(root.transform, false);
        var overCentre = localCenter + new Vector3(0f, height, 0f) - root.transform.localPosition;
        lightGo.transform.localPosition = Quaternion.Inverse(root.transform.localRotation) * overCentre + new Vector3(0f, -ModuleUnits.LampDrop, 0f);
        lightGo.transform.localRotation = Quaternion.Euler(90f, 0f, 0f);
        var light = lightGo.AddComponent<Light>();
        ShippedShadowFilter(light);
        light.type = LightType.Spot;
        light.spotAngle = 162f;
        // A square-lamp cell's Light carries the mark FrontRooms/Surface lights the cell from its two lenses by (FrontRoomsPairLight.hlsl):
        // its walls, the door heads of the north and south ones above all, take what those two lenses give them when ray traced, not
        // M1's single point over the centre (the paragraph above speaks of the long lamp, the wrap and the pendant).
        light.innerSpotAngle = fixture.square ? ModuleUnits.SquareLightInner : 96f;
        light.color = theme.lampColor;
        light.range = height > 4f ? 12f : 10f;
        light.shadows = LightShadows.None;
        light.shadowStrength = ShadowStrength;
        light.shadowNearPlane = .1f;
        fixture.baseIntensity = theme.lampIntensity * (height > 4f ? 1.6f : 1f);
        fixture.light = light;
        fixture.offset = light.transform.position - chunk.root.transform.position;
        fixture.startGroup = StartLampGroup(cell, light.range);
        fixture.exitGroup = ExitLampGroup(cell, light.range);
        // M2: every lamp may cast, and the nearest lit ones do (PickShadows); WebGL keeps one lamp in three, near the player.
        fixture.castsShadow = NearestShadows || MapHash.Unit(MapHash.Hash(seed, cell.x, cell.y, 223)) < .34f;

        // Lamp temperament, rolled once per lamp from the seed and its cell:
        // 0 steady, 1 stutters now and then, 2 failing, 3 dead with rare blinks, 4 dim.
        var roll = Rand(ref fixture.rng);
        // The odds come from the tier the chunk was generated at (A97's tier 1: 84 % steady, 5 stutter, 4 failing, 3 dead, 4 dim).
        fixture.mode = (tierRules ?? DefaultTierRules).At(tier).LampMode(roll);
        if (lamp == ModuleLamp.Auto && FrontRoomsTransitionLightLead.On && FrontRoomsTransitionLightLead.Borders)
        {
            var rolled = fixture.mode;
            var self = Cache.ZoneOf(cell).theme;
            fixture.mode = FrontRoomsTransitionLightLead.BorderMode(rolled, self, BorderThemes(cell, borderKinds), borderKinds);
            FrontRoomsTransitionLightLead.Record(cell, self, rolled, fixture.mode);
        }
        // A97: decay is single (SingleDecay).
        if (lamp == ModuleLamp.Auto) fixture.mode = SingleDecay(cell, fixture.mode);
        // A module's lamp: Steady..Dim map onto modes 0..4.
        if (lamp != ModuleLamp.Auto) fixture.mode = (int)lamp - 1;
        // Q2 (A111 ruling 2; until always-lit, research/lamp_warn/30_always_lit.md): two dark L11 side by side are the Relay's sign
        // (A98), so a square-lamp cell's own Dead, rolled or the module's, burns Dim. After SingleDecay, which keeps the cell decided
        // Dead for its neighbours (every other cell rolls as before); before the run-time mode, which still wins (tools and tests set
        // Dead). Overrides, holds and the start / exit / blackout factors act later and are untouched. LampModeOf says the same.
        if (fixture.square && fixture.mode == 3) fixture.mode = 4;
        // A mode set at run time wins over both (the rolls above are still drawn, so the rest stay put).
        if (lampModes.TryGetValue(cell, out var set)) fixture.mode = (int)set - 1;
        fixture.ambientHold = ambientHolds.Contains(cell);
        fixture.hold = lampHolds.TryGetValue(cell, out var lookHold) ? lookHold : null;
        fixture.phase = Rand(ref fixture.rng) * 50f;
        fixture.nextEvent = 2f + Rand(ref fixture.rng) * 14f;
        chunk.fixtures.Add(fixture);
        fixtureByCell[cell] = fixture;
    }

    // The pendant's north end may pass the cell's north edge: only into an open cell of the same ceiling (no wall, door,
    // arch or window head, no soffit). Read as the lamps' border rule reads edges (BorderThemes): no chunk is generated.
    bool PendantNorthClear(GridCoord cell, ZoneHeight height)
    {
        var north = new GridCoord(cell.x, cell.y + 1);
        var kind = InStartArea(north) || InStartArea(cell) ? EdgeKind.Wall : ExitKind(cell, north, EdgeNoGenerate(cell, north));
        return kind == EdgeKind.Open && Cache.ZoneOf(north).height == height;
    }

    // N, the cell in front of the EXIT door, while an exit area stands: set before Begin, so N's chunk (X's own) is built
    // with it, its EXIT door and sign and N's turned pendant together (and without them all once the area is cleared).
    bool PendantAtExitFront(GridCoord cell) => hasExitArea && cell == exitFront;

    /// <summary>
    /// 技术美术调研 row 16 (Red 2026-11-04 14:14, "按推荐"): a light made in code with no UniversalAdditionalLightData filters its
    /// soft shadows Low in a player, while the Editor adds the component on pipeline settings and shows High. Every lamp the
    /// map, the stairwell and scene 4 make gets the component at once, Low set, bias left on pipeline settings, so the Editor
    /// and the clones show what ships (High measured +11..+40 % GPU for a change at the noise floor: research/tech_art/21_measured.md).
    /// </summary>
    public static void ShippedShadowFilter(Light light)
    {
        if (light == null) return;
        UnityEngine.Rendering.Universal.LightExtensions.GetUniversalAdditionalLightData(light).softShadowQuality = UnityEngine.Rendering.Universal.SoftShadowQuality.Low;
    }

    readonly ZoneTheme[] borderThemes = new ZoneTheme[4];
    readonly EdgeKind[] borderKinds = new EdgeKind[4];

    ZoneTheme[] BorderThemes(GridCoord cell, EdgeKind[] kinds)
    {
        for (var k = 0; k < 4; k++)
        {
            var n = k == 0 ? new GridCoord(cell.x + 1, cell.y) : k == 1 ? new GridCoord(cell.x - 1, cell.y) : k == 2 ? new GridCoord(cell.x, cell.y + 1) : new GridCoord(cell.x, cell.y - 1);
            borderThemes[k] = Cache.ZoneOf(n).theme;
            // The start area reads as walls all round (its north side is the stream room's end wall); X's edges as built (C22).
            kinds[k] = InStartArea(n) || InStartArea(cell) ? EdgeKind.Wall : ExitKind(cell, n, EdgeNoGenerate(cell, n));
        }
        return borderThemes;
    }

    // The edge between two side-by-side cells, read without generating a chunk (codex audit MAP-3), so
    // LampModeOf stays pure and a build reads no neighbour chunk. An edge on a chunk border is a pure
    // function of the seed (FrontRoomsMapGenerator.BorderEdge; FrontRoomsMapValidator checks that chunks
    // agree with it across neighbours and shifts). An inner edge comes from its own chunk; if the cache has
    // not generated that chunk, it reads as Wall (no crossing). Only LampModeOf's prediction for a far cell
    // meets that case: a chunk being built is always generated, so a build reads what Cache.Edge would.
    EdgeKind EdgeNoGenerate(GridCoord a, GridCoord b)
    {
        if (b.x < a.x || b.y < a.y) { var t = a; a = b; b = t; }
        var east = b.x > a.x;
        var chunkA = MapGrid.ChunkOf(a);
        if (chunkA != MapGrid.ChunkOf(b)) return Cache.Generator.BorderEdge(a, east);
        if (!Cache.TryGetGenerated(chunkA, out var data)) return EdgeKind.Wall;
        var o = data.Origin;
        var index = MapGrid.LocalIndex(a.x - o.x, a.y - o.y);
        return east ? data.east[index] : data.north[index];
    }

    /// <summary>
    /// Map lamps near the start area, held dark by the game while the stream
    /// rooms can be seen: a lamp with no shadow lights straight through the
    /// rooms' walls, so one switching on as its chunk streams in would
    /// brighten the room the player is standing in. North: lamps past the
    /// door line (they come up as the door opens). South: lamps beside and
    /// behind the rooms (they come up once the player has left the rooms).
    /// 0 is dark, 1 normal.
    /// </summary>
    public float StartLampsNorth { get; set; } = 1f;
    public float StartLampsSouth { get; set; } = 1f;

    /// <summary>
    /// Title-time loading (L1, FrontRooms3DGame.Prebuild.cs; 技术美术's plan 40_title_loading.md §4): this map is a prebuilt slot,
    /// built whole during the title round a stand-in nobody plays, 384 m east of the title. The game sets it before Begin and keeps
    /// it through the title: by default the game builds it in budgeted steps while the title runs (<see cref="PrebuildSteps"/>,
    /// <see cref="TrimSteps"/>; the map's own Update then neither streams nor furnishes); the tools build it in one go and trim it
    /// (<see cref="TrimToWindow"/>). At Space the game moves it behind the terminal door (<see cref="Rebase"/>), hands it the player
    /// (<see cref="SetPlayer"/>) and clears this; a slot Space cannot take (still being built, or off the print lattice) is
    /// discarded instead. While set: no key is taken by walking
    /// over it, Run! rooms run no trip test, nothing is dropped from the build (the slot keeps every chunk PrebuildWindow built), and
    /// the wall rows write both switches 0 and take no hold on the scene's fill (WallRowsStep), so nothing in the title changes;
    /// under the warm pass's <see cref="WarmLamps"/> they run as in a begun map, for the hidden twin's renders only while
    /// <see cref="WallRowsCamera"/> is set.
    /// </summary>
    public bool Prebuilding { get; set; }

    /// <summary>
    /// The warm pass's (游戏视觉's FrontRoomsWarmPass): while set on a prebuilt slot (<see cref="Prebuilding"/>), the start groups'
    /// lamps light as at the open start door (factor 1, from the map's next Update), without writing <see cref="StartLampsNorth"/>
    /// or <see cref="StartLampsSouth"/>, which the TV light and the TV Beacon's sound follow; and the wall rows and room tone run
    /// as in a begun map, so the pass draws them and the air (FrontRoomsAir draws only while _FR_WallRowsOn or _FR_StreamGateOn
    /// is 1). With <see cref="WallRowsCamera"/> set (the hidden twin, title_warm_twin 12-05 13:29: the title is on screen) they
    /// reach that camera's renders only, and the title keeps its bindings, its switches 0 and its fill (the shared tables hold the
    /// slot's data meanwhile: bindings are kept, not contents). Without it they run globally (switches 1 once bound, the map's
    /// fill hold taken), for the tools' camera tour and the game's cover re-warm (FrontRoomsWarmPass.BeginTour): safe only while
    /// nothing but the game camera inside the slot renders, under a cover, 384 m from the title (whose surfaces would read the same
    /// toroidal cells). Off again, the next step writes 0. No effect on any other map.
    /// </summary>
    public bool WarmLamps { get; set; }

    // How far a lamp's groups hold it: its start group's factor, times ExitLamps in the exit group (C22). A lamp in
    // no exit group reads exactly what it read before the exit group existed. The warm pass lights both start groups.
    float Held(Fixture f)
    {
        var held = f.startGroup == 1 ? StartLampsNorth : f.startGroup == 2 ? StartLampsSouth : 1f;
        if (WarmLamps && Prebuilding && (f.startGroup == 1 || f.startGroup == 2)) held = 1f;
        return f.exitGroup ? held * ExitLamps : held;
    }

    byte StartLampGroup(GridCoord cell, float range)
    {
        if (!hasStartArea) return 0;
        var cs = MapGrid.CellSize;
        var cx = (cell.x + .5f) * cs;
        var cz = (cell.y + .5f) * cs;
        var dx = Mathf.Max(startArea.xMin * cs - cx, 0f, cx - startArea.xMax * cs);
        var dz = Mathf.Max(startArea.yMin * cs - cz, 0f, cz - startArea.yMax * cs);
        if (dx * dx + dz * dz >= range * range) return 0;
        // Group 1 lies on the door cell's side of the door line (lit with the door's swing), group 2 behind it. The walkable
        // stair's door faces south (N' under X1), so its door side is the door row and south of it.
        if (startStair) return cell.y <= startDoorCell.y ? (byte)1 : (byte)2;
        return cell.y >= startDoorCell.y ? (byte)1 : (byte)2;
    }

    /// <summary>
    /// WebGL only (from the platform; tools may force it): per-frame Light and
    /// property-block calls go only to the lamps that can be lit, within
    /// lightRadius of the player. A lamp further away keeps its flicker clock,
    /// holds its Light off, and rewrites its lens emission only when the glow
    /// moves by more than <see cref="FarEmissionStep"/> (a stutter, a dropout,
    /// a blink), never for the steady 2–3% shimmer. A chunk whose footprint is
    /// beyond lightRadius skips the distance test altogether.
    /// </summary>
    public static bool TickFixturesNearOnly { get; set; } = Application.platform == RuntimePlatform.WebGLPlayer;

    /// <summary>
    /// Desktop and handheld (技术美术调研 row 11, Red 2026-11-04): the WebGL tick, except that an unlit lens (or a zone
    /// lamp's glow) some camera drew last frame is still written every frame, so every lens on screen is exact and the
    /// look does not change; a lens no camera drew is rewritten only when its glow moves by more than FarEmissionStep,
    /// and is exact again the frame after it comes into view. Tools set this for the old path: every lens every frame.
    /// </summary>
    public static bool TickFixturesEveryLens { get; set; }

    const float FarEmissionStep = .05f;
    static readonly int EmissionColorId = Shader.PropertyToID("_EmissionColor");
    // V1: the lens's share of its lamp's override dip (Fixture.dip); 1 when idle, so the lens is unchanged outside overrides.
    static readonly int LampDipId = Shader.PropertyToID("_FR_LampDip");

    void TickFixtures(float dt)
    {
        TickLampOverrides(dt);
        TickLampHolds(dt);
        if (player == null) return;
        // The walkable stair's forced shadows follow the chunks that come and go (never without a walkable-stair exit area).
        if (hasExitArea && exitStair && ++forcedShadowFrame >= ForcedShadowRefreshFrames)
        {
            forcedShadowFrame = 0;
            RefreshForcedShadows();
        }
        shadowTick++;
        shadowClock += dt;
        shadowPool.Clear();
        if (TickFixturesNearOnly || !TickFixturesEveryLens) { TickFixturesNear(dt, !TickFixturesNearOnly); return; }
        var p = player.position;
        foreach (var chunk in built.Values)
        foreach (var f in chunk.fixtures)
        {
            f.clock += dt;
            f.level = LampTick(f);
            var lp = f.light.transform.position;
            var d = Vector2.Distance(new Vector2(lp.x, lp.z), new Vector2(p.x, p.z));
            var held = Held(f);
            var fade = Mathf.Clamp01((lightRadius - d) / 3f) * held;
            var on = fade > 0f && f.level > .01f;
            if (f.lightOn != on) WallRowsLampSwitched(f);
            if (f.light.enabled != on) f.light.enabled = on;
            f.lightOn = on;
            if (on) f.light.intensity = f.baseIntensity * f.level * fade;
            ShadowSeen(f, d, on);
            if (!NearestShadows) SetShadow(f, (f.castsShadow && on && d < shadowRadius) || (f.forceShadow && on) ? LightShadows.Soft : LightShadows.None, ShadowStrength);
            else if (f.forceShadow || !on) SetShadow(f, f.forceShadow && on ? LightShadows.Soft : LightShadows.None, ShadowStrength);
            WriteEmission(f, Mathf.Max(.04f, f.level * held));
        }
        if (NearestShadows) PickShadows(dt);
    }

    // ---------- The nearest lamps cast (Lighting's M2, 12-04; LW5, Red 11-06 "全部按推荐") ----------

    /// <summary>
    /// A map lamp's shadow is what stops its light at a wall (research/light_design/20_light_leaks.md §2.1, §4.3). One lamp in three
    /// (a hash of its cell) used to cast within shadowRadius, so two lamps in three lit straight through every wall, whichever stood
    /// nearest. Now, on desktop and handheld, the ShadowLamps nearest lit lamps within shadowRadius cast (XZ metres to the player;
    /// a lamp the last pick chose counts ShadowHoldMetres nearer, so the set holds at its edge). A shadow taken or given up while
    /// its light stays on fades its strength over ShadowFadeSeconds, so no wall pops lit or dark in a walk; a light that has just
    /// come on takes its share at once (its shadow comes with it, never after). A lamp dark for less than ShadowKeepSeconds (a
    /// stutter's dropout) keeps its place. At most ShadowLamps + ShadowFadeSlack lamps hold a share (the worst cut at once past
    /// that), which keeps handhelds' shadowed lights well under URP's cap a camera (32 on WebGL and Android, 128 on iOS;
    /// 设置菜单's Q1). The walkable stair's forced exit lamps keep their own rule (RefreshForcedShadows) outside the count.
    /// WebGL keeps the hash (its own track, rule 5).
    /// </summary>
    public const float ShadowStrength = 1f;
    public const int ShadowLampsDesktop = 16, ShadowLampsHandheld = 8;
    const int ShadowFadeSlack = 4;
    const float ShadowFadeSeconds = .5f, ShadowHoldMetres = 1.5f, ShadowKeepSeconds = .75f;

    /// <summary>The count, read every frame; this file is its one place (设置菜单, 12-04 18:1x): ShadowLampsDesktop on desktop,
    /// ShadowLampsHandheld on iPhone and iPad unless a preset sets ShadowLampsForQuality. Overrides, when 0 or more:
    /// ShadowLampsForTools, then ShadowLampsForQuality (H30, 设置菜单 12-11 05:33, FrontRoomsQuality.Apply: the handheld presets set it
    /// from the effective SHADOWS level, LOW 2 (BATTERY, Low Power Mode) / MEDIUM 4 / HIGH 8; the desktop and WebGL leave it at -1).</summary>
    public static int ShadowLampsForQuality { get; set; } = -1;
    public static int ShadowLampsForTools { get; set; } = -1;
    static int ShadowLamps => ShadowLampsForTools >= 0 ? ShadowLampsForTools : ShadowLampsForQuality >= 0 ? ShadowLampsForQuality
        : FrontRoomsHandheld.Active ? ShadowLampsHandheld : ShadowLampsDesktop;
    static bool NearestShadows => Application.platform != RuntimePlatform.WebGLPlayer;

    readonly List<Fixture> shadowPool = new List<Fixture>();
    readonly List<Fixture> shadowHeld = new List<Fixture>();
    readonly List<Fixture> shadowLeaving = new List<Fixture>();
    int shadowTick;
    float shadowClock;
    static readonly Comparison<Fixture> ByShadowScore = (a, b) =>
        a.shadowScore != b.shadowScore ? a.shadowScore.CompareTo(b.shadowScore)
        : a.cell.x != b.cell.x ? a.cell.x.CompareTo(b.cell.x) : a.cell.y.CompareTo(b.cell.y);

    // Every lamp a tick visits, once: a candidate when it may cast, is not forced, stands within shadowRadius and is lit now or
    // was lit less than ShadowKeepSeconds ago.
    void ShadowSeen(Fixture f, float d, bool on)
    {
        f.shadowTick = shadowTick;
        f.shadowDistance = d;
        f.shadowJustLit = on && !f.shadowWasOn;
        f.shadowWasOn = on;
        if (on) f.shadowLitAt = shadowClock;
        if (!f.castsShadow || f.forceShadow || d >= shadowRadius || shadowClock - f.shadowLitAt >= ShadowKeepSeconds) return;
        f.shadowPick = shadowTick;
        shadowPool.Add(f);
    }

    // The pick: rank this tick's candidates, give the best ShadowLamps their shadows, fade the rest and last pick's lamps that are
    // no candidates now (past shadowRadius while lit); a lamp gone with its chunk, dark too long or forced drops its share at once.
    void PickShadows(float dt)
    {
        var cap = ShadowLamps;
        shadowLeaving.Clear();
        foreach (var f in shadowHeld)
        {
            if (f.shadowPick == shadowTick) continue;
            if (f.light == null || f.shadowTick != shadowTick || f.forceShadow || !f.lightOn) { DropShadow(f); continue; }
            f.shadowWanted = false;
            shadowLeaving.Add(f);
        }
        foreach (var f in shadowPool) f.shadowScore = f.shadowDistance - (f.shadowWanted ? ShadowHoldMetres : 0f);
        shadowPool.Sort(ByShadowScore);
        shadowHeld.Clear();
        var step = dt / ShadowFadeSeconds;
        var kept = 0;
        var count = shadowPool.Count + shadowLeaving.Count;
        for (var k = 0; k < count; k++)
        {
            var f = k < shadowPool.Count ? shadowPool[k] : shadowLeaving[k - shadowPool.Count];
            if (k < shadowPool.Count) f.shadowWanted = k < cap;
            var target = f.shadowWanted ? 1f : 0f;
            f.shadowShare = f.shadowJustLit ? target : Mathf.MoveTowards(f.shadowShare, target, step);
            if (f.shadowShare > 0f && ++kept > cap + ShadowFadeSlack) f.shadowShare = 0f;
            var cast = f.lightOn && f.shadowShare > 0f;
            SetShadow(f, cast ? LightShadows.Soft : LightShadows.None, cast ? ShadowStrength * f.shadowShare : ShadowStrength);
            if (f.shadowShare > 0f || f.shadowWanted) shadowHeld.Add(f);
        }
    }

    void DropShadow(Fixture f)
    {
        f.shadowShare = 0f;
        f.shadowWanted = false;
        if (f.light != null && !f.forceShadow) SetShadow(f, LightShadows.None, ShadowStrength);
    }

    // What this map last wrote on the Light, so an unchanged shadow costs no native call. A Light at rest keeps ShadowStrength.
    void SetShadow(Fixture f, LightShadows shadows, float strength)
    {
        if (f.shadowMode != shadows) { f.light.shadows = shadows; f.shadowMode = shadows; }
        if (Mathf.Abs(f.strengthWritten - strength) > 1e-4f) { f.light.shadowStrength = strength; f.strengthWritten = strength; }
    }

    /// <summary>
    /// Tools and tests (M2), after a tick: the map lamps casting now (the forced exit lamps apart), their count past the pick
    /// (ShadowLamps), the farthest casting one and the nearest lit candidate that does not cast (XZ metres; NaN when none).
    /// A settled pick has nearestBare >= farthestCast - ShadowHoldForTools.
    /// </summary>
    public int ShadowStateForTools(out int cap, out float farthestCast, out float nearestBare)
    {
        cap = ShadowLamps;
        farthestCast = float.NaN;
        nearestBare = float.NaN;
        var casting = 0;
        foreach (var chunk in built.Values)
            foreach (var f in chunk.fixtures)
            {
                if (f.forceShadow || !f.lightOn || f.shadowTick != shadowTick) continue;
                if (f.shadowMode != LightShadows.None)
                {
                    casting++;
                    if (float.IsNaN(farthestCast) || f.shadowDistance > farthestCast) farthestCast = f.shadowDistance;
                }
                else if (f.shadowPick == shadowTick && (float.IsNaN(nearestBare) || f.shadowDistance < nearestBare)) nearestBare = f.shadowDistance;
            }
        return casting;
    }

    public static float ShadowHoldForTools => ShadowHoldMetres;

    /// <summary>
    /// 技术美术调研 row 12 (Red 2026-11-04): iPhone, iPad and WebGL shade at most URP's visible additional lights a camera
    /// (UniversalRenderPipeline.maxVisibleAdditionalLights: 32 on WebGL and Android, 128 on iOS since 2026-12-11 through the
    /// embedded universal-config package), taken in culling order, so overhead lamps could drop out and reshuffle as the
    /// player turned. On those tiers the map picks its own: of the lamps within lightRadius, the LightBudgetHandheld nearest
    /// lit ones keep their light (a lens on screen counts BudgetSeenMetres nearer, a lamp already chosen BudgetHoldMetres, so
    /// the set holds at its edge); the rest fade out over BudgetFadeSeconds and stay glowing lenses, as lamps past lightRadius
    /// always are. BudgetOtherLights of URP's cap are left for the Relay's, the held item's, the doors' and the stairwells'
    /// lights (fewer of those exist on WebGL, which leaves the main light its slot there), and BudgetFadeSlack for lamps
    /// still fading out. 0 (desktop): no budget, the tick as before. Tools set LightBudgetForTools (-1: from the platform).
    /// </summary>
    public static int LightBudgetForTools { get; set; } = -1;
    /// <summary>
    /// The budget on a handheld or WebGL, from URP's cap (Red 2026-12-11 in the technical-art chat: the lamps should switch on
    /// at the same distance on both, the phone's came on later): the cap less BudgetOtherLights less BudgetFadeSlack, never
    /// under LightBudgetHandheldMin. 22 where the cap is 32 (WebGL, Android), 118 on iOS (128), 246 in the Editor on a
    /// desktop target: the Editor's cap follows the build target, not the handheld preview, so a harness standing in for
    /// WebGL or Android sets LightBudgetForTools = 22. With no more lamps than that within lightRadius it never binds and the
    /// lit set is the desktop's: one lamp per 3 m cell (a Q2 cell's two L11 are one lamp: one Light) puts at most 93-94 within
    /// 16 m (PC_Lockers, the strip-lit pool locker room, adds up to 8: a second strip lens in each of its 6 cells and its 2
    /// globes). Read once (the platform's cap cannot change while the game runs), and logged once with the cap it read.
    /// </summary>
    public static int LightBudgetHandheld
    {
        get
        {
            if (lightBudgetHandheld >= 0) return lightBudgetHandheld;
            var cap = UnityEngine.Rendering.Universal.UniversalRenderPipeline.maxVisibleAdditionalLights;
            lightBudgetHandheld = Mathf.Max(LightBudgetHandheldMin, cap - BudgetOtherLights - BudgetFadeSlack);
            Debug.Log("[FrontRoomsMap] LIGHTS - handheld light budget " + lightBudgetHandheld + " lamps (URP shades " + cap
                + " additional lights a camera; " + BudgetOtherLights + " kept for others, " + BudgetFadeSlack + " for fades)");
            return lightBudgetHandheld;
        }
    }
    static int lightBudgetHandheld = -1;
    /// <summary>
    /// The fixed budget before 2026-12-11 (a cap of 32 less 10), now the floor: a lower cap URP reports (GLES 3.0's 16)
    /// never cuts it.
    /// </summary>
    public const int LightBudgetHandheldMin = 22;
    // The Relay's, the held item's, the doors' and the stairwells' lights, kept out of the budget under URP's cap.
    const int BudgetOtherLights = 6;
    // Lamps past the budget still fading out; one more is cut at once (the list's worst first).
    const int BudgetFadeSlack = 4;
    const float BudgetFadeSeconds = .5f, BudgetSeenMetres = 2f, BudgetHoldMetres = 1.5f;

    static int LightBudget => LightBudgetForTools >= 0 ? LightBudgetForTools
        : Application.platform == RuntimePlatform.WebGLPlayer || FrontRoomsHandheld.Active ? LightBudgetHandheld : 0;

    readonly List<Fixture> budgetLit = new List<Fixture>();
    int budgetTick;
    static readonly Comparison<Fixture> ByBudgetScore = (a, b) =>
        a.budgetScore != b.budgetScore ? a.budgetScore.CompareTo(b.budgetScore)
        : a.cell.x != b.cell.x ? a.cell.x.CompareTo(b.cell.x) : a.cell.y.CompareTo(b.cell.y);

    // seen: an unlit lens a camera drew last frame is written every frame too (desktop and handheld); off on WebGL.
    void TickFixturesNear(float dt, bool seen)
    {
        var p = player.position;
        var r2 = lightRadius * lightRadius;
        var cap = LightBudget;
        if (cap > 0) { budgetTick++; budgetLit.Clear(); }
        foreach (var chunk in built.Values)
        {
            if (chunk.fixtures.Count == 0) continue;
            var root = chunk.root.transform.position;
            // Nearest point of the chunk's footprint to the player, in XZ.
            var cx = Mathf.Max(root.x - p.x, 0f, p.x - (root.x + MapGrid.ChunkSize));
            var cz = Mathf.Max(root.z - p.z, 0f, p.z - (root.z + MapGrid.ChunkSize));
            var chunkFar = cx * cx + cz * cz >= r2;
            foreach (var f in chunk.fixtures)
            {
                f.clock += dt;
                f.level = LampTick(f);
                var held = Held(f);
                var d = lightRadius;
                if (!chunkFar) d = Vector2.Distance(new Vector2(root.x + f.offset.x, root.z + f.offset.z), new Vector2(p.x, p.z));
                var fade = Mathf.Clamp01((lightRadius - d) / 3f) * held;
                var factor = Mathf.Max(.04f, f.level * held);
                if (cap > 0 && fade > 0f)
                {
                    // Within reach on a budget tier: the lens now, the light once BudgetLights has ranked every lamp.
                    // A lamp that was not a candidate last tick takes its place at once (no fade in from a spawn).
                    if (f.budgetTick != budgetTick - 1) f.budget = -1f;
                    f.budgetTick = budgetTick;
                    f.budgetDistance = d;
                    f.budgetFade = fade;
                    budgetLit.Add(f);
                    if (LensDue(f, factor)) WriteEmission(f, factor);
                    continue;
                }
                var on = fade > 0f && f.level > .01f;
                if (f.lightOn != on) { f.light.enabled = on; f.lightOn = on; WallRowsLampSwitched(f); }
                ShadowSeen(f, d, on);
                if (on)
                {
                    // Lit: the same per-frame updates as the every-lens path.
                    f.light.intensity = f.baseIntensity * f.level * fade;
                    if (!NearestShadows) SetShadow(f, (f.castsShadow && d < shadowRadius) || f.forceShadow ? LightShadows.Soft : LightShadows.None, ShadowStrength);
                    else if (f.forceShadow) SetShadow(f, LightShadows.Soft, ShadowStrength);
                    if (LensDue(f, factor)) WriteEmission(f, factor);
                    continue;
                }
                // Off: only a real change of glow reaches the renderer, or a lens on screen.
                if (f.shadowMode != LightShadows.None) SetShadow(f, LightShadows.None, ShadowStrength);
                if (seen && LensSeen(f) || Mathf.Abs(factor - f.emissionWritten) > FarEmissionStep
                    || Mathf.Abs(f.lensLevel - f.lensWritten) > FarEmissionStep || Mathf.Abs(f.lensLevel2 - f.lensWritten2) > FarEmissionStep) WriteEmission(f, factor);
            }
        }
        if (cap > 0) BudgetLights(cap, dt);
        if (NearestShadows) PickShadows(dt);
    }

    // Row 12's choice: rank the lamps within reach, light the best cap of the lit ones, fade the rest.
    void BudgetLights(int cap, float dt)
    {
        foreach (var f in budgetLit)
        {
            // The bonuses only reorder lamps a few metres apart.
            f.budgetScore = f.budgetDistance;
            if (LensSeen(f)) f.budgetScore -= BudgetSeenMetres;
            if (f.budgetWanted && f.budget >= 0f) f.budgetScore -= BudgetHoldMetres;
        }
        budgetLit.Sort(ByBudgetScore);
        var step = dt / BudgetFadeSeconds;
        int chosen = 0, lit = 0;
        foreach (var f in budgetLit)
        {
            var bright = f.level > .01f;
            // A dark lamp (Dead, a dropout) keeps its place without a slot, so its strike still lights the floor.
            f.budgetWanted = !bright || chosen < cap;
            if (bright && f.budgetWanted) chosen++;
            var target = f.budgetWanted ? 1f : 0f;
            f.budget = f.budget < 0f ? target : Mathf.MoveTowards(f.budget, target, step);
            var on = bright && f.budget > 0f && lit < cap + BudgetFadeSlack;
            if (bright && f.budget > 0f && !on) f.budget = 0f;
            if (on) lit++;
            if (f.lightOn != on) { f.light.enabled = on; f.lightOn = on; WallRowsLampSwitched(f); }
            ShadowSeen(f, f.budgetDistance, on);
            if (!NearestShadows) SetShadow(f, on && f.castsShadow && f.budgetDistance < shadowRadius ? LightShadows.Soft : LightShadows.None, ShadowStrength);
            else if ((!on || f.forceShadow) && f.shadowMode != LightShadows.None) SetShadow(f, LightShadows.None, ShadowStrength);
            if (on) f.light.intensity = f.baseIntensity * f.level * f.budgetFade * f.budget;
        }
    }

    // A lamp's lens was drawn last frame: its lens (either L11 of a square-lamp cell, Q2) or its glow. The near tick's off-lamp
    // write, the budget's seen bonus and LensDue read it.
    static bool LensSeen(Fixture f) => f.panel.isVisible || (f.panel2 != null && f.panel2.isVisible) || (f.glow != null && f.glow.isVisible);

    // H5's C6 (handhelds, FrontRoomsUserValue.Enabled): the near path's two calls write a lens only when a camera drew it (or its
    // glow) last frame or its value moved (Q0: an unchanged value is not written again, a changed one always is). With Enabled
    // false (desktop, WebGL, the Editor) every call writes, as before. A metal-halide lamp (hid) writes every call as before: it
    // keeps its block, and HidLevel retints its drive (f.emission) each tick, which the factor and the dip do not carry.
    bool LensDue(Fixture f, float factor) =>
        !FrontRoomsUserValue.Enabled || f.hid || LensSeen(f) || factor != f.emissionWritten || f.dip != f.dipWritten
        || f.lensLevel != f.lensWritten || f.lensLevel2 != f.lensWritten2;

    // The black and white round the Relay (ILampLook): what a lens shows, its lamp's light being at factor: its own level where it has one, else exactly factor.
    float LensFactor(Fixture f, float factor, float level) => level < 0f ? factor : Mathf.Clamp(level * Held(f), .04f, 1f);

    void WriteEmission(Fixture f, float factor)
    {
        // H5 (handhelds, FrontRoomsUserValue): a non-HID lens on its zone's shared material (the drive f.emission, set as the
        // block set it), its level and dip in the user value; the glow keeps its block until FrontRooms/LampGlow reads the value.
        // The factor is Max(0.04, level x Held) = 0.04 .. 1 (Level, HeldLevel and HidLevel peak at 1, an override only lowers it,
        // Held is 0 .. 1), inside the value's 0 .. 1.99994: no clamp (FrontRoomsUserValue.Lens would saturate past it anyway).
        // Q2: a square-lamp cell's second L11 takes exactly what the first takes, here and below (one drive, one level, one dip). A
        // lens with more than one material slot (blockOnly: desktop L11's depth lens) keeps the block on every tier: only a block
        // reaches every slot.
        if (FrontRoomsUserValue.Enabled && !f.hid && !f.blockOnly && FrontRoomsUserValue.CanWrite(f.panel))
        {
            var shared = FrontRoomsUserValue.LensMaterial(f.panel.sharedMaterial, f.emission);
            if (FrontRoomsUserValue.IsLens(shared))
            {
                var value = FrontRoomsUserValue.Lens(LensFactor(f, factor, f.lensLevel), f.dip);
                if (f.panel.sharedMaterial != shared) f.panel.sharedMaterial = shared;
                FrontRoomsUserValue.Write(f.panel, value);
                if (f.panel2 != null)
                {
                    // Q2: the same L11 material at the same drive, so the same shared instance and the same value (its own near the Relay: lensLevel2).
                    if (f.panel2.sharedMaterial != shared) f.panel2.sharedMaterial = shared;
                    FrontRoomsUserValue.Write(f.panel2, f.lensLevel2 == f.lensLevel ? value : FrontRoomsUserValue.Lens(LensFactor(f, factor, f.lensLevel2), f.dip));
                }
                if (f.glow != null)
                {
                    f.glow.GetPropertyBlock(block);
                    block.SetColor(EmissionColorId, f.emission * factor);
                    block.SetFloat(LampDipId, f.dip);
                    f.glow.SetPropertyBlock(block);
                }
                f.emissionWritten = factor;
                f.dipWritten = f.dip;
                f.lensWritten = f.lensLevel;
                f.lensWritten2 = f.lensLevel2;
                return;
            }
        }
        f.panel.GetPropertyBlock(block);
        block.SetColor(EmissionColorId, f.emission * LensFactor(f, factor, f.lensLevel));
        block.SetFloat(LampDipId, f.dip);
        f.panel.SetPropertyBlock(block);
        // Q2: the second L11 the same block (A111 ruling 1); the whole-renderer call reaches every material slot. Near the Relay each lens has its own level (ILampLook).
        if (f.panel2 != null)
        {
            if (f.lensLevel2 != f.lensLevel) block.SetColor(EmissionColorId, f.emission * LensFactor(f, factor, f.lensLevel2));
            f.panel2.SetPropertyBlock(block);
            if (f.lensLevel2 != f.lensLevel) block.SetColor(EmissionColorId, f.emission * LensFactor(f, factor, f.lensLevel));
        }
        if (f.glow != null) f.glow.SetPropertyBlock(block);
        f.emissionWritten = factor;
        f.dipWritten = f.dip;
        f.lensWritten = f.lensLevel;
        f.lensWritten2 = f.lensLevel2;
    }

    public void TickFixturesForTools(float dt) => TickFixtures(dt);

    /// <summary>
    /// Tools and tests in edit mode, where Update does not run and Time.time stands still: stream round a world
    /// point as Update does, with every chunk in range built and furnished now. Every chunk the map remembers
    /// dropping is first made <paramref name="ageDrops"/> seconds older, so a test can bring a dropped chunk
    /// (DropChunkForTools) back as a revisit after shiftAfterSeconds (C22: X's chunk never shifts).
    /// </summary>
    public void StreamForTools(Vector3 worldCenter, float ageDrops)
    {
        var dropped = new List<GridCoord>(droppedAt.Keys);
        foreach (var coord in dropped) droppedAt[coord] -= ageDrops;
        Stream(ChunkOf(worldCenter), int.MaxValue);
        while (DressNext(all: true)) { }
    }

    /// <summary>
    /// Tools: every lamp's Light and lens against the lamp formula, read back
    /// from the components (lit within lightRadius with level above 0.01 and
    /// its start and exit groups not held, at baseIntensity × level × fade, soft shadows
    /// as the pick (M2) or the forced exit rule gives them; otherwise off). A lit lens carries
    /// exactly the current glow and its lamp's override dip (_FR_LampDip, V1); an
    /// unlit one within <see cref="FarEmissionStep"/> of it. A square-lamp cell's
    /// second lens (Q2) carries exactly the first one's block. Returns the number of
    /// disagreements, with what they were.
    /// </summary>
    public int CheckLampStatesForTools(out int lit, out int total, List<string> problems)
    {
        lit = 0; total = 0;
        var mismatches = 0;
        var p = player.position;
        var read = new MaterialPropertyBlock();
        // Q2: the second lens's block, read beside the first's (SameLensBlock).
        var read2 = new MaterialPropertyBlock();
        // On a budget tier (row 12) the light's share is the budget's (BudgetStateForTools checks the choice itself).
        var cap = TickFixturesEveryLens && !TickFixturesNearOnly ? 0 : LightBudget;
        // M2: a lamp casts when the pick gave it a share (at ShadowStrength x its share) or, on desktop, when it is forced; at most
        // ShadowLamps + ShadowFadeSlack cast (ShadowStateForTools checks the order). WebGL: the hash within shadowRadius, as before.
        var casting = 0;
        foreach (var chunk in built.Values)
        foreach (var f in chunk.fixtures)
        {
            total++;
            var lp = f.light.transform.position;
            var d = Vector2.Distance(new Vector2(lp.x, lp.z), new Vector2(p.x, p.z));
            var held = Held(f);
            var fade = Mathf.Clamp01((lightRadius - d) / 3f) * held * (cap > 0 ? Mathf.Max(f.budget, 0f) : 1f);
            var on = fade > 0f && f.level > .01f;
            var factor = Mathf.Max(.04f, f.level * held);
            f.panel.GetPropertyBlock(read);
            var glow = read.GetColor(EmissionColorId);
            var expectedGlow = f.emission * LensFactor(f, factor, f.lensLevel);
            var forced = f.forceShadow && cap == 0;
            var expectedShadows = !NearestShadows
                ? ((f.castsShadow && d < shadowRadius) || forced ? LightShadows.Soft : LightShadows.None)
                : (forced || (!f.forceShadow && f.shadowShare > 0f) ? LightShadows.Soft : LightShadows.None);
            var expectedStrength = NearestShadows && !forced ? ShadowStrength * f.shadowShare : ShadowStrength;
            if (on && !forced && f.light.shadows != LightShadows.None) casting++;
            string problem = null;
            if (f.light.enabled != on) problem = "enabled " + f.light.enabled + " expected " + on;
            else if (on && Mathf.Abs(f.light.intensity - f.baseIntensity * f.level * fade) > 1e-4f) problem = "intensity " + f.light.intensity + " expected " + f.baseIntensity * f.level * fade;
            else if (on && f.light.shadows != expectedShadows) problem = "shadows " + f.light.shadows + " expected " + expectedShadows;
            else if (on && f.light.shadows != LightShadows.None && Mathf.Abs(f.light.shadowStrength - expectedStrength) > 1e-4f) problem = "shadow strength " + f.light.shadowStrength + " expected " + expectedStrength;
            else if (!on && f.light.shadows != LightShadows.None) problem = "shadows " + f.light.shadows + " while off";
            else if (on && (glow - expectedGlow).maxColorComponent > 1e-4f) problem = "lit glow " + glow + " expected " + expectedGlow;
            else if (on && Mathf.Abs(read.GetFloat(LampDipId) - f.dip) > 1e-5f) problem = "lens dip " + read.GetFloat(LampDipId) + " expected " + f.dip;
            else if (!on && Mathf.Abs(glow.maxColorComponent - expectedGlow.maxColorComponent) > FarEmissionStep * Mathf.Max(f.emission.maxColorComponent, 1e-6f) + 1e-4f) problem = "far glow " + glow + " expected about " + expectedGlow;
            else if (f.panel2 != null && f.lensWritten2 == f.lensWritten && !SameLensBlock(f.panel2, read, read2)) problem = "second lens " + read2.GetColor(EmissionColorId) + " dip " + read2.GetFloat(LampDipId) + " differs from the first";
            if (on) lit++;
            if (problem == null) continue;
            mismatches++;
            if (problems != null && problems.Count < 12) problems.Add(f.light.transform.parent.name + " d " + d.ToString("0.0") + " level " + f.level.ToString("0.00") + ": " + problem);
        }
        if (NearestShadows && casting > ShadowLamps + ShadowFadeSlack)
        {
            mismatches++;
            if (problems != null && problems.Count < 12) problems.Add(casting + " lamps cast, over " + ShadowLamps + " + " + ShadowFadeSlack);
        }
        return mismatches;
    }

    // Q2: a square-lamp cell's second lens carries exactly the first one's block (both are written from one block in one call).
    static bool SameLensBlock(Renderer r, MaterialPropertyBlock first, MaterialPropertyBlock scratch)
    {
        r.GetPropertyBlock(scratch);
        return scratch.GetColor(EmissionColorId) == first.GetColor(EmissionColorId) && scratch.GetFloat(LampDipId) == first.GetFloat(LampDipId);
    }

    /// <summary>
    /// Tools and tests (row 12), after a tick on a budget tier: the map lights lit, the lamps within reach, the farthest
    /// lit one and the nearest lit-level lamp left dark (real distances, metres; NaN when there is none).
    /// </summary>
    public int BudgetStateForTools(out int candidates, out float farthestLit, out float nearestDark)
    {
        candidates = budgetLit.Count;
        farthestLit = float.NaN;
        nearestDark = float.NaN;
        var lit = 0;
        foreach (var f in budgetLit)
        {
            if (f.lightOn)
            {
                lit++;
                if (float.IsNaN(farthestLit) || f.budgetDistance > farthestLit) farthestLit = f.budgetDistance;
            }
            else if (f.level > .01f && (float.IsNaN(nearestDark) || f.budgetDistance < nearestDark)) nearestDark = f.budgetDistance;
        }
        return lit;
    }

    /// <summary>Row 12's hysteresis: a dark lamp may stand this much nearer than the farthest lit one (no lens is seen in a batch).</summary>
    public const float BudgetHoldForTools = BudgetHoldMetres;

    // ---------- Ambient flicker and its limits (M2: RELAY_PURSUIT_REDESIGN.md §9.5; lamp check 10_lamp_look_check.md) ----------
    // The measured problem (2026-10-22): a Stutter lamp ran a PerlinNoise(t·23) strobe between 0.95 and 0.05,
    // 5-14 flashes a second per lamp, and lights a whole wall (Office: > 3 flashes/s over 37 % of a 1/4 field).
    // Every flicker mode now stays at or under 2 flashes a second by design, and a per-lamp limiter holds back
    // any change that would make a 4th flash within a second. Steady, Dim and Off, and every lamp between its
    // events, are bit-identical to before; each mode keeps its timers and its own RNG, so it stays deterministic.

    /// <summary>A flash (WCAG 2.3.1): two opposing changes of at least FlashStep of full level, the darker side under FlashDark.</summary>
    public const float FlashStep = .10f, FlashDark = .80f;
    /// <summary>The flash limiter: at most FlashMaxTransitions changes (3 flashes) in any FlashWindow seconds; the next one waits.</summary>
    public const float FlashWindow = 1f;
    public const int FlashMaxTransitions = 6;
    /// <summary>
    /// Stutter (mode 1): since A97 (Red 2026-12-09 "全部按推荐" in 系统设计's chat 灯光怪物指示逻辑; research/relay_pursuit/50_lamp_territory.md §3.2) an episode is ONE dip, down to
    /// StutterFloor..StutterFloor + StutterFloorSpread (x0.65-0.80) of the lamp's level over a 60-80 ms ramp, held 0.05-0.15 s,
    /// back over 60-80 ms, then at least 3.7 s steady (the old 5-20 s gap). No ambient event has W1's 2-3 dips 0.55 s apart any
    /// more, so those mean the Relay and nothing else. The episode's length is still drawn, so every later event keeps its time.
    /// StutterSlot (the 0.5 s slot plus W1's 0.05 s guard) still spaces dips in the episode's shape code.
    /// </summary>
    public const float StutterSlot = .55f, StutterRampMin = .06f, StutterRampMax = .08f, StutterHoldMin = .05f, StutterHoldMax = .15f;
    public const float StutterFloor = .65f, StutterFloorSpread = .15f;
    /// <summary>Failing (mode 2): a dropout is held at least FailingHoldMin, and the next starts at least FailingGap after one ends.</summary>
    public const float FailingHoldMin = .34f, FailingGap = 1.1f;
    /// <summary>Dead (mode 3): one strike, at most one per DeadStrikeGap seconds.</summary>
    public const float DeadStrikeGap = 4f;
    /// <summary>Reduce flashing: an ambient dip is one sag to this share of the lamp's level, in and out over ReducedFlashingEnvelopeSeconds
    /// (A97, 12-09: x0.85, shallower than the warning's own x0.7, so the warning stays the deeper sign; it was x0.7 too).</summary>
    public const float ReducedAmbientDepth = .85f;

    // LampsSteady: a lamp's own level without its temper: lit, or Dim (a Dead one too: FrontRoomsWarnLook puts lamps out, nothing else does).
    static float SteadyLevel(Fixture f) => f.mode == 5 ? 0f : f.mode == 3 || f.mode == 4 ? .42f : 1f;

    static float Level(Fixture f)
    {
        var t = f.clock + f.phase;
        // Reduce flashing (Settings): no on/off strobe. Clocks and the RNG advance exactly as before.
        var calm = FrontRoomsSettings.ReduceFlashing;
        switch (f.mode)
        {
            case 1:
                return Limit(f, Stutter(f, t, calm));
            case 2:
                return Limit(f, Failing(f, t, calm));
            case 3:
                return Limit(f, DeadBlink(f, calm));
            case 4:
                return .42f + .03f * Mathf.Sin(t * 90f);
            case 5:
                // Killed at run time (SetLampMode Off): a dark lens, the troffer still there.
                return 0f;
            default:
                return .98f + .02f * Mathf.Sin(t * 110f);
        }
    }

    // M1: a held Stutter or Failing lamp (SetLampHold). Its own mode still runs unseen (timers, RNG, events), so
    // it is where it would have been when the hold lets go. The lamp shows a crossfade from its source (the level
    // it showed when the hold began, going over to its mode's calm level: Stutter between episodes, Failing's wave
    // with no dropout) to the held look (Steady's or Dim's own formula), through the flash limiter like the mode.
    // Fully held, it is the look exactly.
    static float HeldLevel(Fixture f)
    {
        var t = f.clock + f.phase;
        var calm = FrontRoomsSettings.ReduceFlashing;
        var h = f.hold;
        float own;
        if (f.mode == 1)
        {
            Stutter(f, t, calm);
            own = .97f + .03f * Mathf.Sin(t * 120f);
        }
        else
        {
            Failing(f, t, calm);
            var wave = .5f + .5f * Mathf.Sin(t * 3.1f) * (.7f + .3f * Mathf.Sin(t * 1.27f));
            own = .25f + .45f * wave;
        }
        var look = h.look == ModuleLamp.Dim ? .42f + .03f * Mathf.Sin(t * 90f) : .98f + .02f * Mathf.Sin(t * 110f);
        if (h.weight >= 1f) return Limit(f, look);
        var source = h.source >= 1f ? own : Mathf.Lerp(h.from, own, h.source);
        return Limit(f, Mathf.Lerp(source, look, h.weight));
    }

    // M1: a lamp's own mode between its events (where a hold may hand it back without a step).
    static bool OwnCalm(Fixture f) => f.mode == 1 ? f.episodeDips == 0 : f.mode != 2 || (!f.dropping && f.gain == 1f);

    // A97, decay is single (Red 2026-12-09 "全部按推荐"; 50_lamp_territory.md §3.2): outside a module or station a Dead lamp never
    // sits orthogonally next to another, so two dark lenses side by side mean the Relay and nothing else. An Auto lamp's Dead is
    // decided once a floor (decayDead): a Dead roll beside a cell already decided Dead burns Steady instead, and the decision holds
    // through chunk drops, rebuilds and the pool, whatever tier a rebuild rolls at. Modules and stations keep their own lamps.
    int SingleDecay(GridCoord cell, int mode)
    {
        if (decayDead.TryGetValue(cell, out var dead)) return dead ? 3 : mode == 3 ? 0 : mode;
        if (mode != 3) return mode;
        var alone = !DecidedDead(new GridCoord(cell.x + 1, cell.y)) && !DecidedDead(new GridCoord(cell.x - 1, cell.y))
            && !DecidedDead(new GridCoord(cell.x, cell.y + 1)) && !DecidedDead(new GridCoord(cell.x, cell.y - 1));
        decayDead[cell] = alone;
        return alone ? 3 : 0;
    }

    bool DecidedDead(GridCoord cell) => decayDead.TryGetValue(cell, out var dead) && dead;

    // Steady, then a stutter at its own random interval: the old timers and draws, now an episode of dips.
    static float Stutter(Fixture f, float t, bool calm)
    {
        if (f.clock >= f.nextEvent && f.eventEnd <= f.clock)
        {
            f.eventEnd = f.clock + .15f + Rand(ref f.rng) * .7f;
            f.nextEvent = f.eventEnd + 5f + Rand(ref f.rng) * 15f;
            // The episode's shape comes from the RNG's state here without drawing from it, so every later
            // event keeps its old time.
            f.episodeStart = f.clock;
            f.episodeDips = 1;   // A97: one dip (the length above is still drawn, so the next events keep their times)
            f.episodeSeed = f.rng;
        }
        if (f.episodeDips == 0) return .97f + .03f * Mathf.Sin(t * 120f);
        f.gain = StutterGain(f, f.clock - f.episodeStart, calm);
        return (.97f + .03f * Mathf.Sin(t * 120f)) * f.gain;
    }

    // The episode's gain u seconds in (1 between dips); ends the episode after its last dip (or sag).
    static float StutterGain(Fixture f, float u, bool calm)
    {
        var n = f.episodeDips;
        if (calm)
        {
            // One sag for the whole episode, held as long as the dips would have played.
            StutterDip(f, n - 1, out var down0, out var hold0, out var up0, out _);
            var until = (n - 1) * StutterSlot + down0 + hold0 + up0;
            if (u >= Mathf.Max(until, ReducedFlashingEnvelopeSeconds) + ReducedFlashingEnvelopeSeconds) { f.episodeDips = 0; return 1f; }
            return ReducedSag(u, until);
        }
        var k = Mathf.Min((int)(u / StutterSlot), n - 1);
        var x = u - k * StutterSlot;
        StutterDip(f, k, out var down, out var hold, out var up, out var depth);
        if (x >= down + hold + up)
        {
            if (k == n - 1) f.episodeDips = 0;
            return 1f;
        }
        if (x < down) return Mathf.Lerp(1f, depth, x / down);
        if (x < down + hold) return depth;
        return Mathf.Lerp(depth, 1f, (x - down - hold) / up);
    }

    // Dip k of the current episode, from the episode's seed: the ramps and the hold are the episode's (so every
    // dip's edges stay StutterSlot apart, and the first and third never come within 1 s), the depth is the dip's.
    static void StutterDip(Fixture f, int k, out float down, out float hold, out float up, out float depth)
    {
        var seed = (int)f.episodeSeed;
        down = Mathf.Lerp(StutterRampMin, StutterRampMax, MapHash.Unit(MapHash.Hash(seed, 0, 0, 239)));
        hold = Mathf.Lerp(StutterHoldMin, StutterHoldMax, MapHash.Unit(MapHash.Hash(seed, 0, 1, 239)));
        up = Mathf.Lerp(StutterRampMin, StutterRampMax, MapHash.Unit(MapHash.Hash(seed, 0, 2, 239)));
        depth = StutterFloor + StutterFloorSpread * MapHash.Unit(MapHash.Hash(seed, k, 3, 239));
    }

    // Failing ballast: never settles, drops out at its own rhythm (the old PerlinNoise above 0.72), each dropout
    // held at least FailingHoldMin and the next at least FailingGap after it ends.
    static float Failing(Fixture f, float t, bool calm)
    {
        var wave = .5f + .5f * Mathf.Sin(t * 3.1f) * (.7f + .3f * Mathf.Sin(t * 1.27f));
        var want = Mathf.PerlinNoise(t * 1.4f, f.phase) > .72f;
        if (f.dropping)
        {
            if (!want && f.clock - f.dropStart >= FailingHoldMin) { f.dropping = false; f.dropEnd = f.clock; }
        }
        else if (want && f.clock - f.dropEnd >= FailingGap) { f.dropping = true; f.dropStart = f.clock; }
        if (!calm) f.gain = f.dropping ? .05f : 1f;
        else if (f.dropping) f.gain = ReducedSag(f.clock - f.dropStart, float.PositiveInfinity);
        else if (float.IsNegativeInfinity(f.dropStart)) f.gain = 1f;
        else
        {
            // The sag comes back over its release after the dropout ends.
            var until = f.dropEnd - f.dropStart;
            var u = f.clock - f.dropStart;
            f.gain = u < Mathf.Max(until, ReducedFlashingEnvelopeSeconds) + ReducedFlashingEnvelopeSeconds ? ReducedSag(u, until) : 1f;
        }
        return (.25f + .45f * wave) * f.gain;
    }

    // Dead tube that blinks once in a long while: one strike, at most one per DeadStrikeGap, and none while a
    // warning holds the lamp's room (SetAmbientHold): a strike that starts held stays dark to its end.
    static float DeadBlink(Fixture f, bool calm)
    {
        if (f.clock >= f.nextEvent && f.eventEnd <= f.clock)
        {
            f.eventEnd = f.clock + .06f + Rand(ref f.rng) * .12f;
            f.nextEvent = f.eventEnd + 8f + Rand(ref f.rng) * 20f;
            f.strikeShown = !f.ambientHold && f.clock - f.lastStrike >= DeadStrikeGap;
            if (f.strikeShown) f.lastStrike = f.clock;
        }
        return f.clock < f.eventEnd && !calm && f.strikeShown && !f.ambientHold ? .8f : 0f;
    }

    // Reduce flashing's ambient sag, u seconds in: down to ReducedAmbientDepth over the envelope (smoothstep),
    // held to `until` (never before it is all the way down), back over the envelope. At most 0.9/s of gain.
    static float ReducedSag(float u, float until)
    {
        var r = ReducedFlashingEnvelopeSeconds;
        var down = Smooth01(u / r);
        var back = Smooth01((u - Mathf.Max(until, r)) / r);
        return 1f - (1f - ReducedAmbientDepth) * down * (1f - back);
    }

    static float Smooth01(float x)
    {
        x = Mathf.Clamp01(x);
        return x * x * (3f - 2f * x);
    }

    // The flash limiter over a flicker mode's level (§9.5, per lamp): a swing of FlashStep or more between
    // turning points whose darker side is under FlashDark is one change, counted the frame it gets there; a level
    // that would make the 7th change (a 4th flash) within FlashWindow is held back, and the lamp keeps its last
    // level until the oldest change leaves the window. Under the cap it gives the mode's level back untouched.
    static float Limit(Fixture f, float v)
    {
        var z = f.flash;
        if (z == null) f.flash = z = new FlashTrack();
        if (!z.begun)
        {
            z.begun = true;
            z.dir = 0;
            z.pivot = z.ext = z.lo = z.hi = z.last = v;
            z.counted = false;
            return v;
        }
        var dir = z.dir;
        float pivot = z.pivot, ext = z.ext, lo = z.lo, hi = z.hi;
        var counted = z.counted;
        if (dir == 0)
        {
            lo = Mathf.Min(lo, v);
            hi = Mathf.Max(hi, v);
            if (v - lo >= FlashStep) { dir = 1; pivot = lo; ext = v; counted = false; }
            else if (hi - v >= FlashStep) { dir = -1; pivot = hi; ext = v; counted = false; }
        }
        else if (dir > 0)
        {
            if (v > ext) ext = v;
            else if (ext - v >= FlashStep) { dir = -1; pivot = ext; ext = v; counted = false; }
        }
        else
        {
            if (v < ext) ext = v;
            else if (v - ext >= FlashStep) { dir = 1; pivot = ext; ext = v; counted = false; }
        }
        var change = dir != 0 && !counted
            && (dir > 0 ? ext - pivot >= FlashStep && pivot < FlashDark : pivot - ext >= FlashStep && ext < FlashDark);
        // A closed window, 1 ms wider, so two changes a frame-rounded second apart still count as one second.
        if (change && z.count == FlashMaxTransitions && z.times[z.head] >= f.clock - FlashWindow - .001f)
        {
            z.held++;
            return z.last;
        }
        z.dir = dir;
        z.pivot = pivot;
        z.ext = ext;
        z.lo = lo;
        z.hi = hi;
        z.counted = counted || change;
        if (change)
        {
            if (z.count < FlashMaxTransitions) z.times[(z.head + z.count++) % FlashMaxTransitions] = f.clock;
            else
            {
                z.times[z.head] = f.clock;
                z.head = (z.head + 1) % FlashMaxTransitions;
            }
        }
        z.last = v;
        return v;
    }

    static float Rand(ref uint state)
    {
        state ^= state << 13;
        state ^= state >> 17;
        state ^= state << 5;
        return (state & 0xffffff) / 16777216f;
    }

    // ---------- Furnishing (through the visual session's kits, when present) ----------

    static void ResolveDressers()
    {
        if (dressersResolved) return;
        dressersResolved = true;
        foreach (var assembly in AppDomain.CurrentDomain.GetAssemblies())
        {
            var kit = assembly.GetType("FrontRoomsOfficeKit");
            if (kit != null && officeDress == null && officeDressOld == null)
            {
                // Two overloads share the name: bind by parameter types. The
                // newer one takes the room's columns as obstacles.
                officeDress = kit.GetMethod("Dress", BindingFlags.Public | BindingFlags.Static, null,
                    new[] { typeof(Transform), typeof(Rect), typeof(float), typeof(int), typeof(Rect[]), typeof(Rect[]) }, null);
                if (officeDress == null)
                    officeDressOld = kit.GetMethod("Dress", BindingFlags.Public | BindingFlags.Static, null,
                        new[] { typeof(Transform), typeof(Rect), typeof(float), typeof(int), typeof(Rect[]) }, null);
            }
            if (kit != null && officeBegin == null)
                officeBegin = kit.GetMethod("BeginDress", BindingFlags.Public | BindingFlags.Static, null,
                    new[] { typeof(Transform), typeof(Rect), typeof(float), typeof(int), typeof(Rect[]), typeof(Rect[]) }, null);
            if (kit != null && officeRecordsField == null)
                officeRecordsField = kit.GetField("MapRecords", BindingFlags.Public | BindingFlags.Static);
            if (kit != null && officeRecordsClearField == null)
                officeRecordsClearField = kit.GetField("RecordsClear", BindingFlags.Public | BindingFlags.Static);
            var pile = assembly.GetType("FrontRoomsFurniturePile");
            if (pile != null && pileBuild == null)
                pileBuild = pile.GetMethod("Build", BindingFlags.Public | BindingFlags.Static, null,
                    new[] { typeof(Transform), typeof(Vector3), typeof(float), typeof(float), typeof(int) }, null);
            if (pile != null && pileBegin == null)
                pileBegin = pile.GetMethod("BeginBuild", BindingFlags.Public | BindingFlags.Static, null,
                    new[] { typeof(Transform), typeof(Vector3), typeof(float), typeof(float), typeof(int) }, null);
        }
    }

    /// <summary>
    /// Queue the chunk's rooms for furnishing: Office rooms get an office
    /// layout, large halls sometimes a furniture pile. Only rooms that are one
    /// open rectangle qualify: no later room cuts into them, and every cell
    /// has the same height and theme.
    /// </summary>
    void Furnish(BuiltChunk chunk, MapChunk data)
    {
        ResolveDressers();
        if (officeDress == null && officeDressOld == null && pileBuild == null) return;
        for (var r = 0; r < data.rooms.Length; r++)
            // A room cut by the start area is not one open space (and its props would land in the stream rooms); nor is one holding X.
            if (data.RoomIntact(r) && Cache.Generator.Uniform(data, data.rooms[r]) && !RoomInReserved(data, data.rooms[r]) && !(Cache.HasPool && PoolRoomAny(data, data.rooms[r])))
                dressQueue.Enqueue(new DressJob { chunk = chunk, data = data, room = r });
    }

    /// <summary>
    /// Furnish: carry on with the room being furnished (one budget's worth),
    /// or start the next queued room whose chunk is still standing. Returns
    /// false when nothing is left. With <paramref name="all"/> the room is
    /// finished at once (builds nobody watches: buildAllNow, RebuildChunk).
    /// </summary>
    bool DressNext(bool all = false)
    {
        if (currentJob != null)
        {
            stepWatch.Restart();
            var room = currentRoom;
            // A job whose chunk is gone is dropped without using up the frame.
            if (StepRoom(all))
            {
                NoteWork("room " + room.room + " of " + room.data.coord);
                return true;
            }
        }
        while (dressQueue.Count > 0)
        {
            var job = dressQueue.Dequeue();
            if (job.chunk.root == null || !built.TryGetValue(job.data.coord, out var current) || current != job.chunk) continue;
            stepWatch.Restart();
            // A room that gets nothing (no office, no pile, no module props) does not use up the frame.
            if (!Dress(job.chunk, job.data, job.room)) continue;
            if (currentJob != null)
            {
                currentRoom = job;
                StepRoom(all);
            }
            NoteWork("room " + job.room + " of " + job.data.coord);
            return true;
        }
        return false;
    }

    /// <summary>
    /// One budget of the open job (all of it with <paramref name="all"/>); lets
    /// it go once it is done, dropped or failed. False when its chunk was
    /// dropped or rebuilt meanwhile (nothing was done).
    /// </summary>
    bool StepRoom(bool all)
    {
        var room = currentRoom;
        var worked = true;
        try
        {
            // Its chunk was dropped or rebuilt meanwhile: stop (what it made goes with the old chunk).
            if (room.chunk.root == null || !built.TryGetValue(room.data.coord, out var standing) || standing != room.chunk)
            {
                currentJob.Cancel();
                worked = false;
            }
            else if (all) currentJob.Complete();
            else if (!currentJob.Step(dressBudgetMs)) return true;
        }
        catch (Exception e)
        {
            currentJob.Cancel();
            Debug.LogWarning("[FrontRoomsMap] Furnishing room " + room.room + " of chunk " + room.data.coord + " failed: " + e.Message);
        }
        currentJob = null;
        currentRoom = default;
        return worked;
    }

    /// <summary>Furnish room r. False when it placed nothing.</summary>
    bool Dress(BuiltChunk chunk, MapChunk data, int r)
    {
        var cs = MapGrid.CellSize;
        var room = data.rooms[r];
        var zone = Cache.ZoneOf(data.Cell(room.x, room.y));
        var height = MapGrid.CeilingHeight(zone.height);
        var roomSeed = (int)MapHash.Hash(Cache.Generator.Seed, data.coord.x * 16 + r, data.coord.y, 307, data.revision);
        var columns = Columns(data, room);
        var clear = new List<Rect>(KeepClear(data, room));
        var o = data.Origin;
        Rect? doorway = null;
        if (hasStartArea)
        {
            // The stream room's door opens onto this room: keep its swing and the way in clear.
            if (room.Contains(startDoorCell.x - o.x, startDoorCell.y - o.y))
            {
                var depth = ModuleUnits.DoorClearDepth + ModuleUnits.WallHalf;
                // The strip on the door cell's edge that faces the area: its south edge for a door north of the area, its north
                // edge for the walkable stair's far door (nothing swings into N': the far leaf swings into the stair).
                doorway = startStair
                    ? new Rect((startDoorCell.x - o.x) * cs, (startDoorCell.y - o.y + 1) * cs - depth, cs, depth)
                    : new Rect((startDoorCell.x - o.x) * cs, (startDoorCell.y - o.y) * cs, cs, depth);
                clear.Add(doorway.Value);
            }
            foreach (var w in startKeepClear)
            {
                var a = chunk.root.transform.InverseTransformPoint(new Vector3(w.xMin, 0f, w.yMin));
                var b = chunk.root.transform.InverseTransformPoint(new Vector3(w.xMax, 0f, w.yMax));
                var local = Rect.MinMaxRect(Mathf.Min(a.x, b.x), Mathf.Min(a.z, b.z), Mathf.Max(a.x, b.x), Mathf.Max(a.z, b.z));
                if (local.Overlaps(new Rect(room.x * cs, room.y * cs, room.w * cs, room.h * cs))) clear.Add(local);
            }
        }
        else
        {
            // The player starts in the middle of chunk (0, 0): keep that spot clear too.
            var mid = MapGrid.ChunkCells / 2;
            if (data.coord.x == 0 && data.coord.y == 0 && room.Contains(mid, mid))
            {
                var spawn = SpawnPoint();
                clear.Add(new Rect(spawn.x - 1f, spawn.z - 1f, 2f, 2f));
            }
        }
        try
        {
            // A module's own props go in first; the kits fill round them.
            var module = data.ModuleOf(r);
            var obstacles = new List<Rect>(columns);
            if (module != null) obstacles.AddRange(PlaceProps(chunk, room, module, clear, doorway, columns));
            var worked = obstacles.Count > columns.Count || (module?.props != null && module.props.Length > 0);
            // The fill keeps off the zone key (a metre round it) and the Relay's entries (its body and a margin).
            if (data.hasKey && room.Contains(data.keyCell.x - o.x, data.keyCell.y - o.y))
            {
                var kx = data.keySpot ? data.keyX : (data.keyCell.x - o.x + .5f) * cs;
                var kz = data.keySpot ? data.keyZ : (data.keyCell.y - o.y + .5f) * cs;
                // A raised key needs no floor kept for it only when a module prop that was placed holds it up
                // (a prop over an opening or in a column is left out, and a raised spot may have nothing under it).
                var k = new Vector2(kx, kz);
                var onPlacedProp = data.keySpot && data.keyY >= .05f && obstacles.GetRange(columns.Count, obstacles.Count - columns.Count).Exists(f => f.Contains(k));
                if (!onPlacedProp) clear.Add(new Rect(kx - .5f, kz - .5f, 1f, 1f));
            }
            if (module != null && module.markers != null)
                foreach (var mk in module.markers)
                    if (mk.kind == ModuleMarkerKind.RelayEntry)
                        clear.Add(new Rect(room.x * cs + mk.x - .4f, room.y * cs + mk.z - .4f, .8f, .8f));
            if (module != null)
            {
                // The fill sees the module's inner walls (their 0.16 m bands) as obstacles and keeps its inner doorways clear.
                foreach (var s in module.InnerStrips())
                {
                    var strip = Rect.MinMaxRect(room.x * cs + s[0], room.y * cs + s[1], room.x * cs + s[2], room.y * cs + s[3]);
                    if (s[4] > 0f) obstacles.Add(strip); else clear.Add(strip);
                }
            }
            var fill = module == null ? ModuleFill.Auto : module.fill;
            var office = fill == ModuleFill.Office || (fill == ModuleFill.Auto && zone.theme == ZoneTheme.Office);
            if (office)
            {
                if (!dressOffices) return worked;
                // The clear floor between wall faces; keep-clear strips and columns are in the same chunk-local metres.
                var floor = new Rect(room.x * cs + ModuleUnits.WallHalf, room.y * cs + ModuleUnits.WallHalf,
                    room.w * cs - ModuleUnits.WallThickness, room.h * cs - ModuleUnits.WallThickness);
                // I3 / N5 (FrontRoomsMapWorld.OfficeTerminals.cs): the zone's office terminal stands first; the fill gets its desk as an
                // obstacle and its reading stand as kept clear.
                if (DressOfficeTerminal(chunk, data, r, clear, obstacles)) worked = true;
                var args = new object[] { chunk.root.transform, floor, height, roomSeed, clear.ToArray(), obstacles.ToArray() };
                var children = chunk.root.transform.childCount;
                // OFFICE-PORT: the records stage on or off for this room (the kit reads MapRecords as the room's dressing starts).
                var kitRecords = officeRecordsField != null ? officeRecordsField.GetValue(null) : null;
                if (kitRecords != null) officeRecordsField.SetValue(null, OfficeRecords);
                if (officeRecordsClearField != null) officeRecordsClearField.SetValue(null, ExitSignFloor(o));
                try
                {
                    // The job's "office dressing" root is made now; DressNext steps the rest over the next frames.
                    if (officeBegin != null) currentJob = (FrontRoomsDressJob)officeBegin.Invoke(null, args);
                    else if (officeDress != null) officeDress.Invoke(null, args);
                    else if (officeDressOld != null) officeDressOld.Invoke(null, new object[] { chunk.root.transform, floor, height, roomSeed, clear.ToArray() });
                }
                finally
                {
                    if (kitRecords != null) officeRecordsField.SetValue(null, kitRecords);
                    if (officeRecordsClearField != null) officeRecordsClearField.SetValue(null, null);
                }
                if (OfficeDressProbe != null && chunk.root.transform.childCount > children)
                    OfficeDressProbe(chunk.root.transform.GetChild(chunk.root.transform.childCount - 1), floor, (Rect[])args[4], (Rect[])args[5]);
                return officeBegin != null || officeDress != null || officeDressOld != null || worked;
            }
            var chance = zone.height == ZoneHeight.Tall ? Mathf.Max(pileChance, .6f) : pileChance;
            // R3 (Project 2's floor bands, only on a floor that has them): no pile by the start or by N, more of them in Pressure.
            if (floorBands != null) chance = BandPileChance(floorBands, o, room.x, room.y, room.w, room.h, chance);
            // D: after a re-plan retired the bands, a room of a chunk the player may come back to within 30 s keeps the bands' pile chance.
            else if (retiredBands != null && retiredBandChunks.Contains(MapGrid.ChunkOf(o))) chance = BandPileChance(retiredBands, o, room.x, room.y, room.w, room.h, chance);
            var pile = fill == ModuleFill.Pile
                || (fill == ModuleFill.Auto && Mathf.Min(room.w, room.h) >= 4 && MapHash.Unit((uint)roomSeed) < chance);
            if (pile && pileBuild != null)
            {
                // The pile keeps off the module's props as it does off the strips.
                var keepOff = new List<Rect>(clear);
                keepOff.AddRange(obstacles.GetRange(columns.Count, obstacles.Count - columns.Count));
                if (PileSpot(room, columns, keepOff, out var center, out var radius))
                {
                    var args = new object[] { chunk.root.transform, center, radius, height, roomSeed };
                    if (pileBegin != null) currentJob = (FrontRoomsDressJob)pileBegin.Invoke(null, args);
                    else pileBuild.Invoke(null, args);
                    worked = true;
                }
            }
            return worked;
        }
        catch (Exception e)
        {
            Debug.LogWarning("[FrontRoomsMap] Furnishing room " + r + " of chunk " + data.coord + " failed: " + (e.InnerException ?? e).Message);
            return true;
        }
    }

    /// <summary>
    /// First-use loads the map would otherwise pay in the frames after the
    /// title's handoff, where the player is watching: the kit dressers found
    /// by reflection, every kit model, sidecar and slot material, one run of
    /// the dressers' code (FrontRoomsDressJob.WarmUp: off screen, changes
    /// nothing built later), the Office grade profile and, when the game set
    /// one, the start group's warm-up (StationWarmUp, A26). Call once while
    /// nothing is on screen (the game does it in Awake).
    /// </summary>
    public static void Prewarm()
    {
        ResolveDressers();
        FrontRoomsDressJob.WarmUp();
        Resources.Load<VolumeProfile>("Rendering/FrontRoomsPost_Office");
        var station = StationWarmUp;
        StationWarmUp = null;
        station?.Invoke();
    }

    /// <summary>
    /// A26: the floor-1 start group's warm-up, run once by the next Prewarm and cleared: the game sets it before
    /// Prewarm when floor 1 will have a station (one plan on a throwaway cache). Null: nothing, as before.
    /// </summary>
    public static Action StationWarmUp;

    /// <summary>
    /// A module's props, placed with the visual chat's kit library at their
    /// module positions. Returns their footprints in chunk-local metres.
    /// </summary>
    /// <param name="doorway">The stream door's opening and swing, when it opens onto this room: nothing goes there, at any height.</param>
    /// <param name="columns">The room's columns: they run floor to ceiling, so a prop on one is left out at any height.</param>
    List<Rect> PlaceProps(BuiltChunk chunk, CellRect room, RoomModuleData module, List<Rect> clear, Rect? doorway = null, List<Rect> columns = null)
    {
        var footprints = new List<Rect>();
        if (module.props == null || module.props.Length == 0) return footprints;
        var cs = MapGrid.CellSize;
        var root = new GameObject("module props").transform;
        root.SetParent(chunk.root.transform, false);
        float ox = room.x * cs, oz = room.y * cs;
        var leftOut = PropsLeftOut(module, ox, oz, clear, doorway, columns, null, out var rects);
        for (var index = 0; index < module.props.Length; index++)
        {
            var p = module.props[index];
            if (string.IsNullOrEmpty(p.kit)) continue;
            var f = KitFootprint(p.kit);
            var onFloor = p.y <= ModuleUnits.RelayHeight;
            var rect = rects[index] ?? default;
            if (leftOut[index] != null)
            {
                Debug.LogWarning("[FrontRoomsMap] Module prop " + p.kit + " at (" + p.x.ToString("0.00") + ", " + p.z.ToString("0.00") + ") " + leftOut[index] + " chunk " + chunk.root.name + "; left out.");
                continue;
            }
            var spawned = PlaceProp(module, index, root, ox, oz);
            if (spawned == null) continue;
            // Wall pieces above head height leave the floor free.
            if (f == null || !onFloor) continue;
            footprints.Add(rect);
        }
        return footprints;
    }

    /// <summary>
    /// Which of a module's props are left out, and why (null: placed), with their footprints (null for a prop with no
    /// known kit), in the metres of the room's parent (the room's south-west corner at (<paramref name="ox"/>,
    /// <paramref name="oz"/>)). Worked out for all of them first, so a desk-top item can go with the prop it stands on,
    /// whatever their order. A floor prop over a <paramref name="clear"/> rect, any prop over the
    /// <paramref name="doorway"/>, a prop in a column; then <paramref name="extra"/>'s reason (A26: the station's own
    /// rules), if any. Shared by PlaceProps and the station's set piece (FrontRoomsStationSet).
    /// </summary>
    internal static string[] PropsLeftOut(RoomModuleData module, float ox, float oz, List<Rect> clear, Rect? doorway, List<Rect> columns,
        Func<ModuleProp, float[], Rect, string> extra, out Rect?[] rects)
    {
        var count = module.props.Length;
        rects = new Rect?[count];
        var leftOut = new string[count];
        for (var index = 0; index < count; index++)
        {
            var p = module.props[index];
            var f = string.IsNullOrEmpty(p.kit) ? null : KitFootprint(p.kit);
            if (f == null) continue;
            RoomModuleData.Bounds(p, f, out var x0, out var z0, out var x1, out var z1);
            var rect = Rect.MinMaxRect(ox + x0, oz + z0, ox + x1, oz + z1);
            rects[index] = rect;
            // The map may open a wall the module drew (a chunk-border gate, a reconnection): never block it.
            if ((p.y <= ModuleUnits.RelayHeight && !p.noCollider && clear.Exists(s => s.Overlaps(rect))) || (doorway.HasValue && doorway.Value.Overlaps(rect)))
                leftOut[index] = "would block an opening of";
            // The map's columns (Auto, or the module's own) stand where they stand.
            else if (columns != null && columns.Exists(s => s.Overlaps(rect)))
                leftOut[index] = "stands in a column of";
            else if (extra != null)
                leftOut[index] = extra(p, f, rect);
        }
        for (var index = 0; index < count; index++)
        {
            // A raised item (on a desk, a cabinet) whose footprint is over a prop left out goes with it.
            var p = module.props[index];
            if (leftOut[index] != null || rects[index] == null || p.y <= .01f || p.y > ModuleUnits.RelayHeight) continue;
            for (var k = 0; k < count; k++)
                if (k != index && leftOut[k] != null && module.props[k].y <= .01f && rects[k].HasValue && rects[k].Value.Overlaps(rects[index].Value)) { leftOut[index] = "stood on a prop left out of"; break; }
        }
        return leftOut;
    }

    /// <summary>
    /// Spawn one module prop (the visual chat's kit library) under <paramref name="root"/>, the room's south-west corner
    /// at (<paramref name="ox"/>, <paramref name="oz"/>) in the root's metres, tagged for the Level Designer when
    /// TagModuleProps is on. Null when the kit library has no such kit. PlaceProps' per-prop step, shared with the
    /// station's set piece, which spawns a few a frame.
    /// </summary>
    internal GameObject PlaceProp(RoomModuleData module, int index, Transform root, float ox, float oz)
    {
        var p = module.props[index];
        var spawned = FrontRoomsKitLibrary.Spawn(p.kit, root, new Vector3(ox + p.x, p.y, oz + p.z), p.yaw, null, !p.noCollider, p.kit, anyForm: true);
        if (spawned == null) return null;
        // A module's receptacle docks the player phone (FrontRoomsMapWorld.Phone.cs).
        PhoneDockProp(p.kit, spawned);
        if (TagModuleProps)
        {
            var tag = spawned.AddComponent<FrontRoomsModulePropTag>();
            tag.module = module;
            tag.index = index;
            tag.roomOrigin = new Vector3(ox, 0f, oz);
        }
        return spawned;
    }

    static float Distance(Rect r, Vector2 p)
    {
        var dx = Mathf.Max(r.xMin - p.x, 0f, p.x - r.xMax);
        var dy = Mathf.Max(r.yMin - p.y, 0f, p.y - r.yMax);
        return Mathf.Sqrt(dx * dx + dy * dy);
    }

    /// <summary>
    /// A kit asset's footprint about its pivot and its height: (min x, min z, max x, max z, height), or null; a kit with a
    /// "screen" anchor (the CRT TV) adds its screen's centre about the pivot (x, y, z), for the station's R3 rules
    /// (RoomModuleData.ValidateStation).
    /// </summary>
    public static float[] KitFootprint(string kit)
    {
        var info = FrontRoomsKitLibrary.GetInfo(kit);
        if (info == null) return null;
        var f = info.Footprint;
        if (info.TryAnchor("screen", out var screen)) return new[] { f.xMin, f.yMin, f.xMax, f.yMax, info.Height, screen.x, screen.y, screen.z };
        return new[] { f.xMin, f.yMin, f.xMax, f.yMax, info.Height };
    }

    /// <summary>
    /// The visual chat's local Office grade (FrontRoomsPostStack.EnsureZoneVolume)
    /// over this chunk's Office cells: runs of Office cells per row, merged
    /// into rectangles down the rows, one volume each. Its 2.5 m blend hides
    /// the seams between them.
    /// </summary>
    void AddZoneGrades(BuiltChunk chunk, MapChunk data)
    {
        const int n = MapGrid.ChunkCells;
        var cs = MapGrid.CellSize;
        var open = new List<(int x0, int x1, int y0, int y1)>();
        var done = new List<(int x0, int x1, int y0, int y1)>();
        for (var j = 0; j <= n; j++)
        {
            var runs = new List<(int, int)>();
            for (var i = 0; j < n && i < n;)
            {
                if (!OfficeGraded(data.Cell(i, j))) { i++; continue; }
                var start = i;
                while (i < n && OfficeGraded(data.Cell(i, j))) i++;
                runs.Add((start, i));
            }
            var next = new List<(int x0, int x1, int y0, int y1)>();
            foreach (var rect in open)
            {
                var k = runs.IndexOf((rect.x0, rect.x1));
                if (k >= 0) { next.Add((rect.x0, rect.x1, rect.y0, j + 1)); runs.RemoveAt(k); }
                else done.Add(rect);
            }
            foreach (var run in runs) next.Add((run.Item1, run.Item2, j, j + 1));
            open = next;
        }
        for (var k = 0; k < done.Count; k++)
        {
            var rect = done[k];
            var size = new Vector3((rect.x1 - rect.x0) * cs, ModuleUnits.StandardCeiling, (rect.y1 - rect.y0) * cs);
            var center = new Vector3(rect.x0 * cs + size.x * .5f, size.y * .5f, rect.y0 * cs + size.z * .5f);
            // EnsureZoneVolume keeps one volume per parent, so each rectangle gets its own.
            var holder = new GameObject("Office grade " + k).transform;
            holder.SetParent(chunk.root.transform, false);
            FrontRoomsPostStack.EnsureZoneVolume(holder, "Office", new Bounds(center, size), 2.5f);
        }
    }

    // The stream rooms keep their own look: no Office grade over the start area,
    // nor over the cells beside it (a grade blends in 2.5 m before its box).
    // X has no grade of its own either (C22: the stairwell's look is the visual
    // chat's); the cells round it are the maze and keep theirs.
    bool OfficeGraded(GridCoord cell) =>
        !(hasStartArea && cell.x >= startArea.xMin - 1 && cell.x <= startArea.xMax && cell.y >= startArea.yMin - 1 && cell.y <= startArea.yMax)
        && !InExitArea(cell) && Cache.ZoneOf(cell).theme == ZoneTheme.Office;

    /// <summary>
    /// The pool family's zone look (contract pool_zone_look from 游戏视觉, research/bathroom_rooms/70_look_build.md "Zone
    /// look"): one FrontRoomsZoneLook volume per rectangle of cells of one pool look zone (the zone's own ambient, haze,
    /// height fog and FrontRoomsPost_&lt;zone&gt; grade, blended over 2.5 m as the Office grade), under the chunk's root, so it
    /// lives and dies with the chunk. Pool cells exist only while a pool plan is held (the structures scene's pool route,
    /// profile poolFamily on): with no plan nothing is placed. The box spans the sunk dark zone below and the tallest
    /// ceiling above. The height fog sits on C2's water (WaterAt) when the rectangle's water cells share one height (else NaN:
    /// ambient, haze and grade only).
    /// </summary>
    void AddPoolLooks(BuiltChunk chunk, MapChunk data)
    {
        if (Cache == null || !Cache.HasPool) return;
        const int n = MapGrid.ChunkCells;
        var cs = MapGrid.CellSize;
        var used = new bool[n * n];
        var k = 0;
        for (var j = 0; j < n; j++)
            for (var i = 0; i < n; i++)
            {
                if (used[j * n + i]) continue;
                var zone = PoolLookZone(data.Cell(i, j));
                if (zone == null) continue;
                // grow along the row, then down the rows while the whole run is the same look zone
                var i1 = i + 1;
                while (i1 < n && !used[j * n + i1] && PoolLookZone(data.Cell(i1, j)) == zone) i1++;
                var j1 = j + 1;
                for (var whole = true; j1 < n && whole; )
                {
                    for (var x = i; x < i1 && whole; x++) whole = !used[j1 * n + x] && PoolLookZone(data.Cell(x, j1)) == zone;
                    if (whole) j1++;
                }
                var waterY = float.NaN;
                var mixed = false;
                for (var y = j; y < j1; y++)
                    for (var x = i; x < i1; x++)
                    {
                        used[y * n + x] = true;
                        var w = WaterAt(data.Cell(x, y));
                        if (w.water != CellWater.Ankle && w.water != CellWater.Wade) continue;
                        if (float.IsNaN(waterY)) waterY = w.waterY;
                        else if (Mathf.Abs(w.waterY - waterY) > .001f) mixed = true;
                    }
                if (mixed) waterY = float.NaN;
                const float below = 3f;
                var top = ModuleUnits.TallCeiling + .2f;
                var size = new Vector3((i1 - i) * cs, top + below, (j1 - j) * cs);
                var center = new Vector3(i * cs + size.x * .5f, top - size.y * .5f, j * cs + size.z * .5f);
                var holder = new GameObject("Pool look " + k++).transform;
                holder.SetParent(chunk.root.transform, false);
                FrontRoomsZoneLook.AddMapZone(holder, zone, new Bounds(center, size), 2.5f, waterY);
            }
    }

    /// <summary>The pool look zone of a cell (16 section 3) by its C1 theme: PoolClub's Tall hall (PC_Hall) is PoolHall; null
    /// outside the pool family and for every cell with no pool plan.</summary>
    string PoolLookZone(GridCoord cell)
    {
        if (InExitArea(cell) || !IsPoolCell(cell)) return null;
        var info = Cache.ZoneOf(cell);
        if (info.theme == ZoneTheme.PoolClub) return info.height == ZoneHeight.Tall ? "PoolHall" : "PoolClub";
        if (info.theme == ZoneTheme.PoolLevel) return "PoolLevel";
        if (info.theme == ZoneTheme.PoolDark) return "PoolDark";
        return null;
    }

    /// <summary>Footprints of the columns inside a room, in chunk-local metres.</summary>
    List<Rect> Columns(MapChunk data, CellRect room)
    {
        const int n = MapGrid.ChunkCells;
        var cs = MapGrid.CellSize;
        var result = new List<Rect>();
        for (var j = room.y + 1; j < room.y + room.h; j++)
        for (var i = room.x + 1; i < room.x + room.w; i++)
        {
            if (!data.pillar[i + j * (n + 1)]) continue;
            var w = (data.pillarStyle[i + j * (n + 1)] & MapChunk.ColumnLarge) != 0 ? ModuleUnits.ColumnLarge : ModuleUnits.ColumnSmall;
            result.Add(new Rect(i * cs - w * .5f, j * cs - w * .5f, w, w));
        }
        return result;
    }

    /// <summary>
    /// Where a furniture pile goes: the room centre, or with columns the
    /// centre of the 6 m bay nearest it, sized so the pile and its 0.6 m
    /// clear ring keep off the columns and the walls, and the pile itself off
    /// every keep-clear strip (openings, the spawn). False if no pile fits.
    /// </summary>
    bool PileSpot(CellRect room, List<Rect> columns, List<Rect> clear, out Vector3 center, out float radius)
    {
        const float ring = .6f, minRadius = 1.2f;
        var cs = MapGrid.CellSize;
        var min = new Vector2(room.x * cs + ModuleUnits.WallHalf, room.y * cs + ModuleUnits.WallHalf);
        var max = new Vector2((room.x + room.w) * cs - ModuleUnits.WallHalf, (room.y + room.h) * cs - ModuleUnits.WallHalf);
        var c = (min + max) * .5f;
        if (columns.Count > 0)
        {
            // Bay centres sit half a grid off the column lines (chunk origins are multiples of 24 m, so local = world phase).
            var g = ModuleUnits.ColumnGrid;
            c = new Vector2((Mathf.Floor(c.x / g) + .5f) * g, (Mathf.Floor(c.y / g) + .5f) * g);
        }
        radius = Mathf.Min(3.2f, Mathf.Min(room.w, room.h) * cs * .22f);
        radius = Mathf.Min(radius, Mathf.Min(Mathf.Min(c.x - min.x, max.x - c.x), Mathf.Min(c.y - min.y, max.y - c.y)) - ring);
        foreach (var col in columns) radius = Mathf.Min(radius, Distance(col, c) - ring);
        foreach (var strip in clear) radius = Mathf.Min(radius, Distance(strip, c));
        center = new Vector3(c.x, 0f, c.y);
        return radius >= minRadius;
    }

    /// <summary>
    /// Every passable stretch of the room's boundary (open, doorway, door or
    /// window) gets a strip of floor kept clear along the inside of that
    /// cell edge: <see cref="ModuleUnits.EntryClearDepth"/> deep, or
    /// <see cref="ModuleUnits.DoorClearDepth"/> for a door so its leaf can
    /// swing. Dress treats the boundary as wall wherever no strip touches it.
    /// The edges are read with the exit rule (C22): a room holding N keeps the
    /// EXIT door's strip, and X's neighbours keep none on what are walls now.
    /// The start area's rule is left out on purpose, so the furnishing round
    /// the title's stream rooms stays exactly as it was (its rooms keep strips
    /// on edges the map walls: floor that stays clear, nothing worse).
    /// </summary>
    Rect[] KeepClear(MapChunk data, CellRect room)
    {
        var cs = MapGrid.CellSize;
        var clear = new List<Rect>();
        for (var y = room.y; y < room.y + room.h; y++)
        for (var x = room.x; x < room.x + room.w; x++)
        {
            var cell = data.Cell(x, y);
            foreach (var d in new[] { new GridCoord(1, 0), new GridCoord(-1, 0), new GridCoord(0, 1), new GridCoord(0, -1) })
            {
                if (room.Contains(x + d.x, y + d.y)) continue;
                var kind = ExitKind(cell, cell + d, Cache.Edge(cell, cell + d));
                if (!MapGrid.Passable(kind)) continue;
                // Strips start on the cell line, so they reach their depth from the wall face.
                var depth = (kind == EdgeKind.Door ? ModuleUnits.DoorClearDepth : ModuleUnits.EntryClearDepth) + ModuleUnits.WallHalf;
                if (d.x != 0) clear.Add(new Rect(d.x > 0 ? (x + 1) * cs - depth : x * cs, y * cs, depth, cs));
                else clear.Add(new Rect(x * cs, d.y > 0 ? (y + 1) * cs - depth : y * cs, cs, depth));
            }
        }
        return clear.ToArray();
    }

    // ---------- Interaction ----------

    public string Describe(Collider c, out bool holdToUse)
    {
        holdToUse = false;
        if (c == null) return null;
        // The player phone's targets (an outlet, the docked phone, the charging set: FrontRoomsMapWorld.Phone.cs).
        if (IsPhoneTarget(c)) return PhoneDescribe();
        // The reception's desk: the guard's phone on the guard's desk, the shut key cabinet (FrontRoomsMapWorld.ReceptionDesk.cs).
        if (IsDeskTarget(c)) return DeskDescribe();
        // A look+E key's trigger (KeyPickupNeedsE). The reception gate: the door key says READ THE EVACUATION PLAN until the read.
        if (keyByCollider.TryGetValue(c, out var takeZone)) return takeZone == DoorKeyZone && ReceptionReadPending ? ReceptionReadPrompt : "E  ·  TAKE KEY";
        // A registered locked door (a door that does not open by default): LOCKED, with no key to name (no key opens it).
        if (IsLockedDoor(c)) return LockedDoorPrompt;
        if (doorByCollider.TryGetValue(c, out var door))
        {
            // Broken, the Relay is breaking it, a key is turning in it, or it is the sealed EXIT door: nothing to do with it.
            if (door.broken || IsBeingBroken(door) || IsHeldForKey(door) || IsSealedExit(door)) return null;
            if (BodyDoors && !NeedsKey(door))
                return BodyDoorPullPrompt(door) ?? (IsAlarmArmed(door) ? "ALARMED" : null);
            if (door.open) return "E  ·  SHUT DOOR";
            // The reception gate (RG1): its two doors name where the door key is, or the unlock once it is in the hand.
            if (IsReceptionDoor(door) && NeedsKey(door)) return LockedHere(door) ? ReceptionLockedPrompt : UnlockPrompt;
            // M3 (A22): on a floor-key floor a locked door names the stair key (the EXIT, and any inner door locked there).
            if (floorKey && NeedsKey(door)) return LockedHere(door) ? LockedNeedsStairKey : UnlockPrompt;
            // C16 (V7b): an armed alarm door that needs no key says so (Kind AlarmDoor); a locked one keeps the key's words.
            if (!NeedsKey(door) && IsAlarmArmed(door)) return AlarmDoorPrompt;
            return LockedHere(door) ? "LOCKED  ·  NEEDS THIS ZONE'S KEY" : "E  ·  OPEN DOOR";
        }
        if (latchByCollider.TryGetValue(c, out var latched))
        {
            holdToUse = true;
            // C13 (V7a): a foiled window's latch says so.
            return latched.foiled ? SashPryAlarmedPrompt : SashPryPrompt;
        }
        if (windowByCollider.ContainsKey(c))
        {
            holdToUse = true;
            return "HOLD E  ·  BREAK GLASS";
        }
        return null;
    }

    /// <summary>
    /// H1: the kind of what <paramref name="c"/> is for the crosshair (AimKind); Describe gives its words.
    /// Not None exactly when Describe has a prompt, and for a broken door (Broken, no prompt). For a door
    /// that needs a key, keyZone is the zone whose key opens it from <paramref name="from"/> (KeyFor's
    /// rule: where the player stands) and haveKey whether that key is held (LockedHaveKey). M3: on a
    /// floor-key floor keyZone is FloorKeyZone for every locked door, the EXIT included.
    /// </summary>
    public AimKind Kind(Collider c, Vector3 from, out GridCoord keyZone, out bool haveKey)
    {
        keyZone = default;
        haveKey = false;
        if (c == null) return AimKind.None;
        if (IsPhoneTarget(c)) return PhoneKind();
        if (IsDeskTarget(c)) return DeskKind();
        if (keyByCollider.ContainsKey(c)) return AimKind.TakeKey;
        // A registered locked door: the padlock, as a keyless locked door (no key zone, no key held).
        if (IsLockedDoor(c)) return AimKind.Locked;
        if (doorByCollider.TryGetValue(c, out var door))
        {
            // The sealed EXIT door (C22): no prompt, so no kind.
            if (IsSealedExit(door)) return AimKind.None;
            if (door.broken) return AimKind.Broken;
            if (IsBeingBroken(door) || IsHeldForKey(door)) return AimKind.None;
            if (door.open || BodyDoors && !NeedsKey(door) && door.angle > LatchedDegrees) return AimKind.Shut;
            // C16 (V7b): an armed alarm door (not tripped this floor) answers AlarmDoor; once tripped it is a plain Open.
            if (!NeedsKey(door)) return IsAlarmArmed(door) ? AimKind.AlarmDoor : AimKind.Open;
            // The reception gate (RG1): only the door key opens its doors, from either side, named by DoorKeyZone.
            if (IsReceptionDoor(door))
            {
                keyZone = DoorKeyZone;
                haveKey = keysHeld.Contains(DoorKeyZone);
                return haveKey ? AimKind.LockedHaveKey : AimKind.Locked;
            }
            // The locked EXIT (ExitLocked, C23 round 3): no zone key fits it, so never LockedHaveKey. The floor key does (M3).
            if (IsExitDoor(door) && !floorKey) return AimKind.Locked;
            if (Cache != null)
            {
                keyZone = KeyZoneAt(CellOf(from));
                haveKey = keysHeld.Contains(keyZone);
            }
            return haveKey ? AimKind.LockedHaveKey : AimKind.Locked;
        }
        // C12: the latch, in hold and tap mode alike; C13 (V7a): a foiled window's latch answers PryAlarmed.
        if (latchByCollider.TryGetValue(c, out var latched)) return latched.foiled ? AimKind.PryAlarmed : AimKind.Pry;
        if (windowByCollider.ContainsKey(c)) return FrontRoomsSettings.TapToBreak ? AimKind.GlassTap : AimKind.Glass;
        return AimKind.None;
    }

    /// <summary>
    /// E on a door: shut it, open it, rattle it (locked), or start a key turn
    /// (keyable, with a KeyTurnOwner: the door is held and nothing is raised;
    /// the owner's unlock shot commits and opens it). Without an owner a
    /// keyable door unlocks and opens at once. A broken door: no door action and
    /// no noise, Broken with DoorBrokenTried (None for a try within
    /// BrokenDoor.Duration of the last). One being broken,
    /// one whose lever is down, one held by a key turn, or a locked door tried
    /// again within Rattle.Duration of its last rattle: nothing (None). With
    /// KeyPickupNeedsE, E on a key's trigger takes the key (KeyTaken: it is
    /// held at once and goes to the presenter, as a walk-over would).
    /// </summary>
    public UseResult Use(Collider c)
    {
        // The player phone's targets: the map makes the phone's call (Dock, Grab, GiveCharger) and answers None.
        if (IsPhoneTarget(c)) return PhoneUse();
        // The reception's desk: the guard's phone is taken (TakeLoosePhone); the shut cabinet refuses (CabinetTried).
        if (IsDeskTarget(c)) return DeskUse();
        if (c != null && keyByCollider.TryGetValue(c, out var takeZone))
        {
            // The reception gate (RG3): the door key refuses before the read; nothing is taken and nothing is heard.
            if (takeZone == DoorKeyZone && ReceptionReadPending)
            {
                RefuseDoorKey(c.bounds.center);
                return UseResult.None;
            }
            return TakeKeyByE(c) ? UseResult.KeyTaken : UseResult.None;
        }
        // A registered locked door (Red 2026-11-12): E rattles it as a keyless locked door, every press past Rattle.Duration; nothing opens.
        if (IsLockedDoor(c)) return RattleLockedDoor(c, player != null ? player.position : c.bounds.center) ? UseResult.Rattled : UseResult.None;
        if (c == null || !doorByCollider.TryGetValue(c, out var door)) return UseResult.None;
        // The sealed EXIT door (C22, D7): the map shut it for good; E does nothing, from the seal on.
        if (IsSealedExit(door)) return UseResult.None;
        // Broken for the run (Red, 2026-10-14): it can't be shut, so E is a failed try, never a door verb or a noise.
        if (door.broken)
        {
            if (doorClock - door.brokenTriedAt < FrontRoomsShotTimings.BrokenDoor.Duration) return UseResult.None;
            door.brokenTriedAt = doorClock;
            DoorBrokenTried?.Invoke(door, player != null ? player.position : door.position);
            return UseResult.Broken;
        }
        // The Relay is breaking it: hands off (Describe shows no prompt).
        if (IsBeingBroken(door)) return UseResult.None;
        // The lever is down (the door opens by itself), or a key is turning in it.
        if (door.motion == DoorMotion.Lever || IsHeldForKey(door)) return UseResult.None;
        // V5 (RELAY 10, only with SwingLock): no re-swing until the player's swing has finished.
        if (IsSwingLocked(door)) return UseResult.None;
        // A try right after a rattle: no second rattle, so the jolts and the sounds never stack.
        if (doorClock - door.rattledAt < FrontRoomsShotTimings.Rattle.Duration) return UseResult.None;
        var from = player != null ? player.position : door.position;
        if (BodyDoors && !NeedsKey(door)) return UseResult.None;
        if (door.open)
        {
            // V5: a SLAM while the game says the player is fast (PlayerFast), else an EASE.
            ShutDoor(door, from, PlayerFast ? DoorSwingKind.Slam : DoorSwingKind.Ease);
            return UseResult.Shut;
        }
        if (NeedsKey(door))
        {
            var zone = KeyFor(door, from);
            if (!zone.HasValue)
            {
                door.rattledAt = doorClock;
                // A12: the trier pushes, so the leaf jolts away from them.
                SwingAwayFrom(door, from);
                RaiseLockedTry(door.position, door, LockPoint(door, from), true);
                Rattle(door);
                return UseResult.Rattled;
            }
            if (KeyTurnOwner != null)
            {
                // The owner's shot turns the key: the door waits, held, until it commits and releases.
                // A12: the leaf will open away from the key's side, so the shot is a push from any face.
                SwingAwayFrom(door, from);
                keyTurns[door.edge] = new KeyTurnHold { zone = zone.Value, from = from };
                return UseResult.KeyTurn;
            }
            UnlockAtOnce(door, zone.Value, from);
            return UseResult.Opened;
        }
        // V5: a BARGE while the game says the player is fast (PlayerFast), else an EASE.
        OpenDoor(door, from, DoorOpenSource.Use, false, PlayerFast ? DoorSwingKind.Barge : DoorSwingKind.Ease);
        return UseResult.Opened;
    }

    /// <summary>The door whose leaf this collider is, or null.</summary>
    public Door DoorOf(Collider c) => c != null && doorByCollider.TryGetValue(c, out var door) ? door : null;

    // ---------- Locked doors: doors with no Door record that do not open by default ----------
    // Red 2026-11-12 (游戏视觉's chat 18:18:31; 交互设计's chat 18:46:29, "这里不应该叫做假门，而是任何默认打不开的门"): any door a
    // player cannot open by default reacts exactly as the keyless locked basement door. A map door that is locked already does
    // (Use, SolveBodyContact). Every other such door (游戏视觉's FrontRoomsLockedDoor on the stream's Run room doors and their
    // kits, C22's sealed stairwell leaf, the walkable stair's shut EXIT leaf) registers its leaf collider here once; USE on it
    // (map.Use: E, the pad's A, the touch USE, a look tap) and the body walking into it (SolveBodyContact, one rattle per
    // approach) both reach RattleLockedDoor, the one entry point.

    /// <summary>A door that does not open by default, as the map tries it. Its leaf collider is registered with RegisterLockedDoor.</summary>
    public interface ILockedDoor
    {
        /// <summary>The lock (or handle) on the face of a trier standing at <paramref name="from"/>, world: the jolts, the sound and the Relay's noise come from here.</summary>
        Vector3 LockPoint(Vector3 from);

        /// <summary>The leaf's own rattle, render only, away from <paramref name="from"/> (two jolts on Rattle.Jolt1 / Jolt2). Never opens it.</summary>
        void Rattle(Vector3 from);
    }

    /// <summary>The prompt on a registered locked door: a keyless locked door's, with no key to name (no key opens it).</summary>
    public const string LockedDoorPrompt = "LOCKED";

    sealed class LockedDoorEntry
    {
        public ILockedDoor door;
        public bool heard;
    }

    // Static: a locked door may be made before the map, by a dresser or a kit that never sees it, and stays across floors.
    static readonly Dictionary<Collider, LockedDoorEntry> lockedDoors = new Dictionary<Collider, LockedDoorEntry>();

    /// <summary>
    /// Make <paramref name="leaf"/> (a non-trigger collider the USE ray and the body both meet) a door that does not open by
    /// default: from now on Describe says LOCKED, Kind answers Locked, Use and the body rattle it through RattleLockedDoor.
    /// <paramref name="heard"/> false keeps the Relay deaf to it (the sealed EXIT: the floor is done, 20_design 4.5); the camera,
    /// the sound, the phone and the leaf are the same either way. Registering again replaces. Call UnregisterLockedDoor when the
    /// leaf goes (OnDestroy); a destroyed collider is never met by a ray, so a late unregister costs nothing but a dictionary row.
    /// </summary>
    public static void RegisterLockedDoor(Collider leaf, ILockedDoor door, bool heard = true)
    {
        if (leaf == null || door == null) return;
        // Rows of leaves that went without unregistering (destroyed with their root) go here, so the body's test stays off once none is left.
        lockedDoorScratch.Clear();
        foreach (var key in lockedDoors.Keys)
            if (key == null) lockedDoorScratch.Add(key);
        foreach (var key in lockedDoorScratch) lockedDoors.Remove(key);
        lockedDoorScratch.Clear();
        lockedDoors[leaf] = new LockedDoorEntry { door = door, heard = heard };
    }

    static readonly List<Collider> lockedDoorScratch = new List<Collider>();

    /// <summary>The leaf is no longer a locked door (it goes, or it may open after all).</summary>
    public static void UnregisterLockedDoor(Collider leaf)
    {
        if (!ReferenceEquals(leaf, null)) lockedDoors.Remove(leaf);
    }

    /// <summary>This collider is a registered locked door's leaf.</summary>
    public static bool IsLockedDoor(Collider c) => c != null && lockedDoors.ContainsKey(c);

    /// <summary>The registered locked door of this collider, or null.</summary>
    public static ILockedDoor LockedDoorOf(Collider c) => c != null && lockedDoors.TryGetValue(c, out var entry) ? entry.door : null;

    // This map's clocks for the registered doors it has met (the map's doorClock / bodyClock, so a new map never reads another's).
    sealed class LockedDoorTry
    {
        public float rattledAt = float.NegativeInfinity, nearAt = float.NegativeInfinity;
        public bool bumped;
    }
    readonly Dictionary<Collider, LockedDoorTry> lockedDoorTries = new Dictionary<Collider, LockedDoorTry>();

    LockedDoorTry LockedTryOf(Collider leaf)
    {
        if (!lockedDoorTries.TryGetValue(leaf, out var t))
        {
            t = new LockedDoorTry();
            lockedDoorTries.Add(leaf, t);
        }
        return t;
    }

    /// <summary>
    /// THE entry point for a door that does not open by default, tried from <paramref name="from"/> (USE, the body): exactly what a
    /// keyless locked map door does, through the same signals (RaiseLockedTry): DoorLocked at its lock (the game's two camera jolts on
    /// Rattle.Jolt1 / Jolt2, 声音设计's locked rattle, the phone's two firm ticks), LockedDoorRattled (the game: the Relay's noise at the
    /// lock and RelayDoorRattled under FRONTROOMS_RELAY_V2, unless registered unheard), then the door's own Rattle. It never opens
    /// anything and writes no EXIT stats. A try within Rattle.Duration of the last does nothing (false), so jolts and sounds never stack.
    /// </summary>
    public bool RattleLockedDoor(Collider leaf, Vector3 from)
    {
        if (leaf == null || !lockedDoors.TryGetValue(leaf, out var entry) || entry.door == null) return false;
        var t = LockedTryOf(leaf);
        if (doorClock - t.rattledAt < FrontRoomsShotTimings.Rattle.Duration) return false;
        t.rattledAt = doorClock;
        var lockPoint = entry.door.LockPoint(from);
        RaiseLockedTry(lockPoint, null, lockPoint, entry.heard);
        entry.door.Rattle(from);
        return true;
    }

    // One locked try's signals, for a keyless map door and a registered locked door alike (one road): DoorLocked at at (the game's
    // camera jolts, the sound line, the phone's ticks), then the Relay's event: DoorRattled with the map door, else LockedDoorRattled.
    void RaiseLockedTry(Vector3 at, Door door, Vector3 lockPoint, bool heard)
    {
        DoorLocked?.Invoke(at);
        if (door != null) DoorRattled?.Invoke(door, lockPoint);
        else if (heard) LockedDoorRattled?.Invoke(lockPoint);
        // The reception gate: a locked reception door tried (E or the body), for the game's events and the bots.
        if (door != null && IsReceptionDoor(door)) ReceptionDoorTried?.Invoke(door, lockPoint);
    }

    /// <summary>
    /// V5 (RELAY 10): true while SwingLock is on and this door's player swing (Ease, Barge, Slam, the Unlock's open) still
    /// runs: Use and TryOpenDoor leave it until the swing ends. A leaf resting on a body is not held (it may be turned back).
    /// </summary>
    public bool IsSwingLocked(Door door) => SwingLock && door != null && door.swingLocked && door.motion != DoorMotion.None;

    /// <summary>
    /// W5 seam: is this a locked door by the level's rule (position-independent)? Every inner door is when
    /// doors need keys (InteriorDoorsLocked: never on Floor 1 while its station is held, A13), except the EXIT
    /// door (C22, D6), which no zone key opens: its rule is its own floor-key lock, ExitLocked (C23 round 3,
    /// A13's seam, set by SetExitLocked: the game locks it on a floor-key floor, M3; whatever the keys flag),
    /// and only the floor key opens it (KeyFor). The seal (SealExit) is apart from this. It will pick the
    /// LOCKED kit member at build time, the short prompt, and is KeyFor's precondition.
    /// </summary>
    /// Run! (M8, 系统设计 2026-10-30; 11_rnx_lite 4): a Run! room's goal door (IsRunDoor) is never locked, so a key floor never
    /// ends the sprint at a locked door; with runRooms off no door is a Run door and the rule is today's.
    /// The pool's fire stair door (IsPoolFireStairDoor, the structures scene's pool route only) is an egress door and is never
    /// locked either (zone doors Map stage contract 2026-11-06: a fire door never locks against egress, and the Stair member's
    /// locked row would lose its T6 contrast); with no pool plan the rule is today's.
    /// <summary>Tools (scene 3's museum, 交互设计): a door's own lock rule, true locked, false free; null, or null for a
    /// door, keeps the floor's rule. Nothing in the game sets it.</summary>
    public Func<Door, bool?> LockRuleForTools { get; set; }

    public bool LockedByRule(Door door) => door != null && (IsReceptionDoor(door) || (!IsRunDoor(door) && !IsPoolFireStairDoor(door)
        && (IsExitDoor(door) ? exitLocked : LockRuleForTools?.Invoke(door) ?? InteriorDoorsLocked)));

    /// <summary>
    /// §7 Q3 seam, the only place the key rule lives: the zone whose key opens this door from
    /// <paramref name="from"/>, if it is held; null when none does, or when the door needs no key
    /// (not LockedByRule, or unlocked already). M3: on a floor-key floor (FloorKeyRule) the floor key
    /// (FloorKeyZone) opens the EXIT and every locked door on its floor, from anywhere, and no zone key
    /// fits. Otherwise the zone <paramref name="from"/> stands in, and never a key for the EXIT door: no
    /// zone key opens it (C23 round 3).
    /// </summary>
    public GridCoord? KeyFor(Door door, Vector3 from)
    {
        if (!NeedsKey(door) || Cache == null) return null;
        // The reception gate (RG1): its doors take the door key alone, from either side; the floor key never fits them.
        if (IsReceptionDoor(door)) return keysHeld.Contains(DoorKeyZone) ? DoorKeyZone : (GridCoord?)null;
        if (floorKey) return keysHeld.Contains(FloorKeyZone) ? FloorKeyZone : (GridCoord?)null;
        if (IsExitDoor(door)) return null;
        var zone = Cache.ZoneOf(CellOf(from)).id;
        return keysHeld.Contains(zone) ? zone : (GridCoord?)null;
    }

    // Locked by the rule and not yet opened by a key (from either side).
    bool NeedsKey(Door door) => LockedByRule(door) && !unlockedDoors.Contains(door.edge);

    /// <summary>True while a key turn holds this door (the unlock shot runs): Use and TryOpenDoor leave it, and Describe shows nothing.</summary>
    public bool IsHeldForKey(Door door) => door != null && keyTurns.ContainsKey(door.edge);

    /// <summary>The key-turn owner's heartbeat, every tick of its shot. A hold without one for Unlock.Duration + KeyTurnWatchdogGrace is resolved.</summary>
    public void RefreshKeyTurn(Door door)
    {
        if (door != null && keyTurns.TryGetValue(door.edge, out var hold)) hold.sinceRefresh = 0f;
    }

    /// <summary>
    /// The key has turned (the shot's Unlock.Commit): the door is unlocked for good, the leaf shifts
    /// Unlock.LeafShiftMetres as the bolt draws (the rig's leaf, or the cube's JoltLeaf), and
    /// DoorUnlocked is raised with the hold's zone and the keyhole. The deadbolt's slide is the
    /// shot's. The door stays held until ReleaseKeyTurn. M3: on the locked EXIT the floor key's commit
    /// lifts ExitLocked first (one ExitLockChanged(door, false): A13's chain drops), then DoorUnlocked.
    /// </summary>
    public void CommitUnlock(Door door)
    {
        if (door == null || !keyTurns.TryGetValue(door.edge, out var hold) || hold.committed) return;
        if (doorByEdge.TryGetValue(door.edge, out var current)) door = current;
        hold.committed = true;
        unlockedDoors.Add(door.edge);
        if (door.rig != null) door.rig.Jolt(FrontRoomsShotTimings.Unlock.LeafShiftMetres);
        else JoltLeaf(door, FrontRoomsShotTimings.Unlock.LeafShiftMetres, 0f, FrontRoomsShotTimings.Unlock.BoltJolt);
        if (IsExitDoor(door) && exitLocked) SetExitLocked(false);
        // The reception gate (RG1): one lock for both doors, and the door key stays in this one (out of the hand).
        var reception = UnlockReception(door);
        DoorUnlocked?.Invoke(door, hold.zone, LockPose(door, hold.from).position);
        if (reception) RaiseReceptionUnlocked(door);
    }

    /// <summary>A key turn given up before its commit: the hold goes and the door is still locked. Nothing is raised.</summary>
    public void CancelKeyTurn(Door door)
    {
        if (door != null) keyTurns.Remove(door.edge);
    }

    /// <summary>
    /// A committed key turn is over: the hold goes. <paramref name="open"/>: the door opens from
    /// <paramref name="from"/> (DoorOpenSource.Unlock), unless it is open, broken or being broken,
    /// or its chunk is gone. <paramref name="latchDrawn"/> (the push-side unlock, after its knob
    /// beat): no lever wait and no DoorHandleTurned; the leaf leaves the frame at once.
    /// </summary>
    public void ReleaseKeyTurn(Door door, bool open, Vector3 from, bool latchDrawn = false)
    {
        if (door == null || !keyTurns.Remove(door.edge) || !open) return;
        if (!doorByEdge.TryGetValue(door.edge, out var current)) return;
        if (current.open || current.broken || IsBeingBroken(current) || current.motion == DoorMotion.Lever) return;
        if (BodyDoors) BeginBodyUnlockCrack(current, from, latchDrawn);
        else OpenDoor(current, from, DoorOpenSource.Unlock, latchDrawn, DoorSwingKind.Unlock);
    }

    // No owner to turn the key (the walker, tools): unlock and open in one go, as a key turn would.
    void UnlockAtOnce(Door door, GridCoord zone, Vector3 from, bool tools = false)
    {
        keyTurns[door.edge] = new KeyTurnHold { zone = zone, from = from };
        CommitUnlock(door);
        if (tools)
        {
            keyTurns.Remove(door.edge);
            OpenDoor(door, from, DoorOpenSource.Tools, false, DoorSwingKind.Unlock);
        }
        else ReleaseKeyTurn(door, true, from);
    }

    /// <summary>Unit, flat: out of the leaf's face on <paramref name="from"/>'s side (toward the opener), as LockPoint picks the face.</summary>
    public static Vector3 LockNormal(Door door, Vector3 from)
    {
        var across = DoorRotation(door) * Vector3.right;
        across.y = 0f;
        across.Normalize();
        return Vector3.Dot(from - door.position, across) >= 0f ? across : -across;
    }

    /// <summary>
    /// The face <paramref name="from"/> stands on, in the kit's terms: S, the door root's +X face (the kit's
    /// authored S face), or P, its −X face. Since A12 the double-acting door is not mirrored for a handing and
    /// its leaf swings either way, so the face is fixed by where the point stands, as LockNormal picks it.
    /// </summary>
    public static DoorFace FaceOf(Door door, Vector3 from) => Vector3.Dot(from - door.position, DoorRotation(door) * Vector3.right) >= 0f ? DoorFace.S : DoorFace.P;

    /// <summary>Unit, flat: along the shut leaf from the latch jamb toward the hinge.</summary>
    public static Vector3 TowardHinge(Door door)
    {
        var along = DoorRotation(door) * Vector3.back;
        along.y = 0f;
        return along.normalized;
    }

    // The keyway with no rig: the spec's numbers (SPEC §6.4) on today's door root. LockPoint's height and
    // inset (1.0 m up, 0.92 m from the hinge), proud of the leaf's centre plane by half the leaf plus the
    // cylinder's 6.5 mm (±0.0315) instead of the handle's 0.03.
    const float KeyholeProud = .0065f;

    /// <summary>
    /// The keyway on <paramref name="from"/>'s face: position, and a rotation whose +Z goes into the
    /// lock and +Y is the keyhole's up. From the door's rig when it has one; on the EXIT, the keyway
    /// of A13's padlock when the visual line has dressed it (unlock_contract C1: FrontRoomsExitChain.Keyway,
    /// the padlock's plug face, +Z up into it, +Y its face); otherwise the spec's numbers on the door
    /// root. LockPoint (DoorLocked, DoorHandleTurned) keeps the handle's point.
    /// </summary>
    public Pose LockPose(Door door, Vector3 from)
    {
        if (door == null) return new Pose(from, Quaternion.identity);
        if (IsExitDoor(door) && FrontRoomsExitChain.Keyway(this, door, from, out var exitKeyway)) return exitKeyway;
        if (door.rig != null)
        {
            var face = FaceOf(door, from);
            return new Pose(door.rig.Keyhole(face), Quaternion.LookRotation(door.rig.KeyholeDir(face), door.rig.KeyholeUp(face)));
        }
        var rotation = DoorRotation(door);
        var normal = LockNormal(door, from);
        var position = door.position + rotation * Vector3.forward * (DoorWidth * .5f - ModuleUnits.DoorHandleInset) + Vector3.up * ModuleUnits.DoorHandleHeight
            + normal * (ModuleUnits.DoorLeafThickness * .5f + KeyholeProud);
        return new Pose(position, Quaternion.LookRotation(-normal, Vector3.up));
    }

    /// <summary>A shut door's lock on the side of a point: in from the latch jamb, at handle height, on the leaf's face.</summary>
    public static Vector3 LockPoint(Door door, Vector3 from)
    {
        var rotation = (door.hinge != null && door.hinge.parent != null ? door.hinge.parent.rotation : Quaternion.identity) * door.closed;
        var along = rotation * Vector3.forward;   // hinge jamb to latch jamb
        var across = rotation * Vector3.right;
        var side = Vector3.Dot(from - door.position, across) >= 0f ? 1f : -1f;
        return door.position + along * (DoorWidth * .5f - ModuleUnits.DoorHandleInset) + Vector3.up * ModuleUnits.DoorHandleHeight
            + across * side * (ModuleUnits.DoorLeafThickness * .5f + ModuleUnits.DoorHandleProud);
    }

    // ---------- Doors: the swing side, opening, shutting, a body in the way ----------

    // The leaf as its swing sees it: its reach from the hinge axis and half its thickness.
    const float LeafLength = DoorWidth - ModuleUnits.DoorLeafGap * .5f, LeafHalfThickness = ModuleUnits.DoorLeafThickness * .5f;
    // The bodies a leaf stops on: the player's capsule plus the controller's 0.03 m skin and a centimetre; the Relay's plus a centimetre.
    // (The door shot's step-in keeps its stand point clear of a leaf by the player's.)
    internal const float PlayerClearance = ModuleUnits.PlayerRadius + .04f;
    const float RelayClearance = ModuleUnits.RelayRadius + .01f;
    // A leaf within this of shut is latched: opening it takes the lever first.
    const float LatchedDegrees = .5f;
    // A leaf with only a few degrees to go still eases over at least this long.
    const float MinSwingSeconds = .1f;
    // A clear spot keeps a hand's width inside the keep-clear strip's far edge, where furniture may stand.
    const float StripMargin = .1f;
    // The open's overshoot at the stop, on the swing's own clock: it starts this long before the
    // ease-out ends and lasts this long (Open.OvershootStart to OvershootEnd after the press).
    const float OvershootLead = FrontRoomsShotTimings.Open.SwingStart + FrontRoomsShotTimings.Open.SwingSeconds - FrontRoomsShotTimings.Open.OvershootStart;
    const float OvershootLength = FrontRoomsShotTimings.Open.OvershootEnd - FrontRoomsShotTimings.Open.OvershootStart;
    // A12's push back through the frame runs at the open's starting speed (its ease-out's slope at 0), so the
    // leaf passes the frame without a pause and the far side's open carries on at the same speed.
    const float ThroughDegreesPerSecond = 2f * FrontRoomsShotTimings.Open.SwingDeg / FrontRoomsShotTimings.Open.SwingSeconds;
    // V5: a barge's push back through the frame, at the fast swing's starting speed.
    const float FastThroughDegreesPerSecond = 2f * FrontRoomsShotTimings.Open.SwingDeg / FrontRoomsShotTimings.FastSwing.SwingSeconds;

    // V5: a full 95 deg swing's seconds for this leaf's swing: the barge's and the slam's FastSwing, else Open's (every other swing).
    // A body's swing runs at the seconds its plan chose, never more than its verb's (FrontRoomsMapWorld.BodyDoors.cs).
    static float SwingSecondsOf(Door door) => door.bodySeconds > 0f ? door.bodySeconds
        : door.fastSwing ? FrontRoomsShotTimings.FastSwing.SwingSeconds : FrontRoomsShotTimings.Open.SwingSeconds;

    // A12's push back through the frame at the open's starting speed (V5: the fast swing's, or a body swing's planned one).
    static float ThroughSpeedOf(Door door) => door.bodySeconds > 0f ? 2f * FrontRoomsShotTimings.Open.SwingDeg / door.bodySeconds
        : door.fastSwing ? FastThroughDegreesPerSecond : ThroughDegreesPerSecond;

    // V5: the swing about to start is this verb's (its speed, whether the swing lock holds it); LastSwingKind follows it.
    void BeginVerb(Door door, DoorSwingKind kind)
    {
        door.swingKind = kind;
        // A new verb starts at its own speed; a body's verb is planned again (PlanBodySwing).
        door.bodySeconds = 0f;
        door.chairHeld = 0f;
        door.chairKnocked = false;
        door.fastSwing = kind == DoorSwingKind.Barge || kind == DoorSwingKind.Slam;
        door.swingLocked = kind != DoorSwingKind.Relay && kind != DoorSwingKind.World;
        LastSwingKind = kind;
        LastSwingDoor = door;
    }

    // V5: DoorMoved, then DoorSwingStarted, with LastSwingKind and LastSwingDoor this door's for both.
    void RaiseDoorMoved(Door door)
    {
        LastSwingKind = door.swingKind;
        LastSwingDoor = door;
        DoorMoved?.Invoke(door.position);
        DoorSwingStarted?.Invoke(door, door.swingKind);
    }

    /// <summary>The Relay's feet while it is out (FrontRoomsMapHunter sets this), so a moving leaf stops on its body as on the player's.</summary>
    public Func<Vector3?> RelayBody { get; set; }

    /// <summary>True while the Relay is breaking this door (kept by edge, so a rebuilt chunk's new Door reads the same): no prompt, and E does nothing.</summary>
    public bool IsBeingBroken(Door door) => door != null && breakingDoors.Contains(door.edge);

    /// <summary>FrontRoomsMapHunter: it started (true) or gave up (false) breaking this door. BreakDoor clears it.</summary>
    public void MarkBeingBroken(Door door, bool breaking)
    {
        if (door == null) return;
        if (breaking) breakingDoors.Add(door.edge);
        else breakingDoors.Remove(door.edge);
    }

    // The shut hinge's world rotation: forward runs along the wall from the hinge jamb to the latch jamb.
    static Quaternion DoorRotation(Door door) =>
        (door.hinge != null && door.hinge.parent != null ? door.hinge.parent.rotation : Quaternion.identity) * door.closed;

    // The hinge axis on the floor, on the wall's centre line.
    static Vector3 HingePoint(Door door) =>
        door.hinge != null ? door.hinge.position : door.position - DoorRotation(door) * Vector3.forward * (DoorWidth * .5f);

    /// <summary>
    /// A point in the door's own floor plan, in metres: x along the wall from
    /// the hinge axis toward the latch jamb, y out from the wall's centre line
    /// into the side the leaf swings into (negative on the stop side).
    /// </summary>
    static Vector2 DoorPlan(Door door, Vector3 point)
    {
        var rotation = DoorRotation(door);
        var offset = point - HingePoint(door);
        // The leaf swings toward the hinge's local -X for swing +1 (TickDoors turns it by -angle * swing).
        return new Vector2(Vector3.Dot(offset, rotation * Vector3.forward), Vector3.Dot(offset, rotation * Vector3.right * -door.swing));
    }

    static Vector3 FromDoorPlan(Door door, Vector2 plan, float height)
    {
        var rotation = DoorRotation(door);
        var point = HingePoint(door) + rotation * Vector3.forward * plan.x + rotation * Vector3.right * (-door.swing * plan.y);
        point.y = height;
        return point;
    }

    /// <summary>True when a point stands on the side the door's leaf swings into now (the side it is open to, or would open to from the frame); false on the other.</summary>
    public static bool OnSwingSide(Door door, Vector3 point) => door != null && DoorPlan(door, point).y > 0f;

    /// <summary>True while the leaf is in the frame (latched, or within half a degree of it): its next open picks its side.</summary>
    public static bool IsLatched(Door door) => door != null && door.angle <= LatchedDegrees;

    // A12: the point stands ahead of a leaf out of the frame, where opening it further would carry the leaf
    // toward them: its bearing from the hinge axis in the door's floor plan is past the leaf's angle.
    // Anything on the other side of the frame is behind the leaf.
    static bool AheadOfLeaf(Door door, Vector3 point)
    {
        var p = DoorPlan(door, point);
        return Mathf.Atan2(p.y, p.x) * Mathf.Rad2Deg > door.angle;
    }

    /// <summary>A12 is in: doors are double-acting (always away from the opener). Read by reflection by the Relay
    /// baseline harness (FrontRooms3DGame.Baseline.cs) so its reports say which door rule they ran under.</summary>
    public static bool DoubleActingDoors => true;

    /// <summary>
    /// A12 (Red, 2026-10-22): a leaf in the frame swings to the far side of whoever moves it. While the
    /// leaf is latched and <paramref name="from"/> stands on its swing side, the swing side turns over
    /// (nothing moves: the leaf is shut). The map calls it for every open, rattle, key turn and break; the
    /// hunter calls it as a break begins and again before every blow, so the blows jolt the leaf away from it. A leaf out of the frame
    /// keeps its side.
    /// </summary>
    public void SwingAwayFrom(Door door, Vector3 from)
    {
        // The door standing on that edge now (a rebuild mid-break makes a new Door), as JoltLeaf and BreakDoor read it.
        if (door != null && doorByEdge.TryGetValue(door.edge, out var current)) door = current;
        if (door == null || !IsLatched(door) || !OnSwingSide(door, from)) return;
        door.swing = -door.swing;
        PoseDoor(door);
    }

    /// <summary>
    /// The nearest spot to <paramref name="near"/> where a body of this radius
    /// stands clear of the leaf's whole sweep: on the swing side's latch side,
    /// off the wall and the jamb, inside the door's 1.2 m keep-clear strip
    /// (0.1 m short of its far edge) and its 3 m edge, and off a column on the
    /// cell corner (the large one, in case). The height is kept. A point the
    /// leaf cannot touch on the arc this swing sweeps (<paramref name="arcFrom"/>
    /// to <paramref name="arcTo"/>; by default a whole open with its
    /// overshoot) comes back as it is: the stop side, out of reach, or beside
    /// the hinge past the open leaf.
    /// </summary>
    public static Vector3 ClearOfSwing(Door door, Vector3 near, float bodyRadius,
        float arcFrom = 0f, float arcTo = ModuleUnits.DoorSwingDegrees + FrontRoomsShotTimings.Open.OvershootDeg)
    {
        var p = DoorPlan(door, near);
        var reach = LeafLength + LeafHalfThickness + bodyRadius;
        if (p.y <= 0f || p.magnitude >= reach) return near;
        // The same contact test the leaf uses: nothing on this arc touches the body.
        if (Mathf.Abs(LimitByBody(door, arcFrom, arcTo, near, bodyRadius) - arcTo) < 1e-3f) return near;
        var outMin = ModuleUnits.WallHalf + ModuleUnits.TrimProud + bodyRadius;
        var outMax = ModuleUnits.WallHalf + ModuleUnits.DoorClearDepth - StripMargin - bodyRadius;
        // The door is centred on its edge: the cell corner is half a cell plus half a door from the hinge.
        var cornerAlong = (MapGrid.CellSize + DoorWidth) * .5f;
        var alongMax = cornerAlong - ModuleUnits.WallHalf - bodyRadius;
        var column = new Vector2(cornerAlong - ModuleUnits.ColumnLarge * .5f, ModuleUnits.ColumnLarge * .5f);
        var best = new Vector2(alongMax, outMax);
        var bestDistance = float.MaxValue;
        const float step = .02f;
        for (var o = outMin; o <= outMax + 1e-4f; o += step)
        for (var a = 0f; a <= alongMax + 1e-4f; a += step)
        {
            var q = new Vector2(a, o);
            if (q.sqrMagnitude < reach * reach) continue;
            var dx = Mathf.Max(column.x - a, 0f);
            var dy = Mathf.Max(o - column.y, 0f);
            if (dx * dx + dy * dy < bodyRadius * bodyRadius) continue;
            var d = (q - p).sqrMagnitude;
            if (d < bestDistance) { bestDistance = d; best = q; }
        }
        return FromDoorPlan(door, best, near.y);
    }

    /// <summary>
    /// The one way a door opens (Use, TryOpenDoor, a key turn's release), always away from its opener
    /// (A12, Red 2026-10-22). A leaf in the frame goes to the far side of the opener: the lever goes
    /// down, and Open.SwingStart later the leaf leaves the frame, easing out over Open.SwingSeconds onto
    /// its 95° rest with the Open overshoot. A leaf out of the frame (caught mid-shut, or resting on a
    /// body) has no latch to free: with the opener behind it, it turns back open at once; with the
    /// opener ahead of it, it runs on back through the frame and opens to the far side
    /// (DoorMotion.Through). Opens never pull, so DoorPulled is never raised here.
    /// <paramref name="latchDrawn"/>: the latch is already drawn (the unlock's knob beat), so there is
    /// no lever wait and no DoorHandleTurned. <paramref name="kind"/> (V5): the verb; a Barge keeps the lever's
    /// SwingStart and then swings in FastSwing.SwingSeconds.
    /// </summary>
    void OpenDoor(Door door, Vector3 from, DoorOpenSource source, bool latchDrawn, DoorSwingKind kind)
    {
        SwingAwayFrom(door, from);
        BeginVerb(door, kind);
        bodyRestAngles.Remove(door.edge);
        if (source != DoorOpenSource.Body) door.bodyDriven = door.bodyFloorActive = false;
        // Animator's pass: a hand, a key or tools push the leaf from rest (it eases out of the frame); a body's swing leaves at
        // the speed its plan needs (PlanBodySwing), so the leaf stays ahead of the body.
        door.pushFromRest = source != DoorOpenSource.Body;
        var through = !IsLatched(door) && AheadOfLeaf(door, from);
        door.open = true;
        openDoors.Add(door.edge);
        ajarDoors.Remove(door.edge);
        doorSides[door.edge] = through ? -door.swing : door.swing;
        door.pull = false;
        door.wait = IsLatched(door) && !latchDrawn ? FrontRoomsShotTimings.Open.SwingStart : 0f;
        door.motion = DoorMotion.Lever;
        if (!movingDoors.Contains(door)) movingDoors.Add(door);
        TouchPassageRevision();
        // C16 (V7b): every opening that comes here is the player's (Use, TryOpenDoor, the key turn's release), from either
        // face: an armed alarm door trips at once, before DoorOpenBegan. The Relay's OPEN, push and break never come here.
        if (door.alarm) TripAlarmDoor(door);
        DoorOpenBegan?.Invoke(door, source, latchDrawn);
        if (!latchDrawn) DoorHandleTurned?.Invoke(door, LockPoint(door, from));
        if (through) BeginThrough(door);
        else if (door.wait <= 0f) BeginOpenSwing(door, 0f);
    }

    // A12's push back through the frame: the leaf runs to the frame at the open's starting speed, then
    // TickSwing turns it over and the open's ease-out carries it to the far side. The noise goes with it.
    void BeginThrough(Door door)
    {
        door.motion = DoorMotion.Through;
        door.from = door.angle;
        door.clock = 0f;
        RaiseDoorMoved(door);
    }

    /// <summary>
    /// Shut a door from a point: the leaf turns back at once on today's
    /// smoothstep over Open.SwingSeconds (the close Foley is timed on it) and
    /// lands in the frame, latched. Standing in its way on the side it is open
    /// to raises DoorPulled (the game's step aside, kept by Red's A12 answer),
    /// and the leaf rests on the body until it is clear. <paramref name="kind"/> (V5): the verb; a Slam closes over
    /// FastSwing.SwingSeconds.
    /// </summary>
    void ShutDoor(Door door, Vector3 from, DoorSwingKind kind)
    {
        BeginVerb(door, kind);
        bodyRestAngles.Remove(door.edge);
        door.bodyDriven = door.bodyFloorActive = false;
        door.open = false;
        openDoors.Remove(door.edge);
        ajarDoors.Remove(door.edge);
        door.pull = OnSwingSide(door, from);
        if (door.pull)
        {
            // Judged against the closing arc: a body the shutting leaf cannot reach stays put.
            var clear = ClearOfSwing(door, from, PlayerClearance, door.angle, 0f);
            if ((clear - from).sqrMagnitude > 1e-6f) DoorPulled?.Invoke(door, clear);
        }
        door.wait = 0f;
        door.motion = DoorMotion.Shut;
        door.shutPhase = ShutPhaseOf(door, door.angle);
        if (!movingDoors.Contains(door)) movingDoors.Add(door);
        TouchPassageRevision();
        RaiseDoorMoved(door);
    }

    // The latch is free: the leaf leaves the frame (or turns back) toward the stop. The noise goes with it.
    void BeginOpenSwing(Door door, float elapsed)
    {
        StartSwing(door, ModuleUnits.DoorSwingDegrees, true);
        // Animator's pass: a hand's (or a shoulder's) push from rest gathers the leaf's speed over its push instead of starting
        // it at full speed; the contact stays where the full-speed start had it (FrontRoomsDoorSwing.RestLaunch).
        if (door.pushFromRest) door.pushSeconds = door.fastSwing ? FrontRoomsDoorSwing.BargePush : FrontRoomsDoorSwing.EasePush;
        door.clock = elapsed;
        RaiseDoorMoved(door);
    }

    // An eased-out swing from where the leaf is to an angle, over the share of Open.SwingSeconds its turn is of the full 95°
    // (V5: of FastSwing.SwingSeconds for a barge or a slam).
    static void StartSwing(Door door, float to, bool bump)
    {
        door.motion = DoorMotion.Swing;
        door.from = door.angle;
        door.to = to;
        door.clock = 0f;
        door.seconds = Mathf.Max(MinSwingSeconds, SwingSecondsOf(door) * Mathf.Abs(to - door.angle) / FrontRoomsShotTimings.Open.SwingDeg);
        door.bump = bump;
        door.settleReturn = false;
        // Animator's pass: a swing leaves at its launch speed unless its starter sets a push; a move with no stop to meet eases
        // on SettleOver(seconds) unless its starter sets its own Settle.
        door.pushSeconds = 0f;
        door.approachSet = false;
    }

    // The open a bump swing runs (FrontRoomsDoorSwing.Open): from where it started to its stop, leaving at 2 x span / seconds
    // (the old ease-out's start, a body plan's omega) or, with a push (a hand, a shoulder, the Relay), gathering speed from
    // rest to a launch that meets the stop when the full-speed start would have (the Relay's: at RelayContact).
    static FrontRoomsDoorSwing.Open NaturalOpenOf(Door door)
    {
        var span = door.to - door.from;
        var impulse = span > 1e-3f ? 2f * span / door.seconds : 1f;
        var keep = NaturalKeep(door);
        var open = new FrontRoomsDoorSwing.Open
        {
            from = door.from, stop = door.to, launch = impulse, push = 0f, keep = keep, stopping = FrontRoomsDoorSwing.MapStop
        };
        if (door.pushSeconds > 0f && span > 1e-3f)
        {
            open.push = door.pushSeconds;
            open.launch = door.swingKind == DoorSwingKind.Relay
                ? FrontRoomsDoorSwing.LaunchFor(door.from, door.to, door.pushSeconds, keep, FrontRoomsDoorSwing.RelayContact, FrontRoomsDoorSwing.Carry, 0f)
                : FrontRoomsDoorSwing.RestLaunch(door.from, door.to, impulse, door.pushSeconds, keep);
        }
        return open;
    }

    /// <summary>
    /// Natural swing (game visual line, 2026-11-12; Red 18:21:55, the opening "too precise", no rebound at the widest angle;
    /// research/double_doors/30_build.md "Natural door swing"; the curves are FrontRoomsDoorSwing, in the visual line's
    /// Rendering/Doors). A player's open to its stop (a bump swing: Ease, Barge, the Unlock's open, a Through's far side) leaves
    /// at today's launch speed (2 x span / seconds: the ease-out's start, the body plan's omega, so every plan still holds:
    /// the new curve is ahead of the old one until the contact), coasts keeping NaturalKeep of it, meets its stop, knocks
    /// back (about 3 deg after a walk's push, at most 7 after a barge: never under 88, the passage stays Open) and falls
    /// back onto its 95 deg rest, one bounce (DoorMotion.Settle, 0.25-0.3 s, not swing-locked). A shut keeps today's clock and its latch
    /// moment (DoorLatched) and arrives with speed (ShutShareOf). The body doors' SLAM and the Relay's break are unchanged.
    /// Animator's pass (2026-12-05; Red in the interaction line's chat: the damping was stiff and mechanical, no smooth
    /// acceleration or deceleration; 30_build.md "Door motion, animator's pass"): an open from rest by a hand, a key or tools
    /// gathers its speed over its push (EasePush, BargePush) and meets its stop when it did; every open's carry brakes
    /// progressively into the stop and floats back off it on a damped spring, landing softly (FrontRoomsDoorSwing); a body's
    /// open still leaves at its planned speed (the leaf must stay ahead of the body). The Relay's push gathers speed over
    /// RelayPush and meets the stop at RelayContact (the passage turns Open sooner than the ease-out did); its OPEN and
    /// settle ease in and out in their 1.0 s (EaseInOut); the key's crack (body doors) and a leaf easing back onto its stop
    /// off a body follow their angle on a damped spring (Approach) instead of starting at full speed. False: today's
    /// ease-out with Open's 2 deg overshoot and the smoothstep shut, exactly.
    /// </summary>
    public static bool NaturalDoorSwing = true;

    // The share of its launch speed an open keeps at the stop: a barge more than a walk's push; the Relay's shove its own.
    static float NaturalKeep(Door door) => door.swingKind == DoorSwingKind.Barge ? FrontRoomsDoorSwing.BargeKeep
        : door.swingKind == DoorSwingKind.Relay ? FrontRoomsDoorSwing.RelayKeep : FrontRoomsDoorSwing.EaseKeep;

    // A shut's speed into the frame (FrontRoomsDoorSwing.ShutShare): a slam's (Use while fast, without body doors) hard, every
    // other shut an EASE's click.
    static float ShutArrival(Door door) => door.swingKind == DoorSwingKind.Slam ? 1f : FrontRoomsDoorSwing.EaseShutArrival;

    // The share of a full swing still open at a shut's phase; without NaturalDoorSwing today's smoothstep.
    static float ShutShareOf(Door door, float phase) => NaturalDoorSwing ? FrontRoomsDoorSwing.ShutShare(phase, ShutArrival(door))
        : phase * phase * (3f - 2f * phase);

    // The phase a shut from this angle starts at (its inverse).
    static float ShutPhaseOf(Door door, float angle)
    {
        var share = Mathf.Clamp01(angle / ModuleUnits.DoorSwingDegrees);
        return NaturalDoorSwing ? FrontRoomsDoorSwing.ShutPhase(share, ShutArrival(door)) : InverseSmoothstep(share);
    }

    // The open met its stop at contactSpeed (deg/s), since seconds ago: the swing is over for gameplay as at the end of
    // today's ease-out (the swing lock lets go; a body's swing completes) and the leaf settles (DoorMotion.Settle).
    void BeginSettle(Door door, float contactSpeed, float since)
    {
        door.swingLocked = false;
        BodySwingCompleted(door, false);
        door.motion = DoorMotion.Settle;
        door.settleSpeed = contactSpeed;
        door.clock = Mathf.Max(0f, since);
        door.settleBySolver = bodyStepping;
        door.settleFrame = Time.frameCount;
    }

    // The locked rattle: two jolts against the bolt at Rattle.Jolt1 and Jolt2, toward the swing side (the only way the stops let the leaf go).
    void Rattle(Door door)
    {
        door.jolts.Clear();
        door.jolts.Add((FrontRoomsShotTimings.Rattle.Jolt1, FrontRoomsShotTimings.Rattle.JoltMetres, FrontRoomsShotTimings.Rattle.JoltDeg, FrontRoomsShotTimings.Rattle.JoltSpring));
        door.jolts.Add((FrontRoomsShotTimings.Rattle.Jolt2, FrontRoomsShotTimings.Rattle.JoltMetres, FrontRoomsShotTimings.Rattle.JoltDeg, FrontRoomsShotTimings.Rattle.JoltSpring));
        if (!movingDoors.Contains(door)) movingDoors.Add(door);
    }

    /// <summary>
    /// Knock a door's leaf, for the picture only: the "Door leaf" child (not
    /// the hinge, so FrontRoomsDoorSound and the door's angle never see it)
    /// shifts <paramref name="metres"/> and turns <paramref name="degrees"/>
    /// on its hinge toward the swing side (A12: away from whoever moved it last), then
    /// springs back over <paramref name="springSeconds"/>. A new jolt replaces
    /// one still playing.
    /// </summary>
    public void JoltLeaf(Door door, float metres, float degrees, float springSeconds)
    {
        if (door == null) return;
        if (doorByEdge.TryGetValue(door.edge, out var current)) door = current;
        if (door.leaf == null) return;
        door.joltClock = 0f;
        door.joltMetres = Mathf.Abs(metres);
        door.joltDegrees = Mathf.Abs(degrees);
        door.joltSpring = Mathf.Max(.01f, springSeconds);
        if (!movingDoors.Contains(door)) movingDoors.Add(door);
    }

    /// <summary>
    /// The Relay's blow <paramref name="index"/> of <paramref name="count"/> on
    /// a door: a leaf jolt growing from DoorBreak.LeafJoltMinMetres to
    /// LeafJoltMaxMetres (turning at the rattle's degrees per metre, so
    /// 0.6–1.2°), springing back in DoorBreak.LeafJoltSpring.
    /// FrontRoomsMapHunter calls it at every DoorBlow; nothing else should.
    /// </summary>
    public void JoltForBlow(Door door, int index, int count)
    {
        var t = count > 1 ? Mathf.Clamp01(index / (float)(count - 1)) : 1f;
        var metres = Mathf.Lerp(FrontRoomsShotTimings.DoorBreak.LeafJoltMinMetres, FrontRoomsShotTimings.DoorBreak.LeafJoltMaxMetres, t);
        JoltLeaf(door, metres, metres * (FrontRoomsShotTimings.Rattle.JoltDeg / FrontRoomsShotTimings.Rattle.JoltMetres), FrontRoomsShotTimings.DoorBreak.LeafJoltSpring);
    }

    // Put the hinge at the door's angle (the transform FrontRoomsDoorSound reads) and the leaf child in its pose.
    static void PoseDoor(Door door)
    {
        door.progress = Mathf.Clamp01(door.angle / ModuleUnits.DoorSwingDegrees);
        if (door.hinge != null) door.hinge.localRotation = door.closed * Quaternion.Euler(0f, -door.angle * door.swing, 0f);
        PoseLeaf(door);
    }

    // The leaf child: at home; once broken, hanging crooked; plus any jolt.
    // M3 (door break, Red 2026-10-30 Q1 = pose (a)): a double-acting leaf hangs on pivots and the blow tears the top one: it leans
    // door.crooked out of its plane about the bottom pivot, its top off the hinge jamb, into the opening (about 110 mm along the
    // wall at the head at the 80 degree rest, for either swing; a torn gap opens at the head on the hinge side), and sags
    // CrookedSagDeg in its plane; the dressed leaf's own pose is the same (FrontRoomsDoorBreakVisual.PoseOffset), so the
    // collider agrees with it. The EXIT door (leafRig, butt hinges) and WebGL's undressed cube leaf keep the turn in the leaf's
    // own plane about the top of its hinge edge.
    static void PoseLeaf(Door door)
    {
        if (door.leaf == null) return;
        var position = door.leafHome;
        var rotation = Quaternion.identity;
        if (door.crooked > 0f)
        {
            // The leaf stands on the floor, so its top is twice its centre's height.
            var pivot = new Vector3(0f, door.leafHome.y * 2f, 0f);
            var tilt = Quaternion.AngleAxis(-door.crooked, Vector3.right);
#if !UNITY_WEBGL
            if (door.leafRig == null)
            {
                var sag = door.crooked * (FrontRoomsShotTimings.DoorBreak.CrookedSagDeg / FrontRoomsShotTimings.DoorBreak.CrookedDeg);
                pivot = new Vector3(0f, .015f, 0f);
                tilt = Quaternion.AngleAxis(-door.swing * door.crooked, Vector3.forward) * Quaternion.AngleAxis(sag, Vector3.right);
            }
#endif
            position = pivot + tilt * (position - pivot);
            rotation = tilt;
        }
        if (door.joltClock >= 0f)
        {
            var k = JoltShape(door.joltClock / door.joltSpring);
            var turn = Quaternion.AngleAxis(-door.swing * door.joltDegrees * k, Vector3.up);
            position = turn * position + Vector3.right * (-door.swing * door.joltMetres * k);
            rotation = turn * rotation;
        }
        door.leaf.transform.localPosition = position;
        door.leaf.transform.localRotation = rotation;
        // The leaf rig: the hinge's frame carried as the leaf child moved from its home (crooked, jolted).
        if (door.leafRig != null)
        {
            door.leafRig.localPosition = position - rotation * door.leafHome;
            door.leafRig.localRotation = rotation;
        }
    }

    // A jolt's size through its spring (0 to 1): out in the first fifth, then eased home.
    internal static float JoltShape(float s)
    {
        if (s <= 0f || s >= 1f) return 0f;
        if (s < .2f) return s / .2f;
        var back = 1f - (s - .2f) / .8f;
        return back * back;
    }

    // The smoothstep's input for an output in 0..1.
    static float InverseSmoothstep(float y) => .5f - Mathf.Sin(Mathf.Asin(1f - 2f * y) / 3f);

    // How far the leaf may go this frame from one angle toward another without entering the player's or the Relay's body, or a caster
    // chair it is being shut on that cannot get out of its way.
    float LimitByBodies(Door door, float from, float to)
    {
        if (Mathf.Abs(to - from) < 1e-5f) return to;
        if (player != null) to = LimitByBody(door, from, to, player.position, PlayerClearance);
        var relay = RelayBody?.Invoke();
        if (relay.HasValue) to = LimitByBody(door, from, to, relay.Value, RelayClearance);
        return LimitByChairs(door, from, to);
    }

    // ---------- A caster chair in a leaf's way (Red 2026-12-20: a leaf shut on a chair in its doorway went through it) ----------
    // Before a leaf moves, every chair in its way gets out of it (FrontRoomsCasterChair.MakeWay): pushed ahead, turned along the leaf,
    // and under a leaf that shuts drawn clear of the latch jamb, so that it goes out through the opening and the leaf shuts.
    // A leaf being shut on one that cannot (somebody, or another chair, behind it) waits on it; held ChairHoldSeconds it rests there as a
    // squeeze leaves a leaf (RestOnChair): ajar for the passage, the Relay and the next press. A push back through the frame waits
    // ChairPushSeconds in all, for the body behind it. Everything else (an opening, a settle, the Relay's swings, a broken leaf, the
    // EXIT door, the last BodyShutLatchDegrees into the frame) never waits and goes on as before.
    /// <summary>Caster chairs get out of a room door's way before its leaf moves, and a leaf being shut waits on one that cannot (Red 2026-12-20).
    /// False: as before (the leaf goes on, through a chair caught on a jamb), for tests and films of the two.</summary>
    public static bool ChairsGiveWay = true;
    const float ChairHoldSeconds = .5f, ChairPushSeconds = .35f;
    // A fast leaf's step at a low frame rate is asked for in parts of this many degrees, so that it never jumps past a chair's middle.
    const float ChairStepDegrees = 8f;
    readonly List<FrontRoomsCasterChair> doorChairs = new List<FrontRoomsCasterChair>(8);
    // This frame's seconds (TickDoors, SolveBodyDoors): what a chair may turn and slide in.
    float leafDt = 1f / 60f;

    float LimitByChairs(Door door, float from, float to)
    {
        if (!ChairsGiveWay || door.hinge == null || Mathf.Abs(to - from) < 1e-4f) return to;
        FrontRoomsCasterChair.Near(HingePoint(door), LeafLength + .5f, doorChairs);
        if (doorChairs.Count == 0) return to;
        var rotation = DoorRotation(door);
        var way = new FrontRoomsCasterChair.Doorway
        {
            hinge = HingePoint(door), along = rotation * Vector3.forward, side = rotation * Vector3.right * -door.swing,
            width = DoorWidth, wallHalf = ModuleUnits.WallHalf + .01f, leafLength = LeafLength, leafHalf = LeafHalfThickness
        };
        var shutting = to < from;
        var shut = BeingShut(door);
        var waits = shutting && from > BodyShutLatchDegrees && !door.broken && !IsExitDoor(door)
            && (shut || door.motion == DoorMotion.Through && door.chairHeld < ChairPushSeconds);
        var parts = Mathf.Max(1, Mathf.CeilToInt(Mathf.Abs(to - from) / ChairStepDegrees));
        var dt = leafDt / parts;
        var at = from;
        for (var i = 1; i <= parts; i++)
        {
            var want = i == parts ? to : from + (to - from) * i / parts;
            var got = want;
            for (var c = 0; c < doorChairs.Count; c++) got = LeafPastChair(doorChairs[c], way, door, at, got, shutting, waits, dt);
            at = got;
            if (Mathf.Abs(got - want) > 1e-4f) break;
        }
        // Only a leaf that waits ever falls short of its step.
        if (Mathf.Abs(at - to) < 1e-4f || Mathf.Abs(at - from) > .05f)
        {
            if (shut) door.chairHeld = 0f;
            return at;
        }
        if (!door.chairKnocked) door.chairKnocked = KnockOnChair(door, way, from);
        // (a squeeze stands wherever its body leaves it: no clock, which the next swing of the leaf would find run out)
        if (door.motion != DoorMotion.Follow) door.chairHeld += leafDt;
        return at;
    }

    // A leaf on its way back to its frame for good, by a hand or by a body (the Relay never shuts one: its settle to Ajar is a Swing).
    static bool BeingShut(Door door) => door.motion == DoorMotion.Shut || door.bodyShut && (door.motion == DoorMotion.Through || door.motion == DoorMotion.Follow);

    // As much of this part of the leaf's step as the chair clears: all of it, else (a leaf that waits) half, a quarter, an eighth, or none.
    float LeafPastChair(FrontRoomsCasterChair chair, in FrontRoomsCasterChair.Doorway way, Door door, float from, float to, bool shutting, bool waits, float dt)
    {
        if (chair.MakeWay(way, to, door.leaf, shutting, false, dt) || !waits) return to;
        for (var k = .5f; k > .1f; k *= .5f)
        {
            var part = from + (to - from) * k;
            if (chair.MakeWay(way, part, door.leaf, shutting, false, dt)) return part;
        }
        chair.MakeWay(way, from, door.leaf, shutting, true, dt);
        return from;
    }

    // The leaf has met a chair it has to wait on: the chair's own knock (FrontRoomsCasterChair.Bumped), at the speed of the leaf there.
    bool KnockOnChair(Door door, in FrontRoomsCasterChair.Doorway way, float angle)
    {
        FrontRoomsCasterChair near = null;
        var best = float.MaxValue;
        var leaf = way.hinge + (way.along * Mathf.Cos(angle * Mathf.Deg2Rad) + way.side * Mathf.Sin(angle * Mathf.Deg2Rad)) * (LeafLength * .7f);
        for (var i = 0; i < doorChairs.Count; i++)
        {
            var d = Flat(doorChairs[i].transform.position - leaf).sqrMagnitude;
            if (d < best) { best = d; near = doorChairs[i]; }
        }
        return near == null || near.Knock(Vector3.Lerp(leaf, near.transform.position, .5f) + Vector3.up * .5f, door.fastSwing ? 2f : 1f);
    }

    // A leaf being shut that a chair has held for ChairHoldSeconds comes to rest on it, as a squeeze leaves one (RestBodyDoor).
    bool RestOnChair(Door door)
    {
        if (door.chairHeld < ChairHoldSeconds || !BeingShut(door) || IsLatched(door)) return false;
        door.motion = DoorMotion.None;
        door.chairRest = door.angle;
        door.swingLocked = false;
        door.chairHeld = 0f;
        BodySwingCompleted(door, false);
        RememberBodyRest(door);
        TouchPassageRevision();
        return true;
    }

    /// <summary>
    /// Where a leaf turning from one angle toward another must stop for a
    /// round body standing at <paramref name="feet"/>: a test in the door's
    /// floor plan, the leaf a segment from the hinge axis. A body behind the
    /// moving leaf, out of its reach, or on the hinge itself does not stop it.
    /// </summary>
    static float LimitByBody(Door door, float from, float to, Vector3 feet, float radius)
    {
        var p = DoorPlan(door, feet);
        var r = p.magnitude;
        var touch = radius + LeafHalfThickness;
        if (r >= LeafLength + touch || r <= touch) return to;
        var bearing = Mathf.Atan2(p.y, p.x) * Mathf.Rad2Deg;
        // Half the angle over which the leaf touches the body: along its face, or (beyond its length) at its edge.
        var half = r <= LeafLength
            ? Mathf.Asin(touch / r) * Mathf.Rad2Deg
            : Mathf.Acos(Mathf.Clamp((LeafLength * LeafLength + r * r - touch * touch) / (2f * LeafLength * r), -1f, 1f)) * Mathf.Rad2Deg;
        if (to > from)
        {
            if (from < bearing - half) return Mathf.Min(to, bearing - half);
            return from <= bearing + half && bearing >= from ? from : to;
        }
        if (from > bearing + half) return Mathf.Max(to, bearing + half);
        return from >= bearing - half && bearing <= from ? from : to;
    }

    /// <summary>Tools and tests: the nearest built, unbroken window to a point, outside the start area (null when none).</summary>
    public Window NearestIntactWindowForTools(Vector3 near)
    {
        Window best = null;
        var bestDistance = float.MaxValue;
        foreach (var window in windowByCollider.Values)
        {
            if (window.pane == null || !IsBuilt(window.a) || !IsBuilt(window.b) || IsReserved(window.a) || IsReserved(window.b)) continue;
            var d = (window.position - near).sqrMagnitude;
            if (d < bestDistance) { bestDistance = d; best = window; }
        }
        return best;
    }

    /// <summary>A struck window's break record (stage, seed, impact, rotation, side); false for a window never struck (use GlassBreakRecordOf for its fresh record).</summary>
    public bool TryGetGlassBreak(long edge, out GlassBreakRecord record) => glassBreaks.TryGetValue(edge, out record);

    /// <summary>A window's break record: the stored one once struck, otherwise the fresh one WindowBuilt gave (its seed and rotation, stage 0 or 3).</summary>
    public GlassBreakRecord GlassBreakRecordOf(Window window) => GlassBreakOf(window);

    GlassBreakRecord GlassBreakOf(Window window)
    {
        if (glassBreaks.TryGetValue(window.edge, out var record)) return record;
        var seed = (int)MapHash.Hash(Cache.Generator.Seed, window.a.x * 7919 + window.b.x, window.a.y * 7919 + window.b.y, 307);
        return new GlassBreakRecord
        {
            stage = brokenWindows.Contains(window.edge) ? 3 : 0, seed = seed, impact = new Vector2(0f, (GlassExposedBottom + GlassExposedTop) * .5f),
            impactUV = new Vector2(.5f, .5f), rotation = MapHash.Unit((uint)seed) * 360f, side = 1,
        };
    }

    // The least a struck pane keeps: the stage reached (cracks do not heal). The kept progress (record.hold) is at least this.
    static float StageFloor(int stage) => stage >= 2 ? FrontRoomsShotTimings.GlassBreak.Crack2 : stage >= 1 ? FrontRoomsShotTimings.GlassBreak.Crack1 : 0f;

    // Keep a struck pane's progress with its record (Red 2026-10-22): on a release or a pause, and when the window is torn
    // down, never per Hold tick. The record exists from BeginGlassHold on; an unchanged hold writes nothing.
    void KeepHold(Window window)
    {
        if (window.hold <= 0f || !glassBreaks.TryGetValue(window.edge, out var record) || record.hold == window.hold) return;
        record.hold = window.hold;
        glassBreaks[window.edge] = record;
    }

    /// <summary>
    /// E went down on a pane: the hold begins. The impact is
    /// <paramref name="hitPoint"/> (the base-eye hit), kept 0.2 m inside the
    /// exposed glass, at the first strike; once the pane has been struck
    /// (any kept progress) that point stays. <paramref name="strike"/> is the base-eye
    /// forward (the pieces' impulse at the shatter). Raises GlassHoldStarted.
    /// Returns the window, or null when the collider is not a pane.
    /// </summary>
    public Window BeginGlassHold(Collider c, Vector3 hitPoint, Vector3 strike)
    {
        if (c == null || !windowByCollider.TryGetValue(c, out var window)) return null;
        var record = GlassBreakOf(window);
        if (record.stage == 0 && record.hold <= 0f)
        {
            var local = window.root.InverseTransformPoint(hitPoint);
            var m = FrontRoomsShotTimings.GlassBreak.ImpactMinFromFrame;
            var x = Mathf.Clamp(local.x, -GlassExposedHalfWidth + m, GlassExposedHalfWidth - m);
            var y = Mathf.Clamp(local.y, GlassExposedBottom + m, GlassExposedTop - m);
            record.impact = new Vector2(x, y);
            record.impactUV = new Vector2((x + GlassExposedHalfWidth) / (2f * GlassExposedHalfWidth), (y - GlassExposedBottom) / (GlassExposedTop - GlassExposedBottom));
        }
        // The side of this strike (a pane cracked from one side can be finished from the other): it says where the glass goes.
        var from = player != null ? player.position : hitPoint - strike;
        record.side = window.root.InverseTransformPoint(from).z <= 0f ? 1 : -1;
        glassBreaks[window.edge] = record;
        window.started = true;
        window.strike = strike.sqrMagnitude > 1e-6f ? strike.normalized : window.root.forward * record.side;
        GlassHoldStarted?.Invoke(window, ImpactWorld(window, record), record.seed);
        return window;
    }

    Vector3 ImpactWorld(Window window, GlassBreakRecord record) => window.root.TransformPoint(new Vector3(record.impact.x, record.impact.y, 0f));

    /// <summary>The impact of a window's break, in world space (the base-eye hit at the first strike; the cracks' centre once cracked).</summary>
    public Vector3 GlassImpact(Window window) => ImpactWorld(window, GlassBreakOf(window));

    /// <summary>Hold progress on a window from the base-eye hit; returns true the frame the glass breaks. Begins the hold if E-down did not.</summary>
    public bool Hold(Collider c, Vector3 hitPoint, float dt, out float progress)
    {
        progress = 0f;
        if (c == null || !windowByCollider.TryGetValue(c, out var window)) return false;
        if (!window.started)
        {
            var strike = player != null ? hitPoint - player.position : window.root.forward;
            strike.y = 0f;
            BeginGlassHold(c, hitPoint, strike);
        }
        return Hold(c, dt, out progress);
    }

    /// <summary>Hold progress on a window; returns true the frame the glass breaks.</summary>
    public bool Hold(Collider c, float dt, out float progress)
    {
        progress = 0f;
        if (c == null || !windowByCollider.TryGetValue(c, out var window)) return false;
        if (!window.started)
        {
            var strike = window.pane.transform.position - (player != null ? player.position : window.position - window.root.forward);
            strike.y = 0f;
            BeginGlassHold(c, window.pane.transform.position, strike);
        }
        window.hold += dt;
        window.pushing = true;
        progress = Mathf.Clamp01(window.hold / FrontRoomsShotTimings.GlassBreak.HoldSeconds);
        GlassHold?.Invoke(window.position, progress);
        WindowHeld?.Invoke(window, progress);
        var record = GlassBreakOf(window);
        var stage = FrontRoomsShotTimings.GlassBreak.StageAt(progress);
        // Each crack once: a hold that jumps both beats in one frame still cracks twice, in order.
        while (window.stage < Mathf.Min(stage, 2))
        {
            window.stage++;
            record.stage = window.stage;
            glassBreaks[window.edge] = record;
            GlassCracked?.Invoke(window, window.stage);
        }
        if (stage < 3) return false;
        window.stage = record.stage = 3;
        glassBreaks[window.edge] = record;
        window.started = window.pushing = false;
        brokenWindows.Add(window.edge);
        windowByCollider.Remove(c);
        DropLatch(window);
        TouchPassageRevision();
        // Only the collider object goes: the root (and the glass hung on it) stays.
        Kill(window.pane);
        window.pane = null;
        // C13 (V7a): a foiled pane trips its device first (the game makes one call for both).
        if (window.foiled) TripFoil(window);
        GlassBroken?.Invoke(window.position);
        WindowShattered?.Invoke(window, ImpactWorld(window, record), window.strike * FrontRoomsShotTimings.GlassBreak.ShatterImpulse);
        return true;
    }

    /// <summary>E let go (or the aim left the pane) before the break: the progress is kept (Red 2026-10-22), the next hold resumes from it.</summary>
    public void ReleaseHold(Collider c)
    {
        if (c != null && latchByCollider.TryGetValue(c, out var latched)) { StopPry(latched); return; }
        if (c == null || !windowByCollider.TryGetValue(c, out var window)) return;
        if (window.hold > 0f && window.pushing) GlassHoldReleased?.Invoke(window.position);
        KeepHold(window);
        window.pushing = false;
        window.started = false;
    }

    /// <summary>
    /// Tap mode between taps: the push stops but the progress stays. Raises
    /// GlassHoldReleased once (the stress stops); the next Hold resumes from
    /// the kept progress.
    /// </summary>
    public void PauseHold(Collider c)
    {
        if (c != null && latchByCollider.TryGetValue(c, out var latched)) { StopPry(latched); return; }
        if (c == null || !windowByCollider.TryGetValue(c, out var window)) return;
        if (window.pushing && window.hold > 0f) GlassHoldReleased?.Invoke(window.position);
        KeepHold(window);
        window.pushing = false;
    }

    // ---------- C12, the quiet sash pry (RELAY 10; profile flag sashPry, off until the latch look lands) ----------

#if UNITY_EDITOR
    /// <summary>
    /// Tools (-autopilotSash, FrontRoomsMainScenePlaytest; editor only, never in a player): true turns the sash pry on for the
    /// maps made from now on whatever the profile says (TakeProfile), so the autopilot's X11 route meets latches. False: the
    /// profile decides.
    /// </summary>
    public static bool SashPryForTools;
#endif

    /// <summary>E on a latch to open the sash, in seconds of hold; a tap banks a third of it (the game's tap mode).</summary>
    public const float SashPryHoldSeconds = 4f;

    // PROPOSED, narrative and graphic design sign them after landing (rule 23). Through the same route as the other prompts.
    public const string SashPryPrompt = "HOLD E  ·  PRY SASH", SashPryTapPrompt = "TAP E  ·  PRY SASH";
    // C13 (V7a): a foiled window's latch (RELAY 10's words), PROPOSED like the two above.
    public const string SashPryAlarmedPrompt = "HOLD E  \u00b7  PRY SASH  \u00b7  ALARMED", SashPryAlarmedTapPrompt = "TAP E  \u00b7  PRY SASH  \u00b7  ALARMED";

    // The latch's aim box in the window root's frame (metres: across, up, through the wall), centred on the meeting rail. It
    // stands proud of the pane on both faces, so the rail is the latch's from either room and the rest of the pane stays the
    // pane's. Solid, because the aim ray skips triggers. No renderer: the model is the visual chat's.
    static readonly Vector3 SashLatchBox = new Vector3(.36f, .14f, .1f);
    // A hold summed frame by frame falls just short: 240 frames of 1/60 s are not quite 4 s.
    const float SashHoldSlack = 1e-4f;

    void AddSashLatch(Window window, float railHeight)
    {
        var latch = new GameObject("Window latch " + window.a + "-" + window.b).AddComponent<BoxCollider>();
        latch.transform.SetParent(window.root, false);
        latch.transform.localPosition = Vector3.up * railHeight;
        latch.size = SashLatchBox;
        window.latch = latch;
        // A latch part way resumes from the progress it reached.
        window.sashHold = sashHolds.TryGetValue(window.edge, out var kept) ? kept : 0f;
        latchByCollider[latch] = window;
    }

    // The latch goes with the pane it fastened (a shatter, or the sash giving), and its progress with it.
    void DropLatch(Window window)
    {
        if (window.latch == null) return;
        latchByCollider.Remove(window.latch);
        Kill(window.latch.gameObject);
        window.latch = null;
        window.sashHold = 0f;
        sashHolds.Remove(window.edge);
    }

    // As KeepHold: on a release, a pause and when the window is torn down, never per Pry tick.
    void KeepSash(Window window)
    {
        if (window.latch != null && window.sashHold > 0f) sashHolds[window.edge] = window.sashHold;
    }

    void StopPry(Window window)
    {
        if (!window.prying) return;
        window.prying = false;
        KeepSash(window);
        SashPryReleased?.Invoke(window);
    }

    /// <summary>Hold progress on a sash latch; returns true the frame the sash gives. The pane's progress, stages and events are never touched.</summary>
    public bool Pry(Collider c, float dt, out float progress)
    {
        progress = 0f;
        if (c == null || !latchByCollider.TryGetValue(c, out var window)) return false;
        window.sashHold += dt;
        window.prying = true;
        progress = Mathf.Clamp01(window.sashHold / SashPryHoldSeconds);
        SashPryProgress?.Invoke(window, progress);
        if (window.sashHold + SashHoldSlack < SashPryHoldSeconds) return false;
        window.prying = false;
        priedWindows.Add(window.edge);
        DropLatch(window);
        // Open for good: only the collider objects go, the root (and what hangs on it) stays, as at a shatter.
        if (window.pane != null)
        {
            windowByCollider.Remove(window.pane.GetComponent<Collider>());
            Kill(window.pane);
            window.pane = null;
        }
        TouchPassageRevision();
        // C13 (V7a): a foiled window's reed contact trips its device as the sash gives, before SashPried.
        if (window.foiled) TripFoil(window);
        SashPried?.Invoke(window);
        return true;
    }

    // Shut and needing a key the player does not hold where they stand: doors need keys, no key has opened
    // this door yet, and KeyFor finds none (with no player there is nobody holding one).
    bool LockedHere(Door door) => NeedsKey(door) && (player == null || !KeyFor(door, player.position).HasValue);

    /// <summary>Tools and tests in edit mode, where Update does not run: move doors that are opening or breaking (DoorsPaused holds them too).</summary>
    public void TickDoorsForTools(float dt) => TickDoors(dt);

    void TickDoors(float dt)
    {
        // Paused: every leaf, jolt and key-turn hold waits with the game.
        if (DoorsPaused) return;
        leafDt = dt;
        doorClock += dt;
        doorTicks++;
        TickKeyTurnWatchdog(dt);
        for (var i = movingDoors.Count - 1; i >= 0; i--)
        {
            if (i >= movingDoors.Count) continue;
            var door = movingDoors[i];
            if (door.hinge == null) { movingDoors.RemoveAt(i); continue; }
            var swinging = TickSwing(door, dt);
            var jolting = TickJolt(door, dt);
            if (!swinging && !jolting) movingDoors.Remove(door);
        }
    }

    // An orphaned key turn can never disable a door: a hold its owner stopped refreshing (it never
    // ticked, or lost the door) is resolved, as a cancel before the commit and a release (shut) after it.
    void TickKeyTurnWatchdog(float dt)
    {
        if (keyTurns.Count == 0) return;
        keyTurnScratch.Clear();
        foreach (var pair in keyTurns)
        {
            pair.Value.sinceRefresh += dt;
            if (pair.Value.sinceRefresh > FrontRoomsShotTimings.Unlock.Duration + FrontRoomsShotTimings.Unlock.KeyTurnWatchdogGrace) keyTurnScratch.Add(pair.Key);
        }
        foreach (var edge in keyTurnScratch)
        {
            var committed = keyTurns[edge].committed;
            keyTurns.Remove(edge);
            Debug.LogWarning("[FrontRoomsMap] A key turn on door " + edge + " was not refreshed by its owner for "
                + (FrontRoomsShotTimings.Unlock.Duration + FrontRoomsShotTimings.Unlock.KeyTurnWatchdogGrace).ToString("0.00") + " s: "
                + (committed ? "released, the door unlocked and shut." : "cancelled, the door still locked."));
        }
    }

    // One frame of a door's swing. False once the leaf has come to rest.
    bool TickSwing(Door door, float dt)
    {
        // A body's own swing is stepped by SolveBodyDoors, once a frame and before the body moves, in either Update order.
        if (BodySteppedSwing(door)) return true;
        var wasPassable = door.angle >= DoorPassableDegrees;
        float target;
        var done = false;
        switch (door.motion)
        {
            case DoorMotion.Lever:
                door.wait -= dt;
                if (door.wait > 0f) return true;
                // The latch is free: the leaf starts, carrying the part of the frame past the lever.
                BeginOpenSwing(door, -door.wait);
                door.wait = 0f;
                return TickSwing(door, 0f);
            case DoorMotion.Swing:
            {
                door.clock += dt;
                if (door.bump && NaturalDoorSwing)
                {
                    // Natural swing: the push (from rest for a hand, a key or the Relay; none for a body), a carry braking
                    // progressively into the stop keeping NaturalKeep of the launch, the contact, the floats (NaturalOpenOf).
                    var open = NaturalOpenOf(door);
                    var contact = FrontRoomsDoorSwing.ContactTime(open, out var contactSpeed);
                    if (door.clock < contact)
                    {
                        target = FrontRoomsDoorSwing.OpenAngle(open, door.clock, out _);
                        break;
                    }
                    BeginSettle(door, contactSpeed, door.clock - contact);
                    target = door.to - FrontRoomsDoorSwing.Bounce(door.settleSpeed, door.clock, FrontRoomsDoorSwing.MapStop, out done);
                    break;
                }
                if (NaturalDoorSwing && door.swingKind == DoorSwingKind.Relay)
                {
                    // Animator's pass: the Relay's OPEN and its settle back to Ajar (and a broken leaf's return) ease in and out
                    // in exactly their clock (the hunter's act ends at RelayOpenSeconds with the leaf at Ajar): from rest, to rest.
                    var eased = Mathf.Clamp01(door.clock / door.seconds);
                    target = door.from + (door.to - door.from) * FrontRoomsDoorSwing.EaseInOut(eased);
                    done = eased >= 1f;
                    break;
                }
                if (NaturalDoorSwing)
                {
                    // Animator's pass: a move with no stop to meet (the key's crack, a leaf easing back onto its stop off a
                    // body) follows its angle on a damped spring: from rest, a hair past, home; never a full-speed start.
                    var settle = door.approachSet ? door.approach : FrontRoomsDoorSwing.SettleOver(door.seconds);
                    target = FrontRoomsDoorSwing.Approach(door.from, door.to, door.clock, settle, out done);
                    break;
                }
                var u = Mathf.Clamp01(door.clock / door.seconds);
                // Ease-out: a door starts fast and slows (Open), then the overshoot at the stop.
                target = door.from + (door.to - door.from) * (1f - (1f - u) * (1f - u));
                var bump = door.clock - (door.seconds - OvershootLead);
                if (door.bump && bump > 0f && bump < OvershootLength)
                    target += FrontRoomsShotTimings.Open.OvershootDeg * Mathf.Sin(Mathf.PI * bump / OvershootLength);
                done = door.clock >= door.seconds + (door.bump ? OvershootLength - OvershootLead : 0f);
                break;
            }
            case DoorMotion.Shut:
                // Smoothstep back to 0: it reaches the frame still moving, and stops there, latched (V5: a slam over FastSwing's seconds).
                if (BodyDoors && door.swingKind == DoorSwingKind.Slam)
                {
                    door.clock += dt;
                    var slam = Mathf.Clamp01(door.clock / FrontRoomsShotTimings.FastSwing.SwingSeconds);
                    target = door.from * (1f - slam * slam);
                    done = slam >= 1f;
                }
                else
                {
                    door.shutPhase = Mathf.Max(0f, door.shutPhase - dt / SwingSecondsOf(door));
                    // Natural swing: today's clock, into the frame with speed (ShutShareOf; the smoothstep without it).
                    target = ModuleUnits.DoorSwingDegrees * ShutShareOf(door, door.shutPhase);
                    done = door.shutPhase <= 0f;
                }
                break;
            case DoorMotion.Throw:
            {
                // Broken: flung past the stop at full speed.
                door.clock += dt;
                var throwSeconds = FrontRoomsShotTimings.DoorBreak.ThrowSeconds;
                // M4: a dressed leaf stops on the casing (the rig is the visual's dressing; no rig, no casing).
                var throwTo = door.rig != null ? DoorBreakStopDegreesDA : DoorBreakThrowDegrees;
                target = Mathf.Lerp(door.from, throwTo, door.clock / throwSeconds);
                if (door.clock >= throwSeconds)
                {
                    // Off the stop: it bounces back to rest, tearing crooked on its hinges.
                    door.motion = DoorMotion.Bounce;
                    door.from = throwTo;
                    door.clock -= throwSeconds;
                }
                break;
            }
            case DoorMotion.Bounce:
            {
                door.clock += dt;
                var u = Mathf.Clamp01(door.clock / DoorBreakBounceSeconds);
                target = door.from + (FrontRoomsShotTimings.DoorBreak.BounceRestDeg - door.from) * (1f - (1f - u) * (1f - u));
                door.crooked = FrontRoomsShotTimings.DoorBreak.CrookedDeg * u;
                done = u >= 1f;
                break;
            }
            case DoorMotion.Through:
                // Pushed from ahead of it (A12): back to the frame at the open's starting speed; at the frame it turns over (below).
                door.clock += dt;
                target = Mathf.Max(0f, door.from - ThroughSpeedOf(door) * door.clock);
                done = target <= 0f;
                break;
            case DoorMotion.Settle:
                // Natural swing: the bounces off the stop, then the rest on it. Begun by the body's solver this frame: already
                // stepped there (the contact's frame), so TickDoors leaves it this once.
                if (door.settleBySolver && !bodyStepping && door.settleFrame == Time.frameCount) { door.settleBySolver = false; return true; }
                door.settleBySolver = false;
                door.clock += dt;
                target = door.to - FrontRoomsDoorSwing.Bounce(door.settleSpeed, door.clock, FrontRoomsDoorSwing.MapStop, out done);
                break;
            default:
                return false;
        }

        // A body in the way stops the leaf on it; never more than DoorMaxStepDegrees a frame.
        target = BodyFloorTarget(door, target);
        var allowed = LimitByBodies(door, door.angle, target);
        var blocked = Mathf.Abs(allowed - target) > 1e-3f;
        if (blocked) BodySwingBlocked(door, target, allowed, dt);
        else { bodyHeldSeconds.Remove(door.edge); bodyHeldReported.Remove(door.edge); }
        door.angle = Mathf.Clamp(allowed, door.angle - DoorMaxStepDegrees, door.angle + DoorMaxStepDegrees);
        if (wasPassable != (door.angle >= DoorPassableDegrees)) TouchPassageRevision();
        PoseDoor(door);
        if (blocked)
        {
            if (RestOnChair(door)) return false;
            // V5: a leaf resting on a body is free of the swing lock (the player may turn it back).
            door.swingLocked = false;
            // Resting on the body: the swing starts again from here once it moves away.
            if (door.motion == DoorMotion.Shut)
            {
                door.shutPhase = ShutPhaseOf(door, door.angle);
                if (BodyDoors && door.swingKind == DoorSwingKind.Slam) { door.from = door.angle; door.clock = 0f; }
            }
            else if (door.motion == DoorMotion.Swing)
            {
                // Animator's pass: at rest on the body, it starts again from rest with its own push and Settle.
                var push = door.pushSeconds;
                var settle = door.approach;
                var hadSettle = door.approachSet;
                StartSwing(door, door.to, door.bump);
                door.pushSeconds = push;
                door.approach = settle;
                door.approachSet = hadSettle;
            }
            else if (door.motion == DoorMotion.Through) { door.from = door.angle; door.clock = 0f; }
            // Natural swing: a bounce that comes back onto a body rests on it, then eases quietly back onto its stop.
            else if (door.motion == DoorMotion.Settle) { StartSwing(door, door.to, false); door.settleReturn = true; }
            else
            {
                StartSwing(door, FrontRoomsShotTimings.DoorBreak.BounceRestDeg, false);
                door.crooked = FrontRoomsShotTimings.DoorBreak.CrookedDeg;
            }
            return true;
        }
        if (!done || Mathf.Abs(door.angle - target) > 1e-3f) return true;
        // A body's push back to the frame (bodyShut, push-shut 11-04, FrontRoomsMapWorld.BodyDoors.cs) latches there instead.
        if (door.motion == DoorMotion.Through && !door.bodyShut)
        {
            // At the frame (A12): the far side becomes its side, and the open's ease-out carries it on, never latching.
            // A body's swing keeps the rest of this frame's time, so it crosses the frame at one speed (no dip at 0 deg).
            var over = door.bodySeconds > 0f ? Mathf.Max(0f, door.clock - door.from / ThroughSpeedOf(door)) : 0f;
            door.swing = -door.swing;
            PoseDoor(door);
            StartSwing(door, ModuleUnits.DoorSwingDegrees, true);
            return over > 0f ? TickSwing(door, over) : true;
        }
        var latched = door.motion == DoorMotion.Shut || door.motion == DoorMotion.Through;
        door.motion = DoorMotion.None;
        // V5: the swing has finished: the swing lock lets go (swingKind stays, so DoorLatched reads a slam's end as Slam).
        door.swingLocked = false;
        BodySwingCompleted(door, latched);
        if (latched) DoorLatched?.Invoke(door, door.position);
        // C22 (D7): the EXIT door the map was asked to seal locks for good as it latches.
        if (latched && exitSeal == ExitSeal.Shutting && IsExitDoor(door)) LockExit(door);
        return false;
    }

    // One frame of a door's leaf jolts. False once none is playing or waiting.
    bool TickJolt(Door door, float dt)
    {
        if (door.joltClock < 0f && door.jolts.Count == 0) return false;
        if (door.joltClock >= 0f && (door.joltClock += dt) >= door.joltSpring) door.joltClock = -1f;
        for (var i = 0; i < door.jolts.Count; i++)
        {
            var (at, metres, degrees, spring) = door.jolts[i];
            at -= dt;
            if (at > 0f) { door.jolts[i] = (at, metres, degrees, spring); continue; }
            door.jolts.RemoveAt(i--);
            door.joltClock = -at;
            door.joltMetres = metres;
            door.joltDegrees = degrees;
            door.joltSpring = Mathf.Max(.01f, spring);
        }
        PoseLeaf(door);
        return door.joltClock >= 0f || door.jolts.Count > 0;
    }

    /// <summary>
    /// The zone key of a chunk: at its module key spot (lying still, turned as
    /// the marker says), or spinning 1.05 m above its cell's centre. Its object is
    /// NewKey's, the one place a key is made, so the key model and its host plug in
    /// there. No collider, except the look+E trigger while KeyPickupNeedsE is on.
    /// </summary>
    void SpawnKey(BuiltChunk chunk, MapChunk data, bool atSpot)
    {
        var cs = MapGrid.CellSize;
        // D1.6 (contract M3): at a module key spot with a host (SpawnKeyHost), the dressed key hangs from the host's hook.
        var hung = atSpot && keyHostHook.HasValue;
        var key = NewKey(chunk, data.ownZone.id, "Key · zone " + data.ownZone.id, out var dressed, hung);
        if (dressed && hung)
            key.transform.SetPositionAndRotation(keyHostHook.Value.position, keyHostHook.Value.rotation);
        else if (atSpot)
        {
            // Resting on what is under it (the floor, or the top of the prop the marker sits on). D1.6: a dressed key's root
            // is the surface point itself (the cube's centre sits 6 cm up).
            key.transform.localPosition = new Vector3(data.keyX, data.keyY + (dressed ? 0f : .06f), data.keyZ);
            key.transform.localRotation = Quaternion.Euler(0f, data.keyYaw, 0f);
        }
        else
        {
            var origin = new Vector3(data.coord.x * MapGrid.ChunkSize, 0f, data.coord.y * MapGrid.ChunkSize);
            // D1.6: a dressed key lies on the floor of its site cell and never spins.
            key.transform.localPosition = new Vector3((data.keySiteCell.x + .5f) * cs, dressed ? 0f : 1.05f, (data.keySiteCell.y + .5f) * cs) - origin;
        }
        chunk.keys.Add((key, data.ownZone.id, !atSpot && !dressed));
    }

    /// <summary>
    /// A key's object under a chunk (zone keys and the floor key alike): the glowing cube (0.32 x 0.12 x 0.12 m), with
    /// its box as the look+E trigger (registered for <paramref name="zone"/>) while KeyPickupNeedsE is on, else no
    /// collider. The caller places it and lists it in chunk.keys.
    /// </summary>
    GameObject NewKey(BuiltChunk chunk, GridCoord zone, string name, out bool dressed, bool hung = false)
    {
        // D1.6 (contract M3): the visual kit's key when it is there (NewDressedKey; dressed = true), else the cube below.
        var kit = NewDressedKey(chunk, zone, name, hung);
        dressed = kit != null;
        if (dressed) return kit;
        var key = GameObject.CreatePrimitive(PrimitiveType.Cube);
        key.name = name;
        var keyCollider = key.GetComponent<Collider>();
        if (KeyPickupNeedsE)
        {
            // Look+E: the cube's own box (the key's envelope) as a trigger, for KeyOnRay only.
            keyCollider.isTrigger = true;
            keyByCollider[keyCollider] = zone;
        }
        else
        {
            // Out of the physics scene at once: a deferred Destroy would leave it for this frame's queries.
            keyCollider.enabled = false;
            Kill(keyCollider);
        }
        key.transform.SetParent(chunk.root.transform, false);
        key.transform.localScale = new Vector3(.32f, .12f, .12f);
        key.GetComponent<Renderer>().sharedMaterial = keyGlow;
        return key;
    }

    /// <summary>
    /// M3: the floor key ("Key · floor"), lying still at the station's KeySpot (<paramref name="at"/> 6 cm up, turned as
    /// the marker says), in the chunk that holds the KeySpot's cell. Taken like every key (KeyOnRay, Use, the touch key
    /// tap, TakeKeyByE): held as FloorKeyZone. D1.6's key model replaces the cube through NewKey.
    /// </summary>
    void SpawnFloorKey(BuiltChunk chunk, Vector3 at, Quaternion turn)
    {
        // D1.6 (contract M3): the station's KeySpot is the key's place on its hook (station-look-v1 C-2, plan P06), so a dressed
        // floor key hangs there: its root is the hook point in the KeySpot's frame (+Z = the room). The cube's centre sits 6 cm up.
        var key = NewKey(chunk, FloorKeyZone, FloorKeyName, out var dressed, true);
        key.transform.SetPositionAndRotation(dressed ? at : at + Vector3.up * .06f, turn);
        chunk.keys.Add((key, FloorKeyZone, false));
    }

    /// <summary>The floor key's object name (M3), for tools and tests.</summary>
    public const string FloorKeyName = "Key · floor";

    // D1.6 (contract M3): the dressed key, for zone keys and the floor key alike (NewKey). An unscaled empty named as the cube
    // would be ("Key · zone {id}", "Key · floor") holds ring, key and tag (FrontRoomsKeyAssembly; identity
    // FrontRoomsKeyIdentity.Stub(zone), the key HUD's StubIdentity hash, FloorKeyZone included). It lies flat with its root
    // on the surface point, or hangs from a key host's hook (hung). No key spins and nothing glows. The look+E trigger is on
    // the root itself (KeyOnRay, TakeKeyByE and CollectKeys read the GameObject's own collider). Null: no kit (or edit
    // mode), the cube.
    GameObject NewDressedKey(BuiltChunk chunk, GridCoord zone, string name, bool hung)
    {
        if (!FrontRoomsInteractableKit.KeyDressWanted) return null;
        var root = new GameObject(name).transform;
        root.SetParent(chunk.root.transform, false);
        FrontRoomsKeyAssembly assembly = null;
        try
        {
            assembly = FrontRoomsInteractableKit.DressKey(root, FrontRoomsKeyIdentity.Stub(zone),
                hung ? FrontRoomsInteractableKit.KeyPlacement.HostHung : FrontRoomsInteractableKit.KeyPlacement.Floor, KeyPickupNeedsE);
        }
        catch (Exception e) { Debug.LogException(e); }
        if (assembly == null)
        {
            Kill(root.gameObject);
            return null;
        }
        if (assembly.Trigger != null) keyByCollider[assembly.Trigger] = zone;
        return root.gameObject;
    }

    // D1.6 (contract M3): a module key spot's host (the key rack, a cabinet, a hook) is part of the room, so it is built on
    // every build of the chunk, the key held or not (BuildChunk calls this before the key); SpawnKey hangs a dressed key
    // from its hook. keyHostHook: that hook's world pose for the chunk being built, or null (no host, no kit, edit mode).
    Pose? keyHostHook;

    void SpawnKeyHost(BuiltChunk chunk, MapChunk data)
    {
        keyHostHook = null;
        if (!data.hasKey || !data.keySpot || string.IsNullOrEmpty(data.keyHost) || KeyRoomInStartArea(data) || IsReserved(data.keyCell)) return;
        try
        {
            if (FrontRoomsInteractableKit.DressKeyHost(chunk.root.transform, data.keyHost, new Vector3(data.keyX, 0f, data.keyZ), data.keyYaw, out var hook) != null)
                keyHostHook = hook;
        }
        catch (Exception e) { Debug.LogException(e); }
    }

    /// <summary>True when the room the key spot came from (the topmost room on the key's site cell) overlaps the start area, or holds X.</summary>
    bool KeyRoomInStartArea(MapChunk data)
    {
        if (!hasStartArea && !hasExitArea) return false;
        var o = data.Origin;
        int si = data.keySiteCell.x - o.x, sj = data.keySiteCell.y - o.y;
        for (var r = data.rooms.Length - 1; r >= 0; r--)
            if (data.rooms[r].Contains(si, sj)) return RoomInReserved(data, data.rooms[r]);
        return false;
    }

    /// <summary>The Relay entries of the chunk's intact module rooms (outside the start area and X), on the floor, in world space.</summary>
    void RegisterRelayEntries(BuiltChunk chunk, MapChunk data)
    {
        var cs = MapGrid.CellSize;
        for (var r = 0; r < data.rooms.Length; r++)
        {
            var module = data.ModuleOf(r);
            if (module == null || module.markers == null || !data.RoomIntact(r) || RoomInReserved(data, data.rooms[r])) continue;
            var room = data.rooms[r];
            foreach (var mk in module.markers)
            {
                if (mk.kind != ModuleMarkerKind.RelayEntry) continue;
                var local = new Vector3(room.x * cs + mk.x, 0f, room.y * cs + mk.z);
                chunk.relayEntries.Add((chunk.root.transform.TransformPoint(local), string.IsNullOrEmpty(mk.tag) ? null : mk.tag));
            }
        }
    }

    /// <summary>
    /// A lamp's temperament at a cell, as BuildFixture decides it: a mode set
    /// at run time (SetLampMode), else the module's lamp where a module sets
    /// one, else the Auto roll at the odds of the tier its chunk was generated
    /// at. Pure: valid for cells not built, and it never generates a chunk; for
    /// one the cache does not hold it predicts with Auto lamps at the tier the
    /// chunk will take (Cache.TierOf: its first generation's, kept through a
    /// revisit shift, else the current GenerationTier). Off where there is no
    /// lamp: a module's Off (no fixture, so SetLampMode cannot reach it), the
    /// start area, or X. A square-lamp cell's own Dead (Q2, A111 ruling 2) reads
    /// Dim, as BuildFixture builds it; a mode set at run time reads as set.
    /// </summary>
    public ModuleLamp LampModeOf(GridCoord cell) => LampModeOf(cell, true);

    ModuleLamp LampModeOf(GridCoord cell, bool withSet)
    {
        if (Cache == null || IsReserved(cell)) return ModuleLamp.Off;
        var lamp = ModuleLamp.Auto;
        var tier = Cache.TierOf(MapGrid.ChunkOf(cell));
        if (Cache.TryGetGenerated(MapGrid.ChunkOf(cell), out var data))
        {
            var o = data.Origin;
            lamp = data.lamp[MapGrid.LocalIndex(cell.x - o.x, cell.y - o.y)];
            tier = data.tier;
        }
        if (lamp == ModuleLamp.Off) return ModuleLamp.Off;
        if (withSet && lampModes.TryGetValue(cell, out var set)) return set;
        if (lamp != ModuleLamp.Auto) return SquareDim(cell, data, lamp);
        var rng = MapHash.Hash(Cache.Generator.Seed, cell.x, cell.y, 211) | 1u;
        // Modes 0..4 (steady, stutter, failing, dead, dim) are ModuleLamp.Steady..Dim.
        var rolled = (tierRules ?? DefaultTierRules).At(tier).LampMode(Rand(ref rng));
        if (FrontRoomsTransitionLightLead.On && FrontRoomsTransitionLightLead.Borders)
            rolled = FrontRoomsTransitionLightLead.BorderMode(rolled, Cache.ZoneOf(cell).theme, BorderThemes(cell, borderKinds), borderKinds);
        return SquareDim(cell, data, (ModuleLamp)(rolled + 1));
    }

    // Q2: the cell hangs two L11. Built: what was built. Not built: the lamp BuildFixture will ask for (LampFor at the zone's
    // ceiling), back-of-house read from the generated chunk (an ungenerated one predicts none, as LampModeOf predicts Auto lamps
    // there). The zone comes from the generator, which records nothing (Cache.ZoneOf meets a zone at its first lookup, its tier
    // and its Run! room), so LampModeOf stays pure. Asked only for Dead modes; no allocation.
    bool SquareCell(GridCoord cell, MapChunk data)
    {
        if (fixtureByCell.TryGetValue(cell, out var f)) return f.square;
        var zone = Cache.Generator.ZoneOf(cell);
        var backOfHouse = false;
        if (data != null) { var o = data.Origin; backOfHouse = BackOfHouse(data, cell.x - o.x, cell.y - o.y); }
        return LampFor(zone.theme, zone.height, MapGrid.CeilingHeight(zone.height), backOfHouse) == FrontRoomsLampKit.MapLamp.Square;
    }

    // A111 ruling 2: a square-lamp cell's own Dead reads Dim (as BuildFixture builds it).
    ModuleLamp SquareDim(GridCoord cell, MapChunk data, ModuleLamp m) => m == ModuleLamp.Dead && SquareCell(cell, data) ? ModuleLamp.Dim : m;

    // ---------- Lamp overrides (interface v1: the phosphor ink, the Relay warning) ----------
    // Agreed 2026-10-03 by the map chat, the wallpaper-print chat and 系统设计
    // (RELAY_PURSUIT_REDESIGN.md §7.4b; 20_level_design_phosphor.md §11.1 Step 1).
    // Everything here works on the lamps' logical level (f.level), which the
    // light, the lens, the hum and the tools all follow. With no override
    // active, both tick paths are bit-identical to before.

    /// <summary>
    /// What an override is for: Dip (first-dark dips, the chase wave), Sag (a power sag), Warn (the Relay warning's stage-1 bursts),
    /// Shed (A97 item 6, 50_lamp_territory.md 2.3: a lamp circuit the Relay has lingered in, fully off until its relight;
    /// FrontRoomsTerritoryLamps, multiplier 0, held until removed). Append only.
    /// </summary>
    public enum LampFx { Dip, Sag, Warn, Shed }

    /// <summary>
    /// How an override comes and goes: seconds to reach its multiplier, and to come back to 1. With a tail (M3,
    /// seconds, 0: none) the release is fast at first and eases out like a ballast recovering, exp(-u / tail)
    /// scaled to end at 1 exactly on time; with none it is linear. Reduce flashing always releases linearly.
    /// </summary>
    public readonly struct LampEnvelope
    {
        public readonly float attack, release, tail;
        public LampEnvelope(float attack, float release) { this.attack = attack; this.release = release; tail = 0f; }
        public LampEnvelope(float attack, float release, float tail) { this.attack = attack; this.release = release; this.tail = tail; }
    }

    /// <summary>Each kind's envelope when the caller passes none: Dip 0.3 / 1.2 s, Sag 0.6 / 1.5 s, Warn 0.08 / 0.2 s, Shed 0.25 / 0.8 s (A97 2.3, 2.5: the drop and the relight's ramp).</summary>
    public static LampEnvelope DefaultEnvelope(LampFx kind) => kind switch
    {
        LampFx.Sag => new LampEnvelope(.6f, 1.5f),
        LampFx.Warn => new LampEnvelope(.08f, .2f),
        LampFx.Shed => new LampEnvelope(.25f, .8f),
        _ => new LampEnvelope(.3f, 1.2f),
    };

    /// <summary>With Reduce flashing on, no override attacks or releases faster than this.</summary>
    public const float ReducedFlashingEnvelopeSeconds = .5f;

    /// <summary>LampLevel / LampBaseLevel for a cell with no built lamp (not built, the start area, a module's Off).</summary>
    public const float NoLamp = -1f;

    /// <summary>A lamp's logical level crossed 0.15, 0.55 or 0.8 (the ink gate's edges, R10b's "invisible" line), by at least 0.02 so a shimmer at a line does not chatter: its cell and the new level. Never per frame.</summary>
    public event Action<GridCoord, float> FixtureChanged;
    /// <summary>An override started on a built lamp: its cell and the light's position, so the fixture can buzz or tick.</summary>
    public event Action<GridCoord, Vector3> LampDipped;
    /// <summary>
    /// An override started on a built lamp, as LampDipped (right after it, from the same call), with its kind,
    /// so the sound layer can tell the Relay warning's stage-1 bursts (Warn) from first-dark dips and the chase
    /// wave (Dip) and power sags (Sag). Relay v2's V0 hook for the sound line (AUDIO_CONTRACT draft).
    /// </summary>
    public event Action<GridCoord, Vector3, LampFx> LampOverrideStarted;

    sealed class LampOverride
    {
        public int id;
        public GridCoord cell;
        public LampFx kind;
        public float multiplier, attack, hold, release, tail, age, weight;
        // Releasing (its hold ran out, or RemoveLampOverride): back to 1 from releaseFrom over the release.
        public bool releasing;
        public float releaseFrom, releaseAge;
    }

    /// <summary>A built lamp's logical level this frame, overrides included (0..1); NoLamp where there is none.</summary>
    public float LampLevel(GridCoord cell) => fixtureByCell.TryGetValue(cell, out var f) ? f.level : NoLamp;

    /// <summary>Tools and tests (V1): the _FR_LampDip a built lamp's lens carries now, read back from its renderer; NoLamp without one.
    /// A square-lamp cell's first lens (Q2): CheckLampStatesForTools holds the second to it.</summary>
    public float LensDipForTools(GridCoord cell)
    {
        if (!fixtureByCell.TryGetValue(cell, out var f)) return NoLamp;
        var read = new MaterialPropertyBlock();
        f.panel.GetPropertyBlock(read);
        return read.GetFloat(LampDipId);
    }

    /// <summary>Tools and tests (Q2): the lens renderers the cell's lamp drives (0 none built, 1, 2 a square-lamp cell).</summary>
    public int LampLensCountForTools(GridCoord cell) => fixtureByCell.TryGetValue(cell, out var f) ? (f.panel2 != null ? 2 : 1) : 0;

    /// <summary>
    /// The black and white round the Relay (A106; Scripts/Rendering/WarnLook/FrontRoomsWarnLook.cs), as the lamps see it: asked for every built lamp each tick, after its own level and every
    /// override. light is the cell's real light's share, south and north its two lenses' (a lamp with one lens shows south). False: the lamp as without it, to the bit.
    /// </summary>
    public interface ILampLook
    {
        bool Lamp(GridCoord cell, out float light, out float south, out float north);
        /// <summary>The cell's lamps are out because of it.</summary>
        bool Dark(GridCoord cell);
    }

    /// <summary>The run's look, or null (none, or its profile switch off): then no lamp changes.</summary>
    public ILampLook LampLook { get; set; }

    /// <summary>
    /// Red 2026-12-19 (the course chat): 「变成所有区域默认常亮，并且如果没有怪物则不会闪烁，只有怪物迫近之后才会闪烁」. On (the look sets it while it runs): no lamp flickers, fails or strikes by itself; a Steady,
    /// Stutter or Failing one burns steadily at full, a Dim or Dead one at Dim's level, one switched Off stays off. Off: each by its own temperament, as before. The modes are unchanged.
    /// </summary>
    public bool LampsSteady { get; set; }

    /// <summary>The cell's lamps are out because the Relay is there (FrontRoomsWarnLook): it counts as lit by its own lens light, as in a shed circuit (IsShed).</summary>
    public bool LookDark(GridCoord cell) => LampLook != null && LampLook.Dark(cell);

    /// <summary>The lenses the cell's built lamp drives: 0 no lamp, 1, or 2 for the two square ones.</summary>
    public int LampLenses(GridCoord cell) => fixtureByCell.TryGetValue(cell, out var f) ? (f.panel2 != null ? 2 : 1) : 0;

    /// <summary>A built lamp's logical level this frame before any override (its own temperament); NoLamp where there is none.</summary>
    public float LampBaseLevel(GridCoord cell) => fixtureByCell.TryGetValue(cell, out var f) ? f.baseLevel : NoLamp;

    /// <summary>The overrides active now (tools and tests).</summary>
    public int LampOverrideCount => lampOverrides.Count;

    /// <summary>
    /// A97 item 6 (50_lamp_territory.md 2.3, 2.6): the cell holds a Shed override that is not releasing yet (FrontRoomsTerritoryLamps
    /// sets one on every cell of a shed circuit that may shed and removes them at its relight). Built or not; false with none.
    /// No allocation: the Relay's RelayLit reads it at 10 Hz.
    /// </summary>
    public bool IsShed(GridCoord cell)
    {
        if (overridesByCell.Count == 0 || !overridesByCell.TryGetValue(cell, out var list)) return false;
        for (var i = 0; i < list.Count; i++)
            if (list[i].kind == LampFx.Shed && !list[i].releasing) return true;
        return false;
    }

    /// <summary>
    /// Set a lamp's temperament for good (Auto goes back to the map's own):
    /// the kill (Off: a dark lens, the troffer still there) or a promotion
    /// (e.g. Failing). Kept by cell, so it survives a chunk drop, a rebuild
    /// and a revisit shift; applied live to a built lamp, which starts a fresh
    /// cycle of its new mode. Nothing in the start area or X, and nothing where a
    /// module took the lamp out (there is no fixture to change).
    /// </summary>
    public void SetLampMode(GridCoord cell, ModuleLamp mode)
    {
        if (IsReserved(cell)) return;
        if (mode == ModuleLamp.Auto) lampModes.Remove(cell);
        else lampModes[cell] = mode;
        if (!fixtureByCell.TryGetValue(cell, out var f)) return;
        var next = (int)(mode == ModuleLamp.Auto ? LampModeOf(cell, false) : mode) - 1;
        if (next == f.mode) return;
        f.mode = next;
        // Level() reads these timers: a promoted lamp must not inherit the old mode's (a Steady lamp
        // turned Dead would blink at once on its old build-time event).
        f.eventEnd = f.clock;
        f.nextEvent = f.clock + 2f + Rand(ref f.rng) * 14f;
        // Nor the old mode's stutter, dropout or strike. The flash limiter starts its zigzag again from the new
        // level (the switch itself is not counted) but keeps the changes it counted (lastStrike likewise).
        f.gain = 1f;
        f.episodeDips = 0;
        f.dropping = false;
        f.dropStart = f.dropEnd = float.NegativeInfinity;
        f.strikeShown = false;
        if (f.flash != null) f.flash.begun = false;
    }

    // The band lamps' salts, apart from the others (the generator's 11-73, the planners' 79, 83 and 233, the map's 89, 97, 211,
    // 223, 307, the pool's 241 on): which Pressure cells go darker (one in four), and whether Dim or Off.
    const int SaltBandLamp = 251, SaltBandKind = 257;

    /// <summary>This floor's bands (Project 2, MAP_GENERATION.md "Floor bands"): null on a floor without them.</summary>
    public FloorBands FloorBands => floorBands;

    /// <summary>A cell's band on this floor: None on a floor without bands, Mid where no band takes it.</summary>
    public FloorBand BandOf(GridCoord cell) => floorBands == null ? FloorBand.None : floorBands.At(cell);

    /// <summary>What SetFloorBands set (the game's BANDS line, the tests): cells given a mode, and of those the ones with a lamp, by mode.</summary>
    public struct FloorBandLamps
    {
        public int cells, lamps, steady, dim, off;
    }

    /// <summary>
    /// R2 for this floor and the bands R3 reads (MAP_GENERATION.md "Floor bands"): <paramref name="bands"/> is kept by cell until
    /// NextFloor, and the lamps are set through SetLampMode as HoldExitLamps sets the 5 x 5 round N (kept by cell for the floor; a
    /// lamp already built turns at once): every Calm cell Steady; one Pressure cell in four (a hash of the seed and the cell) Dim
    /// or Off, by a second hash, so the band only goes darker and never takes a mode that blinks (no Dead, Failing or Stutter);
    /// the fork Steady. The cells of <paramref name="station"/>'s footprint keep their module's lamps, Approach keeps the hold's,
    /// and SetLampMode itself leaves the start area and X alone. Relay warnings, the C22 blackout and Reduce Flashing act on
    /// these lamps as on any other. The game calls it once per floor, after SetStation and before Begin; null clears the bands.
    /// </summary>
    public FloorBandLamps SetFloorBands(FloorBands bands, CellRect station) => SetFloorBands(bands, station, FloorBandStrength.Strong);

    /// <summary>SetFloorBands with R2's strength over Pressure (FloorBandStrength; the game passes the level profile's, or the flag's).</summary>
    public FloorBandLamps SetFloorBands(FloorBands bands, CellRect station, FloorBandStrength strength)
    {
        var done = new FloorBandLamps();
        floorBands = bands;
        floorBandsStation = station;
        if (bands == null) return done;
        var seed = Cache != null ? Cache.Generator.Seed : 0;
        foreach (var pair in bands.cells)
        {
            var cell = pair.Key;
            var mode = bands.hasFork && cell == bands.fork ? ModuleLamp.Steady : BandLampMode(seed, cell, pair.Value, strength);
            if (mode == ModuleLamp.Auto) continue;
            BandLamp(cell, mode, station, ref done);
        }
        if (bands.hasFork && !bands.cells.ContainsKey(bands.fork)) BandLamp(bands.fork, ModuleLamp.Steady, station, ref done);
        return done;
    }

    /// <summary>
    /// R2's mode for one band cell (pure; SetFloorBands and the tests): Steady for Calm; for Pressure by <paramref name="strength"/>,
    /// with a hash of <paramref name="seed"/> (the floor's map seed) and the cell picking the cells: Light, one in four Dim or Off (a
    /// second hash); Medium, one in two Dim or Off; Strong, every cell Dim and none Off (A97, 50_lamp_territory.md §3.3: until 12-09
    /// the Light quarter was Off); Off, none. Auto (left as it is) for the rest. No strength gives a mode that blinks. The default is
    /// the profile's (Strong, Red 11-12).
    /// </summary>
    public static ModuleLamp BandLampMode(int seed, GridCoord cell, FloorBand band, FloorBandStrength strength = FloorBandStrength.Strong)
    {
        if (band == FloorBand.Calm) return ModuleLamp.Steady;
        if (band != FloorBand.Pressure || strength == FloorBandStrength.Off) return ModuleLamp.Auto;
        var pick = MapHash.Hash(seed, cell.x, cell.y, SaltBandLamp);
        if (strength == FloorBandStrength.Strong) return ModuleLamp.Dim;
        if (pick % (strength == FloorBandStrength.Medium ? 2u : 4u) != 0u) return ModuleLamp.Auto;
        return (MapHash.Hash(seed, cell.x, cell.y, SaltBandKind) & 1u) == 0u ? ModuleLamp.Dim : ModuleLamp.Off;
    }

    void BandLamp(GridCoord cell, ModuleLamp mode, CellRect station, ref FloorBandLamps done)
    {
        if (FrontRoomsExitPlanner.InArea(station, cell) || IsReserved(cell)) return;
        var lamp = LampModeOf(cell, false) != ModuleLamp.Off;
        SetLampMode(cell, mode);
        // D: the cells the bands gave a mode, so a re-plan can give them back (RetireFloorBands).
        floorBandModeCells.Add(cell);
        done.cells++;
        if (!lamp) return;
        done.lamps++;
        if (mode == ModuleLamp.Steady) done.steady++;
        else if (mode == ModuleLamp.Dim) done.dim++;
        else done.off++;
    }

    /// <summary>
    /// R3 (MAP_GENERATION.md "Floor bands"): the Auto pile chance of a room (chunk origin <paramref name="origin"/>, the room's
    /// chunk-local cells) on a floor with <paramref name="bands"/>: none in a room with a Calm cell or a cell in N's 5 x 5; at least
    /// 0.6, a tall zone's chance, in a room whose centre cell is Pressure; else <paramref name="chance"/> as it was. Pure (tests).
    /// </summary>
    public static float BandPileChance(FloorBands bands, GridCoord origin, int x, int y, int w, int h, float chance)
    {
        if (bands == null) return chance;
        var f = bands.front;
        var r = FloorBands.ApproachCells;
        if (origin.x + x <= f.x + r && origin.x + x + w - 1 >= f.x - r && origin.y + y <= f.y + r && origin.y + y + h - 1 >= f.y - r) return 0f;
        for (var j = 0; j < h; j++)
        for (var i = 0; i < w; i++)
            if (bands.At(new GridCoord(origin.x + x + i, origin.y + y + j)) == FloorBand.Calm) return 0f;
        return bands.At(new GridCoord(origin.x + x + w / 2, origin.y + y + h / 2)) == FloorBand.Pressure ? Mathf.Max(chance, .6f) : chance;
    }

    /// <summary>
    /// M2 (RELAY §9.5): while a warning plays in the player's room, its Dead lamps strike no blink (held dark;
    /// FrontRoomsWarnLamps holds its room set from stage 1 and lets go at stage 0). Kept by cell, so a rebuilt or
    /// shifted chunk keeps it; a cell need not be built. Only Dead lamps read it: every other mode is unchanged.
    /// </summary>
    public void SetAmbientHold(GridCoord cell, bool hold)
    {
        if (hold) ambientHolds.Add(cell);
        else ambientHolds.Remove(cell);
        if (fixtureByCell.TryGetValue(cell, out var f)) f.ambientHold = hold;
    }

    /// <summary>SetAmbientHold for each of these cells.</summary>
    public void SetAmbientHold(IReadOnlyList<GridCoord> cells, bool hold)
    {
        if (cells == null) return;
        for (var i = 0; i < cells.Count; i++) SetAmbientHold(cells[i], hold);
    }

    /// <summary>Whether a cell's Dead strikes are held dark now (SetAmbientHold).</summary>
    public bool AmbientHeld(GridCoord cell) => ambientHolds.Contains(cell);

    /// <summary>The cells held now (tools and tests).</summary>
    public int AmbientHoldCount => ambientHolds.Count;

    /// <summary>
    /// M1: after a look hold's crossfade back, the lamp stays at its own mode's calm level at least this long, and
    /// then until its mode is between events, before the hold lets go of it; so the first stutter or dropout it
    /// plays again never shares a second with the crossfade.
    /// </summary>
    public const float LampHoldQuiet = .7f;

    /// <summary>
    /// M1 (lamp check 10_lamp_look_check.md; FrontRoomsWarnLamps holds its room's Stutter and Failing lamps): hold a
    /// lamp's look at <paramref name="look"/> (Steady, or Dim), crossfaded over <paramref name="seconds"/> (with
    /// Reduce flashing at least ReducedFlashingEnvelopeSeconds) from the level it shows now: no step. Its mode
    /// (LampModeOf) is unchanged and keeps running unseen. Kept by cell, so a rebuilt or shifted chunk keeps it; a
    /// lamp not built yet is held at once. Only Stutter and Failing lamps read it: every other mode is unchanged.
    /// Calling it again cancels a pending let-go and goes on from where the crossfade is (the look stays the first one).
    /// </summary>
    public void SetLampHold(GridCoord cell, ModuleLamp look, float seconds)
    {
        if (IsReserved(cell)) return;
        var inSeconds = Mathf.Max(seconds, 1e-3f);
        if (FrontRoomsSettings.ReduceFlashing) inSeconds = Mathf.Max(inSeconds, ReducedFlashingEnvelopeSeconds);
        if (!lampHolds.TryGetValue(cell, out var h))
        {
            h = new LampHold { cell = cell, look = look == ModuleLamp.Dim ? ModuleLamp.Dim : ModuleLamp.Steady, weight = 1f, source = 1f };
            if (fixtureByCell.TryGetValue(cell, out var f))
            {
                h.weight = 0f;
                h.source = 0f;
                h.from = f.baseLevel;
                f.hold = h;
            }
            lampHolds[cell] = h;
        }
        h.inSeconds = inSeconds;
        h.releasing = false;
        h.delay = 0f;
        h.quiet = 0f;
    }

    /// <summary>
    /// M1: let go of a look hold: after <paramref name="delay"/> seconds (still held), crossfade back over
    /// <paramref name="seconds"/> (at least 1 s) to the lamp's own mode at its calm level; it plays its own events
    /// again once LampHoldQuiet has passed and its mode is between events. A hold already letting go keeps its
    /// schedule. Unknown cells do nothing.
    /// </summary>
    public void ReleaseLampHold(GridCoord cell, float delay, float seconds)
    {
        if (!lampHolds.TryGetValue(cell, out var h) || h.releasing) return;
        h.releasing = true;
        h.delay = Mathf.Max(0f, delay);
        h.outSeconds = Mathf.Max(seconds, 1f);
        h.quiet = 0f;
    }

    /// <summary>M1: whether a cell has a look hold (held, or letting go).</summary>
    public bool LampHeld(GridCoord cell) => lampHolds.ContainsKey(cell);

    /// <summary>M1: how far a cell's look has gone to its hold (0..1; 0 with none).</summary>
    public float LampHoldWeight(GridCoord cell) => lampHolds.TryGetValue(cell, out var h) ? h.weight : 0f;

    /// <summary>M1: the look holds kept now (tools and tests).</summary>
    public int LampHoldCount => lampHolds.Count;

    /// <summary>
    /// Tools and tests (M1): a cell's look hold. <paramref name="weight"/> is how far it has gone to the look,
    /// <paramref name="source"/> how far its starting point has gone over to the mode's calm level, and
    /// <paramref name="releasing"/> whether it is letting go (<paramref name="delay"/> left before the crossfade
    /// back starts). False with none.
    /// </summary>
    public bool LampHoldForTools(GridCoord cell, out float weight, out float source, out bool releasing, out float delay)
    {
        weight = source = delay = 0f;
        releasing = false;
        if (!lampHolds.TryGetValue(cell, out var h)) return false;
        weight = h.weight;
        source = h.source;
        releasing = h.releasing;
        delay = h.delay;
        return true;
    }

    // M1: every hold, built or not, on toward its look, or (letting go, after its delay) back; one back at its own
    // level for LampHoldQuiet with its mode between events is dropped.
    void TickLampHolds(float dt)
    {
        if (lampHolds.Count == 0 || dt <= 0f) return;
        lampHoldsDone.Clear();
        foreach (var h in lampHolds.Values)
        {
            if (!h.releasing || h.delay > 0f)
            {
                if (h.releasing) h.delay -= dt;
                h.weight = Mathf.Min(1f, h.weight + dt / h.inSeconds);
                if (h.weight >= 1f) h.source = 1f;
                continue;
            }
            h.weight = Mathf.Max(0f, h.weight - dt / h.outSeconds);
            h.source = Mathf.Min(1f, h.source + dt / h.outSeconds);
            if (h.weight > 0f || h.source < 1f) continue;
            h.quiet += dt;
            if (h.quiet < LampHoldQuiet) continue;
            if (fixtureByCell.TryGetValue(h.cell, out var f) && !OwnCalm(f)) continue;
            lampHoldsDone.Add(h.cell);
        }
        foreach (var c in lampHoldsDone)
        {
            lampHolds.Remove(c);
            if (fixtureByCell.TryGetValue(c, out var f)) f.hold = null;
        }
    }

    /// <summary>
    /// Tools and tests (M2): a built lamp's flicker this frame. <paramref name="gain"/> is the ambient dip on its
    /// mode's level (1: none; Stutter's dips and sag, Failing's dropout); <paramref name="active"/> is a Stutter
    /// episode playing, a Failing dropout held, or a Dead strike lit; <paramref name="held"/> counts the frames
    /// the flash limiter has held the lamp back. False where there is no lamp.
    /// </summary>
    public bool LampAmbientForTools(GridCoord cell, out float gain, out bool active, out int held)
    {
        gain = 1f;
        active = false;
        held = 0;
        if (!fixtureByCell.TryGetValue(cell, out var f)) return false;
        gain = f.gain;
        active = f.mode == 1 ? f.episodeDips > 0 : f.mode == 2 ? f.dropping : f.mode == 3 && f.baseLevel > 0f;
        held = f.flash != null ? f.flash.held : 0;
        return true;
    }

    /// <summary>Tools and tests: a built lamp's own clock and phase (its temperament's time is clock + phase). False where there is no lamp.</summary>
    public bool LampClockForTools(GridCoord cell, out float clock, out float phase)
    {
        clock = phase = 0f;
        if (!fixtureByCell.TryGetValue(cell, out var f)) return false;
        clock = f.clock;
        phase = f.phase;
        return true;
    }

    /// <summary>
    /// Tools and tests (M2): run a level sequence, one per frame <paramref name="dt"/> apart, through the flash
    /// limiter as a fresh lamp would (no mode keeps it busy now, so this is how its hold is checked); the levels
    /// it gives out go to <paramref name="output"/>. Returns the frames it held back.
    /// </summary>
    public static int LimitFlashesForTools(IReadOnlyList<float> levels, float dt, List<float> output)
    {
        var f = new Fixture();
        output.Clear();
        for (var i = 0; i < levels.Count; i++)
        {
            f.clock += dt;
            output.Add(Limit(f, levels[i]));
        }
        return f.flash != null ? f.flash.held : 0;
    }

    /// <summary>
    /// A timed dip on one lamp: it eases to <paramref name="multiplier"/> of
    /// its own level over the envelope's attack, holds for
    /// <paramref name="hold"/> seconds (PositiveInfinity: until
    /// RemoveLampOverride), and comes back over the release. Overlapping
    /// overrides take the lowest multiplier, never the product. With Reduce
    /// flashing on, attack and release are at least 0.5 s. The cell need not
    /// be built (a lamp built during the override shows it); LampDipped fires
    /// for a built one. No delay argument: callers schedule the call, and keep
    /// any one lamp under 3 changes a second. Returns a handle (never 0).
    /// </summary>
    public int SetLampOverride(GridCoord cell, LampFx kind, float multiplier, float hold, LampEnvelope? envelope = null)
    {
        var e = envelope ?? DefaultEnvelope(kind);
        var attack = Mathf.Max(e.attack, 1e-3f);
        var release = Mathf.Max(e.release, 1e-3f);
        var tail = Mathf.Max(0f, e.tail);
        if (FrontRoomsSettings.ReduceFlashing)
        {
            attack = Mathf.Max(attack, ReducedFlashingEnvelopeSeconds);
            release = Mathf.Max(release, ReducedFlashingEnvelopeSeconds);
            tail = 0f;
        }
        var o = new LampOverride
        {
            id = ++nextLampOverride, cell = cell, kind = kind, multiplier = Mathf.Clamp01(multiplier),
            attack = attack, hold = Mathf.Max(0f, hold), release = release, tail = tail,
        };
        lampOverrides.Add(o);
        if (!overridesByCell.TryGetValue(cell, out var list)) overridesByCell[cell] = list = new List<LampOverride>(2);
        list.Add(o);
        if (fixtureByCell.TryGetValue(cell, out var f))
        {
            LampDipped?.Invoke(cell, f.light.transform.position);
            LampOverrideStarted?.Invoke(cell, f.light.transform.position, kind);
        }
        return o.id;
    }

    /// <summary>End an override early: it releases from where it is over its release time. Unknown or finished handles do nothing.</summary>
    public void RemoveLampOverride(int handle)
    {
        foreach (var o in lampOverrides)
        {
            if (o.id != handle) continue;
            if (!o.releasing) { o.releasing = true; o.releaseFrom = o.weight; o.releaseAge = 0f; }
            return;
        }
    }

    /// <summary>
    /// RemoveLampOverride with the release chosen now rather than at SetLampOverride (A97 item 6, 50_lamp_territory.md 2.5: a shed
    /// circuit's relight reads its ramp and Reduce flashing as the relight comes, not at the drop): it releases from where it is
    /// over <paramref name="release"/> seconds, with Reduce flashing on at least ReducedFlashingEnvelopeSeconds and linear, as
    /// SetLampOverride's. One already releasing keeps its own; unknown or finished handles do nothing.
    /// </summary>
    public void RemoveLampOverride(int handle, float release)
    {
        foreach (var o in lampOverrides)
        {
            if (o.id != handle) continue;
            if (o.releasing) return;
            o.release = Mathf.Max(release, FrontRoomsSettings.ReduceFlashing ? ReducedFlashingEnvelopeSeconds : 1e-3f);
            if (FrontRoomsSettings.ReduceFlashing) o.tail = 0f;
            o.releasing = true;
            o.releaseFrom = o.weight;
            o.releaseAge = 0f;
            return;
        }
    }

    // Age every override (built or not): attack, hold, release; drop the finished ones.
    void TickLampOverrides(float dt)
    {
        for (var i = lampOverrides.Count - 1; i >= 0; i--)
        {
            var o = lampOverrides[i];
            if (!o.releasing)
            {
                o.age += dt;
                if (o.age < o.attack) { o.weight = o.age / o.attack; continue; }
                if (o.age < o.attack + o.hold) { o.weight = 1f; continue; }
                o.releasing = true;
                o.releaseFrom = 1f;
                o.releaseAge = o.age - o.attack - o.hold;
            }
            else o.releaseAge += dt;
            o.weight = o.tail > 0f ? o.releaseFrom * TailRelease(o.releaseAge / o.release, o.release / o.tail)
                : o.releaseFrom * (1f - Mathf.Clamp01(o.releaseAge / o.release));
            if (o.releaseAge < o.release) continue;
            lampOverrides.RemoveAt(i);
            if (overridesByCell.TryGetValue(o.cell, out var list) && list.Remove(o) && list.Count == 0) overridesByCell.Remove(o.cell);
        }
    }

    // M3's release with a tail: x of the release gone (0..1), k = release / tail. 1 at x = 0, 0 exactly at x = 1.
    static float TailRelease(float x, float k)
    {
        var end = Mathf.Exp(-k);
        return (Mathf.Exp(-k * Mathf.Clamp01(x)) - end) / (1f - end);
    }

    // A lamp's level this frame: its temperament, times the lowest active
    // override multiplier (none: exactly Level(f)). Reports band crossings.
    float LampTick(Fixture f)
    {
        // M1: a held Stutter or Failing lamp shows its crossfade (every other mode, and every lamp with no hold: Level).
        f.baseLevel = LampsSteady ? SteadyLevel(f) : f.hold != null && (f.mode == 1 || f.mode == 2) ? HeldLevel(f) : Level(f);
        var level = f.baseLevel;
        f.dip = 1f;
        f.lensLevel = f.lensLevel2 = -1f;
        if (overridesByCell.Count > 0 && overridesByCell.TryGetValue(f.cell, out var list))
        {
            var lowest = 1f;
            foreach (var o in list) lowest = Mathf.Min(lowest, 1f + (o.multiplier - 1f) * o.weight);
            level *= lowest;
            f.dip = lowest;
        }
        if (LampLook != null && LampLook.Lamp(f.cell, out var light, out var south, out var north))
        {
            // each lens at its own level, the light at the cell's; an arc (f.hid) takes it as a dip of its line
            if (f.hid) f.dip = Mathf.Min(f.dip, light);
            else
            {
                f.lensLevel = level * south;
                f.lensLevel2 = level * north;
            }
            level *= light;
        }
        if (f.hid) level = HidLevel(f);
        if (f.band < 0)
        {
            f.band = (sbyte)(level < LampBands[0] ? 0 : level < LampBands[1] ? 1 : level < LampBands[2] ? 2 : 3);
            return level;
        }
        // A line counts as crossed once the level is past it by the hysteresis, so a lamp's shimmer at a line does not chatter.
        var band = f.band;
        while (band < 3 && level >= LampBands[band] + LampBandHysteresis) band++;
        while (band > 0 && level < LampBands[band - 1] - LampBandHysteresis) band--;
        if (band == f.band) return level;
        f.band = band;
        FixtureChanged?.Invoke(f.cell, level);
        return level;
    }

    // Zone lamps P1-A (20_design s.6): a metal-halide lamp's level. Its line is the override layer's dip (a W1 dip or the C22
    // blackout under FrontRoomsLampKit.HidDropOut puts the arc out; it restrikes after HidCool and warms over HidWarm, dim and
    // blue-green first); its mode picks its state: Dead out (a dark bay), Stutter and Dim an aged lamp at 60 %, Failing cycling.
    // While the arc is out or warming, the fixture's quartz lamp holds it at a warm HidQuartzLevel ("darkness is never cover").
    // The Light and the lens (and its glow) take the drive's colour.
    float HidLevel(Fixture f)
    {
        var dt = Mathf.Max(0f, f.clock - f.hidClock);
        f.hidClock = f.clock;
        if (f.mode == 3)
        {
            f.light.color = f.hidColor;
            f.emission = f.hidEmission;
            return 0f;
        }
        f.hidLamp.failing = f.mode == 2 && !LampsSteady;
        var output = FrontRoomsLampKit.HidTick(ref f.hidLamp, f.dip, dt, out var tint, out var auxiliary);
        if (f.mode == 1 || f.mode == 4) output *= .6f;
        var quartz = auxiliary * HidQuartzLevel;
        var c = quartz > output ? HidQuartzTint : tint;
        f.light.color = f.hidColor * c;
        f.emission = f.hidEmission * c;
        return Mathf.Max(output, quartz);
    }

    /// <summary>A pool wall box's quartz restrike lamp: its share of the box's light while the arc is out, and its colour.</summary>
    const float HidQuartzLevel = .15f;
    static readonly Color HidQuartzTint = new Color(1f, .78f, .55f);

    // FixtureChanged's lines (the ink gate's edges 0.15 / 0.55, R10b's "invisible" 0.8) and how far past one a level must go.
    static readonly float[] LampBands = { .15f, .55f, .8f };
    const float LampBandHysteresis = .02f;

    /// <summary>Tools and tests: drop a built chunk as streaming does (it comes back with RebuildChunk).</summary>
    public void DropChunkForTools(GridCoord coord) => Drop(coord);

    /// <summary>
    /// Tools and tests (C22): what the map holds for the floor it is on, by name: the built and failed chunks
    /// and the dropped ones it remembers, the lookups a build fills (doors by leaf and by edge, windows, shell
    /// colliders, keys, lamps by cell, moving doors), every record of the floor (open, Ajar, broken, unlocked and
    /// breaking doors, key turns, broken windows, glass breaks, sash pries, lamp modes, overrides and holds, keys held and
    /// announced, the start keep-clears) and the furnishing queue and job. Right after NextFloor every count
    /// is 0 (the start keep-clears too: SetStartArea clears them).
    /// </summary>
    public void FloorStateForTools(Dictionary<string, int> into)
    {
        into.Clear();
        into["built"] = built.Count;
        into["failedChunks"] = failedChunks.Count;
        into["droppedAt"] = droppedAt.Count;
        into["doorByCollider"] = doorByCollider.Count;
        into["doorByEdge"] = doorByEdge.Count;
        into["windowByCollider"] = windowByCollider.Count;
        into["latchByCollider"] = latchByCollider.Count;
        into["shellColliders"] = shellColliders.Count;
        into["keyByCollider"] = keyByCollider.Count;
        into["fixtureByCell"] = fixtureByCell.Count;
        into["movingDoors"] = movingDoors.Count;
        into["openDoors"] = openDoors.Count;
        into["ajarDoors"] = ajarDoors.Count;
        into["brokenDoors"] = brokenDoors.Count;
        into["unlockedDoors"] = unlockedDoors.Count;
        into["breakingDoors"] = breakingDoors.Count;
        into["keyTurns"] = keyTurns.Count;
        into["brokenWindows"] = brokenWindows.Count;
        into["glassBreaks"] = glassBreaks.Count;
        into["priedWindows"] = priedWindows.Count;
        into["sashHolds"] = sashHolds.Count;
        into["trippedFoils"] = trippedFoils.Count;
        into["trippedAlarmDoors"] = trippedAlarmDoors.Count;
        into["toolAlarmDoors"] = toolAlarmDoors.Count;
        into["lampModes"] = lampModes.Count;
        into["lampOverrides"] = lampOverrides.Count;
        into["overridesByCell"] = overridesByCell.Count;
        into["ambientHolds"] = ambientHolds.Count;
        into["lampHolds"] = lampHolds.Count;
        into["keysHeld"] = keysHeld.Count;
        into["keysAnnounced"] = keysAnnounced.Count;
        into["startKeepClear"] = startKeepClear.Count;
        into["dressQueue"] = dressQueue.Count;
        into["dressJob"] = currentJob != null ? 1 : 0;
    }

    // ---------- Doors and keys for tools (the autopilot's door scenario, tests) ----------

    /// <summary>Tools and tests: the run's working copy of "doors need keys" (the profile asset is never changed).</summary>
    public bool DoorsNeedKeysForTools
    {
        get => doorsNeedKeys;
        set => doorsNeedKeys = value;
    }

    /// <summary>Tools and tests: hold a zone's key, as walking over it would (without the pickup's event).</summary>
    public void GiveKeyForTools(GridCoord zone) => keysHeld.Add(zone);

    /// <summary>
    /// Tools and tests: the nearest built door to a point that is shut, whole, not being broken and not held,
    /// outside the start area, with the point on its swing side (<paramref name="swingSide"/>; with A12 any E
    /// from there first turns the leaf away, so both are pushes) or the other face. Null when there is none.
    /// </summary>
    public Door NearestClosedDoorForTools(Vector3 near, bool swingSide)
    {
        Door best = null;
        var bestDistance = float.MaxValue;
        foreach (var door in doorByEdge.Values)
        {
            if (door.hinge == null || door.open || door.broken || IsBeingBroken(door) || IsHeldForKey(door)) continue;
            if (!IsBuilt(door.a) || !IsBuilt(door.b) || OnSwingSide(door, near) != swingSide) continue;
            var d = (door.position - near).sqrMagnitude;
            if (d < bestDistance) { bestDistance = d; best = door; }
        }
        return best;
    }

    /// <summary>Tools: the doors' own clock (TickDoors; it stops with DoorsPaused).</summary>
    public float DoorClockForTools => doorClock;

    /// <summary>Tools and tests: a key has unlocked this door (it stays unlocked from both sides).</summary>
    public bool IsUnlockedForTools(Door door) => door != null && unlockedDoors.Contains(door.edge);

    /// <summary>Tools and tests: give a door a rig (a fake that records the shots' calls), or take it away (null).</summary>
    public void SetDoorRigForTools(Door door, IFrontRoomsDoorRig rig)
    {
        if (door != null) door.rig = rig;
    }

    /// <summary>
    /// Tests: put a door back as it was built, shut, latched and locked again (no unlock, no hold, no
    /// break, no jolt, no rattle stamp), so one door can serve many cases.
    /// </summary>
    public void ResetDoorForTools(Door door)
    {
        if (door == null) return;
        if (doorByEdge.TryGetValue(door.edge, out var current)) door = current;
        bodyRestAngles.Remove(door.edge);
        bodyRelayTouched.Remove(door.edge);
        bodyContacts.Remove(door.edge);
        bodyHeldSeconds.Remove(door.edge);
        bodyHeldReported.Remove(door.edge);
        bodyThrowReported.Remove(door.edge);
        bodySlamReported.Remove(door.edge);
        door.bodyDriven = door.bodyFloorActive = false;
        door.bodySeconds = 0f;
        door.bodyStepTick = int.MinValue;
        unlockedDoors.Remove(door.edge);
        keyTurns.Remove(door.edge);
        openDoors.Remove(door.edge);
        ajarDoors.Remove(door.edge);
        brokenDoors.Remove(door.edge);
        keptBlows.Remove(door.edge);
        breakingDoors.Remove(door.edge);
        // C16 (V7b): an alarm door's trip goes too (it is armed again; nothing in play resets one).
        trippedAlarmDoors.Remove(door.edge);
        door.open = door.broken = door.pull = false;
        door.angle = door.crooked = door.wait = 0f;
        door.motion = DoorMotion.None;
        door.fastSwing = door.swingLocked = false;
        door.swingKind = DoorSwingKind.Ease;
        door.jolts.Clear();
        door.joltClock = -1f;
        door.rattledAt = door.brokenTriedAt = float.NegativeInfinity;
        movingDoors.Remove(door);
        PoseDoor(door);
        TouchPassageRevision();
    }

    /// <summary>Tools (scene 3's museum): a window back as built (unbroken, unpried, no glass record, no sash hold, no
    /// foil trip); its chunks rebuild. Nothing in the game calls it.</summary>
    public void ResetWindowForTools(GridCoord a, GridCoord b)
    {
        var edge = EdgeId(a, b);
        brokenWindows.Remove(edge);
        priedWindows.Remove(edge);
        glassBreaks.Remove(edge);
        sashHolds.Remove(edge);
        trippedFoils.Remove(edge);
        RebuildChunk(MapGrid.ChunkOf(a));
        if (MapGrid.ChunkOf(b) != MapGrid.ChunkOf(a)) RebuildChunk(MapGrid.ChunkOf(b));
    }

    /// <summary>Tools (scene 3's museum): the player no longer holds this zone's key; its home chunk rebuilds, so the
    /// key lies where it was. Nothing in the game calls it.</summary>
    public void TakeKeyBackForTools(GridCoord zone)
    {
        keysHeld.Remove(zone);
        keysAnnounced.Remove(zone);
        RebuildChunk(zone);
    }

    /// <summary>
    /// Every Relay entry of the built map (module markers), with its tag (null for none). The Relay prefers them when it
    /// appears. A26: never one in the station (none can be there, the carve drops every room over it: a guard).
    /// </summary>
    public void RelayEntries(List<(Vector3 pos, string tag)> into)
    {
        into.Clear();
        foreach (var chunk in built.Values)
        {
            if (!hasStation) { into.AddRange(chunk.relayEntries); continue; }
            foreach (var entry in chunk.relayEntries)
                if (!InStation(CellOf(entry.pos))) into.Add(entry);
        }
        // C13 / V7a (RELAY 6): with foil on, the auto entries too (at least 2 per zone, 10 cells apart; FrontRoomsAutoEntries).
        if (Cache != null && Cache.Foil != null) AddAutoEntries(into);
        // Run! (CR-5; F4 of 71 s.7.6, card 3): no Relay entry within minEntryCells (9) of a Run! room's cells or of the cell
        // beyond its goal door, so the Relay never appears inside one or just beyond it (nothing with runRooms off or no room).
        if (Cache != null && Cache.Run != null && Cache.Run.Placed > 0)
            for (var i = into.Count - 1; i >= 0; i--)
                if (NearRunRoom(CellOf(into[i].pos), Cache.Run.Rules.minEntryCells)) into.RemoveAt(i);
    }

    /// <summary>Tools and tests in edit mode, where Update does not run: turn the spinning keys and take the ones the player stands on, as Update does.</summary>
    public void CollectKeysForTools() => CollectKeys();

    /// <summary>
    /// Tools and tests: the nearest zone key still lying in a built chunk, its zone, and the chunk that
    /// built it. Null when there is none.
    /// </summary>
    public Transform NearestKeyForTools(Vector3 near, out GridCoord zone, out GridCoord chunk)
    {
        Transform best = null;
        zone = chunk = default;
        var bestDistance = float.MaxValue;
        foreach (var pair in built)
            foreach (var k in pair.Value.keys)
            {
                if (k.go == null) continue;
                var d = (k.go.transform.position - near).sqrMagnitude;
                if (d >= bestDistance) continue;
                bestDistance = d;
                best = k.go.transform;
                zone = k.zone;
                chunk = pair.Key;
            }
        return best;
    }

    // Keys are taken by walking onto them (0.9 m, flat), except a look+E key's trigger, which only E takes.
    void CollectKeys()
    {
        var p = player.position;
        foreach (var chunk in built.Values)
            for (var i = chunk.keys.Count - 1; i >= 0; i--)
            {
                var (go, zone, spin) = chunk.keys[i];
                if (go == null) { chunk.keys.RemoveAt(i); continue; }
                if (spin) go.transform.Rotate(0f, 90f * Time.deltaTime, 0f, Space.World);
                if (keyByCollider.Count > 0 && go.TryGetComponent<Collider>(out var trigger) && keyByCollider.ContainsKey(trigger)) continue;
                var d = go.transform.position - p;
                if (new Vector2(d.x, d.z).sqrMagnitude > .9f * .9f) continue;
                // The reception gate (RG3): no walk-over take of the door key before the read either.
                if (zone == DoorKeyZone && ReceptionReadPending)
                {
                    RefuseDoorKey(go.transform.position);
                    continue;
                }
                TakeKey(chunk, i);
            }
    }

    // E on a look+E key's trigger: the key it belongs to is taken. False when the key is no longer lying in a built chunk.
    bool TakeKeyByE(Collider trigger)
    {
        foreach (var chunk in built.Values)
            for (var i = 0; i < chunk.keys.Count; i++)
                if (chunk.keys[i].go != null && chunk.keys[i].go == trigger.gameObject)
                {
                    TakeKey(chunk, i);
                    return true;
                }
        keyByCollider.Remove(trigger);
        return false;
    }

    /// <summary>
    /// A key is taken (plan §3.3): off the chunk's list (only listed keys spin), held at once (a rebuild
    /// in the next moment cannot respawn it, and its doors open), KeyPickupStarted, then the presenter. A
    /// presented key moves to the map's root and the presenter announces it (KeyArrived); otherwise it is
    /// gone and announced now: the instant path, KeyTaken in the same call as KeyPickupStarted.
    /// </summary>
    void TakeKey(BuiltChunk chunk, int index)
    {
        var (go, zone, _) = chunk.keys[index];
        chunk.keys.RemoveAt(index);
        keysHeld.Add(zone);
        // The reception gate: the door key is taken for the floor (a rebuild never lays it on the counter again).
        if (zone == DoorKeyZone) doorKeyTaken = true;
        // A look+E trigger is spent: no query finds a key that is already taken.
        if (keyByCollider.Count > 0 && go.TryGetComponent<Collider>(out var trigger) && keyByCollider.Remove(trigger)) trigger.enabled = false;
        KeyPickupStarted?.Invoke(zone, go.transform.position);
        // M6 (M3's take): the floor key taken is the station's key taken: StationKeyTaken at the KeySpot on the floor,
        // before the presenter (on the instant path in the same call as KeyTaken, just before it).
        if (zone == FloorKeyZone) TakeStationKey();
        if (KeyPresenter != null && KeyPresenter(zone, go.transform))
        {
            if (go != null) go.transform.SetParent(transform, true);
            return;
        }
        Kill(go);
        KeyArrived(zone);
    }

    // ---------- Materials ----------

    /// <summary>
    /// The map uses the game's URP surfaces (Resources/Surfaces): Level 0
    /// chevron paper, loop-pile carpet and 2'x2' ceiling grid; the Office
    /// zones use the office drywall, carpet tiles and 2'x2' grid. All are
    /// projected in world metres by FrontRooms/Surface. Run FrontRooms →
    /// Rendering → Set up URP, post and surfaces once if they are missing.
    /// </summary>
    // The shared troffer lens's emission for Level 0 (see BuildMaterials). 1 since the L03 troffer (Red 2026-10-31: the lens
    // is 1.8 as seen in the start room, the title corridor and the map): FrontRoomsTrofferKit.LensDrive scales the shared
    // lens's colour to 1.8, and this factor would multiply it (1.5 was the flat lens's mean-luminance match: 2.7).
    const float Level0LensEmissionScale = 1f;

    void BuildMaterials()
    {
        foreach (var material in ownedMaterials) Kill(material);
        ownedMaterials.Clear();
        // Level 0's lens is the shared troffer lens (the title corridor's), as a map-owned copy whose
        // emission is raised to the mean brightness of the flat lens it replaces: the lens map averages
        // 0.45, so the shared (2.2, 2.1, 1.8) reads about 2.6 times dimmer (audit 1.5). The shared asset
        // is never changed: the title rooms keep their tuning.
        Material level0Lens = null;
        var troffer = FrontRoomsSurfaces.TrofferLens;
        if (troffer != null && troffer.HasProperty("_EmissionColor"))
        {
            level0Lens = Own(new Material(troffer) { name = "Map / Level 0 lens" });
            level0Lens.SetColor("_EmissionColor", troffer.GetColor("_EmissionColor") * Level0LensEmissionScale);
        }
        if (level0Lens == null) level0Lens = Own(FrontRoomsSurfaces.Lit("Map / Level 0 lens", new Color(1f, .98f, .92f), .1f, 0f, new Color(1f, .96f, .84f) * 2.6f));
        level0 = new ThemeMaterials
        {
            wall = FrontRoomsSurfaces.Room(RoomRule.Lobby, FrontRoomsSurfaces.Slot.Wall),
            floor = FrontRoomsSurfaces.Room(RoomRule.Lobby, FrontRoomsSurfaces.Slot.Floor),
            ceiling = FrontRoomsSurfaces.Room(RoomRule.Lobby, FrontRoomsSurfaces.Slot.Ceiling),
            lens = level0Lens,
            lampIntensity = 5f,
        };
        var officeLens = FrontRoomsSurfaces.OfficeLouver;
        office = new ThemeMaterials
        {
            wall = FrontRoomsSurfaces.Room(RoomRule.Office, FrontRoomsSurfaces.Slot.Wall),
            floor = FrontRoomsSurfaces.Room(RoomRule.Office, FrontRoomsSurfaces.Slot.Floor),
            ceiling = FrontRoomsSurfaces.Room(RoomRule.Office, FrontRoomsSurfaces.Slot.Ceiling),
            lens = officeLens != null && officeLens.HasProperty("_EmissionColor") ? officeLens : level0Lens,
            lampIntensity = 5.5f,
        };
        if (level0.wall == null) level0.wall = Own(FrontRoomsSurfaces.Lit("Map / wall fallback", new Color(.80f, .74f, .48f), .06f));
        if (level0.floor == null) level0.floor = Own(FrontRoomsSurfaces.Lit("Map / floor fallback", new Color(.55f, .49f, .30f), 0f));
        if (level0.ceiling == null) level0.ceiling = Own(FrontRoomsSurfaces.Lit("Map / ceiling fallback", new Color(.86f, .83f, .70f), .02f));
        if (office.wall == null) office.wall = level0.wall;
        if (office.floor == null) office.floor = level0.floor;
        if (office.ceiling == null) office.ceiling = level0.ceiling;
        // Run! (CR-3): the Run finish, only with runRooms on (FrontRoomsSurfaces' RoomRule.Run set: the visual chat's to supply).
        runSkin = runRules != null ? RunMaterials() : null;
        // N1/V5 lightlead: colour and cool lens are an optional visual layer;
        // command-line flags keep the baseline available for comparison.
        if (FrontRoomsTransitionLightLead.On)
        {
            level0.lampColor = FrontRoomsTransitionLightLead.Level0Color;
            level0.lampIntensity = FrontRoomsTransitionLightLead.Level0Intensity;
            office.lampColor = FrontRoomsTransitionLightLead.OfficeColor;
            office.lampIntensity = FrontRoomsTransitionLightLead.OfficeIntensity;
            var coolLens = FrontRoomsTransitionLightLead.OfficeLens;
            if (coolLens != null && coolLens.HasProperty("_EmissionColor")) office.lens = coolLens;
        }
        trim = FrontRoomsSurfaces.CoveBase ?? Own(FrontRoomsSurfaces.Lit("Map test / frame", new Color(.55f, .50f, .36f), .2f));
        doorLeaf = FrontRoomsSurfaces.DoorVeneer ?? Own(FrontRoomsSurfaces.Lit("Map test / door", new Color(.72f, .66f, .50f), .25f));
        // Lit() returns a material from FrontRoomsSurfaces' static cache, shared with the next map after R or a caught
        // restart. Own a private copy: Release() destroys owned materials after the next map has taken the cached one.
        keyGlow = Own(new Material(FrontRoomsSurfaces.Lit("Map test / key", new Color(.96f, .87f, .23f), .4f, 0f, new Color(.96f, .87f, .23f) * .8f)));
        glass = Own(TransparentGlass("Map test / glass", new Color(.75f, .85f, .88f, .28f)));
    }

    // ---------- C13, foiled windows, and the auto Relay entries (RELAY 6, 10, 12; Relay v2 step V7a; the profile's foil, off by default) ----------

#if UNITY_EDITOR
    /// <summary>
    /// Tools (the interaction tests, -autopilotFoil; editor only, never in a player): 1 turns foil on for the maps made from
    /// now on whatever the profile says; 2 also forces every Tall zone's budget slot (FrontRoomsFoilRules.force). 0: the profile decides.
    /// </summary>
    public static int FoilForTools;
#endif

    /// <summary>
    /// C13: a foiled window's device tripped (its pane gave, or its sash was pried; once per window and floor): the device's
    /// point (the window's opening centre, world space) and its id (FrontRoomsFoil.DeviceId). Raised just before GlassBroken
    /// or SashPried. The game makes the device call (v1: a Noise of the device loudness there; v2: the director's
    /// DeviceTrigger), the sound layer the foil's bell. Never raised with foil off.
    /// C16 (V7b): an alarm door's device too: its first opening by the player (once per door and floor), at the door's
    /// opening centre (Door.position) with FrontRoomsAlarmDoors.DeviceId ("alarmdoor:(x, y)-(x, y)"), raised just before
    /// DoorOpenBegan; the sound layer plays the horn ([door alarm]). Never raised with alarmDoor off.
    /// </summary>
    public event Action<Vector3, string> DeviceTripped;

    /// <summary>Foil is on for this map (the profile's foil, or tools): the planner exists.</summary>
    public bool FoilOn => Cache != null && Cache.Foil != null;

    /// <summary>The floor's foil planner (its zones, windows and counts), or null with foil off.</summary>
    public FrontRoomsFoil Foil => Cache != null ? Cache.Foil : null;

    /// <summary>The edge a-b is a foiled window (always false with foil off).</summary>
    public bool IsFoiledWindow(GridCoord a, GridCoord b) => Cache != null && FoilEdge(a, b);

    // The planner's foiled window, unless a Run! room's calm zone took it (71 s.9 card 3: a Run! planned later wins, the slot spent).
    bool FoilEdge(GridCoord a, GridCoord b) => Cache.Foil != null && Cache.Foil.IsFoiled(a, b) && !(Cache.Run != null && Cache.Run.CalmTouches(a, b));

    /// <summary>This foiled window's device has tripped this floor.</summary>
    public bool IsFoilTripped(long edge) => trippedFoils.Contains(edge);

    /// <summary>Foiled windows tripped this floor.</summary>
    public int FoilTrips => trippedFoils.Count;

    void TripFoil(Window window)
    {
        if (!trippedFoils.Add(window.edge)) return;
        DeviceTripped?.Invoke(window.position, FrontRoomsFoil.DeviceId(window.a, window.b));
    }

    // Begin: the floor's device rules to the planner, then it may decide.
    void ArmFoil()
    {
        var foil = Cache.Foil;
        foil.Walled = DeviceWalled;
        foil.Blocked = DeviceExcluded;
        if (hasStartArea) foil.SetStart(startDoorCell);
        foil.Ready = true;
    }

    // Cells the map walls for the floor: its start area (kept after ClearStartArea) and X.
    bool DeviceWalled(GridCoord cell) =>
        (floorStartArea && cell.x >= startArea.xMin && cell.x < startArea.xMax && cell.y >= startArea.yMin && cell.y < startArea.yMax) || InExitArea(cell);

    /// <summary>
    /// RELAY 6's no-device cells on this floor (C13's foil, the auto entries): the start area and X with a ring of one cell,
    /// N (the EXIT door's near cell), and with a station (floor 1's, or a floor below's: BS1-BS3) its footprint and ring, its
    /// protected cells (the corridor C1..N, X), its strip and its walk (D..N on floor 1; the arrival door to the station on a
    /// floor below). The 15 cells from the start door and the first zone are the planner's own rules.
    /// </summary>
    public bool DeviceExcluded(GridCoord cell)
    {
        for (var dy = -1; dy <= 1; dy++)
        for (var dx = -1; dx <= 1; dx++)
            if (DeviceWalled(new GridCoord(cell.x + dx, cell.y + dy))) return true;
        if (hasExitArea && cell == exitFront) return true;
        if (hasStation && (station.Protected(cell) || FrontRoomsExitPlanner.InAreaOrRing(station.station, cell) || station.InStrip(cell))) return true;
        return stationWalk.Contains(cell);
    }

    // RELAY 6: the auto entries of the built zones (FrontRoomsAutoEntries over the built chunks), off the reserved and
    // no-device cells, on the floor at the cell's centre; remade when the map's passages or the start area change.
    void AddAutoEntries(List<(Vector3 pos, string tag)> into)
    {
        if (autoEntriesRevision != PassageRevision || autoEntriesStartArea != hasStartArea)
        {
            autoEntryChunks.Clear();
            foreach (var coord in built.Keys)
                if (Cache.TryGetGenerated(coord, out var data)) autoEntryChunks.Add(data);
            FrontRoomsAutoEntries.Collect(Cache.Generator, autoEntryChunks, IsReserved, DeviceExcluded, autoEntries);
            autoEntriesRevision = PassageRevision;
            autoEntriesStartArea = hasStartArea;
        }
        foreach (var e in autoEntries) into.Add((CellCenter(e.cell), e.tag));
    }

    /// <summary>Tools: how many entries RelayEntries lists now (the module markers; with foil on the auto entries too, less any near a Run! room).</summary>
    public int RelayEntryCountForTools()
    {
        var list = new List<(Vector3 pos, string tag)>();
        RelayEntries(list);
        return list.Count;
    }

    /// <summary>Tools: the auto entries RelayEntries adds (empty with foil off), with their zone and how each was found.</summary>
    public void AutoEntriesForTools(List<FrontRoomsAutoEntries.Entry> into)
    {
        into.Clear();
        if (Cache == null || Cache.Foil == null) return;
        var scratch = new List<(Vector3 pos, string tag)>();
        AddAutoEntries(scratch);
        into.AddRange(autoEntries);
    }

    // ---------- C16, the alarm push-bar door (RELAY 6; Relay v2 step V7b; the profile's alarmDoor, off by default) ----------

#if UNITY_EDITOR
    /// <summary>
    /// Tools (the interaction tests; editor only, never in a player): 1 turns alarm doors on for the maps made from now on
    /// whatever the profile says; 2 also forces every Low and Standard zone's budget slot (FrontRoomsAlarmDoorRules.force).
    /// 0: the profile decides.
    /// </summary>
    public static int AlarmDoorForTools;

    /// <summary>
    /// Tools (the door-shot rows): make the built door on this edge an alarm door (on) or what the planner says (off), kept by
    /// edge through rebuilds until NextFloor, whatever the profile's alarmDoor says. Never the EXIT door.
    /// </summary>
    public void MarkAlarmDoorForTools(Door door, bool on)
    {
        if (door == null) return;
        if (on) toolAlarmDoors.Add(door.edge); else toolAlarmDoors.Remove(door.edge);
        if (doorByEdge.TryGetValue(door.edge, out var current)) current.alarm = IsAlarmEdge(current.a, current.b);
        door.alarm = IsAlarmEdge(door.a, door.b);
    }
#endif

    /// <summary>The alarm-door phrase on an armed alarm door that needs no key (Describe, AimKind.AlarmDoor). PROPOSED: narrative and information design sign it (P4).</summary>
    public const string AlarmDoorPrompt = "E  \u00b7  OPEN DOOR  \u00b7  ALARMED";

    /// <summary>Alarm doors are on for this map (the profile's alarmDoor, or tools): the planner exists.</summary>
    public bool AlarmDoorsOn => Cache != null && Cache.AlarmDoors != null;

    /// <summary>The floor's alarm-door planner (its zones, doors and counts), or null with alarmDoor off.</summary>
    public FrontRoomsAlarmDoors AlarmDoors => Cache != null ? Cache.AlarmDoors : null;

    /// <summary>The edge a-b is an alarm door on this floor (built or not; always false with alarmDoor off and no tools mark).</summary>
    public bool IsAlarmDoor(GridCoord a, GridCoord b) => IsAlarmEdge(a, b);

    /// <summary>An alarm door that has not tripped this floor: its first opening by the player will (the route and the bots may avoid it).</summary>
    public bool IsAlarmArmed(Door door) => door != null && door.alarm && !trippedAlarmDoors.Contains(door.edge);

    /// <summary>This alarm door's device has tripped this floor (it stays tripped: later openings raise nothing).</summary>
    public bool IsAlarmTripped(long edge) => trippedAlarmDoors.Contains(edge);

    /// <summary>Alarm doors tripped this floor.</summary>
    public int AlarmDoorTrips => trippedAlarmDoors.Count;

    // The edge is an alarm door here: the planner's (alarmDoor on) or a tools mark; never the EXIT door, a Run! room's goal
    // door or a door into a Run! room's cells. With alarmDoor off and no mark: false at once, nothing asked.
    bool IsAlarmEdge(GridCoord a, GridCoord b)
    {
        var marked = toolAlarmDoors.Count > 0 && toolAlarmDoors.Contains(EdgeId(a, b));
        if (!marked && (Cache == null || Cache.AlarmDoors == null)) return false;
        if (IsExitEdge(a, b)) return false;
        if (Cache != null && Cache.Run != null && (Cache.Run.IsGoalEdge(a, b) || Cache.Run.RoomAt(a) != null || Cache.Run.RoomAt(b) != null)) return false;
        // Run! (71 s.9 card 3): no alarm door in a Run! room's host zone or the zone beyond its goal door (a room planned later
        // wins an alarm door decided before it; the slot stays spent). A tools mark is the tools'.
        if (!marked && Cache.Run != null && Cache.Run.CalmTouches(a, b)) return false;
        return marked || Cache.AlarmDoors.IsAlarm(a, b);
    }

    // C16: the first opening trips the device (once per door and floor): DeviceTripped at the door's opening centre, with its id.
    void TripAlarmDoor(Door door)
    {
        if (!trippedAlarmDoors.Add(door.edge)) return;
        DeviceTripped?.Invoke(door.position, FrontRoomsAlarmDoors.DeviceId(door.a, door.b));
    }

    // Begin: the floor's device rules to the planner (the same as foil's), then it may decide.
    void ArmAlarmDoors()
    {
        var doors = Cache.AlarmDoors;
        doors.Walled = DeviceWalled;
        doors.Blocked = DeviceExcluded;
        if (hasStartArea) doors.SetStart(startDoorCell);
        doors.Ready = true;
    }

    // ---------- Run! rooms (L7: CR-1 to CR-6 and M8; the profile's runRooms, off by default) ----------

#if UNITY_EDITOR
    /// <summary>
    /// Tools (-autopilotRunRooms, FrontRoomsMainScenePlaytest; editor only, never in a player): 1 turns Run! rooms on for the
    /// maps made from now on whatever the profile says; 2 also forces placement (every zone met once the map is ready counts as
    /// tier 2+ after the first send, and the budget roll passes), so a short run meets a Run! room. 0: the profile decides.
    /// </summary>
    public static int RunRoomsForTools;

    /// <summary>
    /// Tools (the Level Designer's Run! card, the interaction tests; editor only): every Run! room of the maps made from now on
    /// is this card (71 s.9: plain 7 / 9 / 12 / 14, a Run door 9, a receding 9 -> 12 or 9 -> 14), with RunRoomsForTools 2 per
    /// zone. Nothing: the planner's own card. Set it back after the map is made.
    /// </summary>
    public static RunCard RunCardForTools;
#endif

    /// <summary>Run! rooms are on for this map (the profile's runRooms, or tools): the planner exists.</summary>
    public bool RunRoomsOn => Cache != null && Cache.Run != null;

    /// <summary>
    /// The Run! rethink (71 s.9, card 2): the floor the planner deals for (1 = LEVEL 0, 2 = B1, 3 = B2 ...). NextFloor counts
    /// one floor down, as the game's floor; tools may set it before Begin (the next NextFloor counts on from it).
    /// </summary>
    public int RunFloor
    {
        get => runFloor;
        set
        {
            runFloor = Mathf.Max(1, value);
            if (Cache != null && Cache.Run != null) Cache.Run.Floor = runFloor;
        }
    }

    /// <summary>Card 2: the run's Run! deck (made with the first floor's planner, on its seed; kept through NextFloor), or null before.</summary>
    public FrontRoomsRunDeck RunDeck => runDeck;

    /// <summary>The floor's Run! planner (rooms, cells, edges), or null with runRooms off.</summary>
    public FrontRoomsRunRooms RunRooms => Cache != null ? Cache.Run : null;

    /// <summary>
    /// A40: the run's first send has gone out. The game raises it once (FrontRooms3DGame: the Relay's first send or its first
    /// time on the map); the map keeps it through NextFloor. Before it no zone met gets a Run! room.
    /// </summary>
    public bool RunRoomsOpen
    {
        get => runRoomsOpen;
        set
        {
            runRoomsOpen = value;
            if (Cache != null && Cache.Run != null) Cache.Run.Open = value;
        }
    }

    /// <summary>CR-5: a zone's Run! room was planned (before any of its chunks is built): the cells, the arch and the goal edge.</summary>
    public event Action<FrontRoomsRunRoom> RunRoomPlanned;
    /// <summary>CR-4: a Run! room's two chunks are built (the rig builds its lamps, signs and devices; the shared tell's kits go at
    /// its entrances, RunEntrance). Raised again after each rebuild or return.</summary>
    public event Action<FrontRoomsRunRoom> RunRoomBuilt;
    /// <summary>CR-4: one of a built Run! room's chunks was dropped or rebuilt, or the floor changed: the rig lets go of it.</summary>
    public event Action<FrontRoomsRunRoom> RunRoomDropped;
    /// <summary>CR-2: a trigger room tripped (Alarm, the room, the tag "run"): the player stepped 1.5 m inside while it was armed.</summary>
    public event Action<ModuleTrigger, FrontRoomsRunRoom, string> RoomTriggered;
    /// <summary>CR-2: a tripped room is armed again (the zone reset: the Relay's WITHDRAW, ResetRunRooms).</summary>
    public event Action<FrontRoomsRunRoom> RoomReset;
    /// <summary>CR-4: the warning lamps played a burst on a Run! room's cells (no map fixture there): the rig plays it on its own (stage 1 or 2).</summary>
    public event Action<FrontRoomsRunRoom, int> RunRoomWarned;
    /// <summary>Card 2: the floor's Run! card was dealt (a room, or nothing), as the deck's history keeps it.</summary>
    public event Action<RunDeal> RunRoomDealt;
    /// <summary>Card 2: the player met a Run! room (stood in it or at one of its openings) for the first time this floor: the
    /// run flag (plain first) is raised.</summary>
    public event Action<FrontRoomsRunRoom> RunRoomMet;
    /// <summary>Card 4: a receding room's end seated on a later line (RunSeated): its cells up to it are open (passage); at the
    /// last seat its goal door is real.</summary>
    public event Action<FrontRoomsRunRoom> RunRoomSeated;

    void AttachRunRooms()
    {
        // Card 2: the run's deck, made once on the first floor's seed (the run seed) and kept through NextFloor.
        if (runDeck == null) runDeck = new FrontRoomsRunDeck(Seed);
        var run = new FrontRoomsRunRooms(runRules) { Open = runRoomsOpen, Blocked = RunBlocked, Floor = runFloor, Deck = runDeck };
        run.Planned += room => RunRoomPlanned?.Invoke(room);
        run.Dealt += deal => RunRoomDealt?.Invoke(deal);
        Cache.SetRunRooms(run);
        // M8: the kit's member hook (Run on a Run! goal door; the theme rule elsewhere), set by the map that owns Run! rooms.
        if (runMemberHook == null) runMemberHook = DoorMemberFor;
        FrontRoomsInteractableKit.DoorMemberFromMap = runMemberHook;
    }

    // The Run finish (CR-3): FrontRoomsSurfaces' Run set, Level 0's where one is missing; the lamp is never used (the cells are Off).
    ThemeMaterials RunMaterials() => new ThemeMaterials
    {
        wall = FrontRoomsSurfaces.Room(RoomRule.Run, FrontRoomsSurfaces.Slot.Wall) ?? level0.wall,
        floor = FrontRoomsSurfaces.Room(RoomRule.Run, FrontRoomsSurfaces.Slot.Floor) ?? level0.floor,
        ceiling = FrontRoomsSurfaces.Room(RoomRule.Run, FrontRoomsSurfaces.Slot.Ceiling) ?? level0.ceiling,
        lens = level0.lens,
        lampIntensity = level0.lampIntensity,
        lampColor = level0.lampColor,
    };

    // CR-5: cells a Run! room never uses: the start area and X with a ring of one cell, the station, its corridor and its ring.
    bool RunBlocked(GridCoord cell)
    {
        for (var dy = -1; dy <= 1; dy++)
        for (var dx = -1; dx <= 1; dx++)
            if (IsReserved(new GridCoord(cell.x + dx, cell.y + dy))) return true;
        return hasStation && (station.Protected(cell) || FrontRoomsExitPlanner.InAreaOrRing(station.station, cell));
    }

    /// <summary>M8: a Run! room's goal door, and (card 5) a Run door room's entrance door: RN-F with set A's F5 window, in the
    /// steel DA frame, never locked (LockedByRule).</summary>
    public bool IsRunDoor(Door door) => door != null && Cache != null && Cache.Run != null && Cache.Run.IsRunDoorEdge(door.a, door.b);

    /// <summary>M8 (DoorMemberFor, the D1.6 contract): Run on a Run! goal door; Stair on the pool's fire stair door (the visual
    /// line's zone doors, Map stage 2026-11-06: IsPoolFireStairDoor, the stairwell A language); null elsewhere (the kit's theme rule).</summary>
    public FrontRoomsDoorMember? DoorMemberFor(Door door) => IsRunDoor(door) ? FrontRoomsDoorMember.Run
        : IsPoolFireStairDoor(door) ? FrontRoomsDoorMember.Stair
        : IsReceptionDoor(door) ? FrontRoomsDoorMember.Reception : (FrontRoomsDoorMember?)null;   // RG7: the reception doors' member

    /// <summary>The Run! room a cell belongs to, or null (always null with runRooms off).</summary>
    public FrontRoomsRunRoom RunRoomAt(GridCoord cell) => Cache != null && Cache.Run != null ? Cache.Run.RoomAt(cell) : null;

    /// <summary>A Run! room's corridor-local point (x across, y up, z from the entrance line to the goal wall at 27) in world space.</summary>
    public Vector3 RunRoomPoint(FrontRoomsRunRoom room, Vector3 local)
    {
        room.ToMap(local.x, local.z, out var x, out var z);
        return transform.TransformPoint(new Vector3(x, local.y, z));
    }

    /// <summary>A Run! room's corridor-local frame in world space (+Z from the entrance to the goal, +X to the right).</summary>
    public Quaternion RunRoomRotation(FrontRoomsRunRoom room) => transform.rotation * Quaternion.Euler(0f, room.Yaw, 0f);

    /// <summary>
    /// The shared tell's anchor (RELAY 6; 系统设计 2026-10-31): an entrance's opening centre on its wall line at floor level, and
    /// the normal out of the room (world). The entrance (goal false: the arch, or card 5's Run door) at local z 0, the goal
    /// door (true) at z = 3 m x the room's cells (27 for 9). 游戏视觉 hangs the red-banded detector base and the ALARM ZONE card
    /// from it on RunRoomBuilt. Card 4: a receding room's goal point is its end's line now (OpenMetres), seat by seat.
    /// </summary>
    public void RunEntrance(FrontRoomsRunRoom room, bool goal, out Vector3 point, out Vector3 outward)
    {
        point = RunRoomPoint(room, new Vector3(0f, 0f, goal ? room.OpenMetres : 0f));
        outward = RunRoomRotation(room) * (goal ? Vector3.forward : Vector3.back);
    }

    /// <summary>CR-2: the device a trip calls to (the director's estimate, error 0): on the axis at the entrance's trip line
    /// (1.5 m under the arch, the Run door's depth, a receding room's FD1 at 9 m), floor level.</summary>
    public Vector3 RunDevicePoint(FrontRoomsRunRoom room) => RunRoomPoint(room, new Vector3(0f, 0f, room.EntranceTrip));

    /// <summary>
    /// Card 4: a receding room's end seated on <paramref name="lineCells"/> (one of room.SeatCells past the current one), as
    /// 游戏视觉's recede reports it (FrontRoomsRunRecede.SeatReached: its line in metres / 3). The cells up to it open (the
    /// passage, every path cache stale), RunEntrance moves to it, at the last seat the goal door is real; RunRoomSeated.
    /// The room keeps its seat through drops and rebuilds. The binder's two calls: on each SeatReached, RunSeated(room, line /
    /// 3); after FrontRoomsRunRecede.Restore of a record whose recede had begun (RunRecedeRecord.Started: the rig rebuilds it
    /// seated at L_max with no event), RunSeated(room, room.LengthCells), so the map seats it too (the map never reads the
    /// rig's record). False (nothing changed) for a room that does not recede, a line that is not a later seat, or a room
    /// already seated.
    /// </summary>
    public bool RunSeated(FrontRoomsRunRoom room, int lineCells)
    {
        if (Cache == null || Cache.Run == null || !Cache.Run.Seat(room, lineCells)) return false;
        TouchPassageRevision();
        RunRoomSeated?.Invoke(room);
        return true;
    }

    /// <summary>Card 3: a Run! room's host zone or the zone beyond its goal door (no other trigger kind there); false with runRooms off.</summary>
    public bool IsRunCalmZone(GridCoord zoneId) => Cache != null && Cache.Run != null && Cache.Run.IsCalmZone(zoneId);

    // The trip test, each frame (CR-2): the player's cell in an armed, built Run! room and 1.5 m in from either opening.
    void TickRunRooms()
    {
        var run = Cache.Run;
        if (run.Placed == 0 || player == null) return;
        var local = transform.InverseTransformPoint(player.position);
        var cell = CellAt(local);
        var rooms = run.Rooms;
        for (var i = 0; i < rooms.Count; i++)
            if (rooms[i].WaitForExit && !rooms[i].Contains(cell)) rooms[i].WaitForExit = false;
        // Card 2: a room is met when the player stands in it or at one of its openings (the run flag: plain first).
        for (var i = 0; i < rooms.Count; i++)
        {
            var r = rooms[i];
            if (r.Met || !runBuilt.Contains(r.Id) || (cell != r.Outside && cell != r.Beyond && !r.Contains(cell))) continue;
            run.MarkMet(r);
            RunRoomMet?.Invoke(r);
        }
        var here = run.RoomAt(cell);
        if (here == null || here.State != RunRoomState.Armed || here.WaitForExit || !runBuilt.Contains(here.Id)) return;
        if (!here.InArmedZone(local.x, local.z)) return;
        here.ToLocal(local.x, local.z, out _, out var z);
        here.TrippedFromGoal = z > here.OpenMetres * .5f;
        TripRunRoom(here);
    }

    /// <summary>CR-2: trip a room (the trip test, or tools): Tripped once until a reset, RoomTriggered(Alarm, room, "run").</summary>
    public void TripRunRoom(FrontRoomsRunRoom room)
    {
        if (room == null || room.State == RunRoomState.Tripped) return;
        room.State = RunRoomState.Tripped;
        room.Trips++;
        room.TrippedAt = Time.time;
        RoomTriggered?.Invoke(ModuleTrigger.Alarm, room, FrontRoomsRunRooms.Tag);
    }

    /// <summary>
    /// CR-2: the zone reset (the Relay's WITHDRAW on v2; on v1 the game's bridge): every tripped room is armed again, with
    /// RoomReset each. A room the player stands in trips again only after they have left it. Returns how many were reset.
    /// </summary>
    public int ResetRunRooms()
    {
        if (Cache == null || Cache.Run == null) return 0;
        var cell = player != null ? CellOf(player.position) : new GridCoord(int.MinValue, int.MinValue);
        var rooms = Cache.Run.Rooms;
        var count = 0;
        for (var i = 0; i < rooms.Count; i++)
        {
            var room = rooms[i];
            if (room.State != RunRoomState.Tripped) continue;
            room.State = RunRoomState.Armed;
            room.WaitForExit = room.Contains(cell);
            count++;
            RoomReset?.Invoke(room);
        }
        return count;
    }

    /// <summary>True when any Run! room is tripped.</summary>
    public bool AnyRunRoomTripped
    {
        get
        {
            if (Cache == null || Cache.Run == null) return false;
            var rooms = Cache.Run.Rooms;
            for (var i = 0; i < rooms.Count; i++) if (rooms[i].State == RunRoomState.Tripped) return true;
            return false;
        }
    }

    /// <summary>CR-4: a warning burst (FrontRoomsWarnLamps.WarnBurst, on the player's room set) forwarded to the rig when
    /// <paramref name="where"/> (the player's feet) lies in a built Run! room, with the Relay's warning stage.</summary>
    public void ForwardRunWarn(Vector3 where, int stage)
    {
        var room = RunRoomAt(CellOf(where));
        if (room != null && runBuilt.Contains(room.Id)) RunRoomWarned?.Invoke(room, stage);
    }

    /// <summary>Tools: the Run! rooms announced built (both chunks standing), by id.</summary>
    public bool IsRunRoomBuilt(FrontRoomsRunRoom room) => room != null && runBuilt.Contains(room.Id);

    void AnnounceRunRooms(GridCoord coord)
    {
        var list = Cache.Run.RoomsIn(coord);
        for (var i = 0; i < list.Count; i++)
        {
            var room = list[i];
            if (built.ContainsKey(room.ChunkA) && built.ContainsKey(room.ChunkB) && runBuilt.Add(room.Id)) RunRoomBuilt?.Invoke(room);
        }
    }

    void DropRunRooms(GridCoord coord)
    {
        var list = Cache.Run.RoomsIn(coord);
        for (var i = 0; i < list.Count; i++)
            if (runBuilt.Remove(list[i].Id)) RunRoomDropped?.Invoke(list[i]);
    }

    void DropRunRoomsAll()
    {
        if (Cache == null || Cache.Run == null) { runBuilt.Clear(); return; }
        runScratch.Clear();
        foreach (var room in Cache.Run.Rooms) if (runBuilt.Contains(room.Id)) runScratch.Add(room);
        runBuilt.Clear();
        foreach (var room in runScratch) RunRoomDropped?.Invoke(room);
        runScratch.Clear();
    }

    // CR-5 and F4 (71 s.7.6: no Relay entry inside a Run! room or just beyond its goal door): a cell within
    // <paramref name="cells"/> (Manhattan) of any Run! room's cell or of the cell beyond its goal door.
    bool NearRunRoom(GridCoord cell, int cells)
    {
        var rooms = Cache.Run.Rooms;
        for (var i = 0; i < rooms.Count; i++)
        {
            var beyond = rooms[i].Beyond;
            if (Mathf.Abs(beyond.x - cell.x) + Mathf.Abs(beyond.y - cell.y) < cells) return true;
            foreach (var c in rooms[i].Cells)
                if (Mathf.Abs(c.x - cell.x) + Mathf.Abs(c.y - cell.y) < cells) return true;
        }
        return false;
    }

    static Material TransparentGlass(string name, Color color)
    {
        var m = new Material(Shader.Find("Universal Render Pipeline/Lit")) { name = name };
        m.SetColor("_BaseColor", color);
        m.SetFloat("_Smoothness", .9f);
        m.SetFloat("_Surface", 1f);      // transparent
        m.SetFloat("_Blend", 0f);        // alpha
        m.SetFloat("_AlphaClip", 0f);
        m.SetFloat("_ZWrite", 0f);
        m.SetFloat("_SrcBlend", (float)BlendMode.One);
        m.SetFloat("_DstBlend", (float)BlendMode.OneMinusSrcAlpha);
        m.SetOverrideTag("RenderType", "Transparent");
        m.EnableKeyword("_SURFACE_TYPE_TRANSPARENT");
        m.EnableKeyword("_ALPHAPREMULTIPLY_ON");
        m.renderQueue = (int)RenderQueue.Transparent;
        return m;
    }
}
