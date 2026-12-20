using System;
using FrontRooms.Map;
using UnityEngine;

/// <summary>
/// The station's keys live in its wall key cabinet, and floor 1's security desk has a terminal and the guard's phone (Red 2026-12-09,
/// chat 钥匙箱逻辑设计: "从关卡设计的角度来说，把所有钥匙都放在钥匙箱子里 ... 在最开始的security放一个我们之前做的电脑，然后让电脑作为告诉玩家
/// 钥匙在哪里，以及最开始获得手机的station"; then "不应该有充电座，这个手机本质上是之前一个security留下来的 ... 只要一个手机即可"; with Red
/// 2026-12-06: "应该把所有钥匙都放在一旁的锁着钥匙的墙壁上的铁盒子里，然后操作电脑来解锁钥匙。"; MAP_GENERATION.md "Reception gate").
/// - The cabinet (every station whose KeySpot marker names Kit_KeyCabinet as its host, KeysInCabinet): the module keeps its shut
///   Kit_KeyCabinet_Putty prop, and the KeySpot sits on the open cabinet's stair hook (hook_r1_c4). Open, the shut prop is hidden and
///   the open Kit_KeyCabinet stands in its place (its body where the shut one's was, its steel in the shut one's putty), the stair key
///   (M3's floor key) on hook_r1_c4 and, on floor 1, the door key on hook_r1_c1. Floor stations below floor 1 are open from the start.
///   Floor 1's is shut while the game holds it (ReceptionCabinetHeld, set before HoldStation): no key hangs in it and aiming at it
///   says CabinetLockedPrompt (the refusal grammar: the words alone, E swallowed, CabinetTried); the terminal's unlock opens it
///   (CabinetOpenPending until then). Since Red's 12-09 move the terminal's reader faces south, away from the cabinet on the back
///   wall, so (教程设计 (c), 12-09) the game unlatches it the moment the close-up shuts (UnlatchStationCabinet, CabinetUnlatched: the
///   hook for 声音设计's solenoid sound) and swings it open (OpenStationCabinet) once its face is in the camera's view, or
///   CabinetSwingWait (8 s) after the unlatch.
///   A station whose KeySpot hangs elsewhere (the stand-in station of the tests, an older module) keeps the keys where they were.
/// - The terminal (floor 1 with the reception doors, SetReception): 游戏视觉's terminal (FrontRoomsTerminalScreen on a Kit_CRTMonitor,
///   on the guard's desk behind the counter, its screen toward the guard's side since Red's 12-09 move, its keyboard and mouse in
///   front of it since Red's 12-09 desk: TerminalSpotLocal) runs the VISITOR REGISTER program, read from the guard's side, its aim
///   saying TerminalSignInPrompt until the sign-in (the game's UpdateAim). 教程设计's beats (research/tutorial/10_proposal.md §3b,
///   12-09), without the cradle Red ruled out, and Red's answer relayed by 教程设计 (12-09): "钥匙箱子最开始是上锁的，操作电脑（在电脑里
///   需要玩家进行交互并且操作"解锁"相关的流程之后钥匙箱子解锁". The terminal works only with the guard's phone in the hand (it registers
///   it), so no player leaves floor 1 without it. Its content set follows the desk (TerminalSetNow): NoHandset while the phone lies
///   on the guard's desk (its pages say to take it), Unlock with it in the hand (memo 0, the visitor's pass, signs in: ReceptionSignedInSet;
///   memo 1, Unlock key cabinet, is the unlock: CabinetUnlocked, signing in as well); the set stays Unlock afterwards (one set with the
///   phone, so the phone files each memo once, and nothing has to switch under an open or paused close-up).
///   No terminal in the build (tools, no kit): the take unlocks. Red's D1 read gates the door key (the counter's grammar, on its hook).
/// - The guard's phone (Red 2026-12-09: a phone left by the last guard, no cradle): Kit_Phone_Handset lying face up on the guard's
///   desk behind the counter, beside the terminal's keyboard (Red 2026-12-09, via 教程设计: "放电脑旁边"; LoosePhoneSpotLocal, on 游戏视觉's
///   new desk), "E  ·  TAKE PHONE" at any time. While it lies there the run has no phone
///   (FrontRoomsPhoneLink.IssueHeld, set by the game); the take removes it (or hands it to LoosePhonePresenter, at any take
///   it shows), releases the issue (the phone's host is made then) and raises LoosePhoneTaken.
/// - Stage 2 (Red 2026-12-18 / 12-19; SetReception's terminalUnlock, FrontRoomsMapWorld.Reception.cs): no cabinet and no door key; the
///   desk (the terminal, the guard's phone, the sign-in) stands all the same (DeskOn). Memo 1, Unlock lobby door, signs in and unlocks
///   E1 only with the stair key in the hand (ReleaseAtTerminal), else ReceptionReleaseRefused; the page's STATE says which
///   ({LOBBY_DOOR}: LobbyDoorUnlockedWord or LobbyDoorLockedWord, the terminal lays the page out after MemoRead). With no terminal in
///   the build the stair key's take unlocks, the phone in the hand or not (never a deadlock, the key still first).
/// - Stage 3 (Red 2026-12-19 "做第三步"; 教程设计's OP3 and OP4): the raise is the sign-in. With the guard's phone taken and no sign-in yet,
///   the phone held up with the eye within RaiseSignInMetres of the terminal's screen, on the guard's side, for RaiseSignInSeconds
///   signs in (TickRaiseSignIn, ReceptionRaiseSignedIn; the game refuses E on the terminal until then). Unlock lobby door made while
///   the game's floor check runs (the set piece's beat, SetReceptionFloorCheck) waits: ReceptionReleaseHeldSet, {LOBBY_DOOR} says
///   LobbyDoorHeldWord, and E1 unlocks as the check ends or ReleaseHoldCap after the press (ReceptionHoldEnded). While the game's raise
///   gate is on (SetReceptionRaiseGate) the terminal keeps set 20 until the raise signs in, so set 21 comes up with the sign-in and its
///   MAIN confirms it on the CRT (叙事设计's Authenticating... VISITOR confirmed.). The take's own raise never signs in (TW1, 教程设计's
///   P2 option B, per run, 12-19): from TakeLoosePhone the raise in force is the take's (ReceptionTakeRaise) until the phone is down
///   again, or until the take is over with nothing raised (TickTakeRaise; a take LoosePhonePresenter shows counts as coming until its
///   closed()), so every sign-in is a raise the player made, after E was refused or before any E.
/// The cabinet and the phone answer through the map's Describe, Kind and Use like the phone's targets (one proxy collider the game
/// aims, never enabled, never in physics: DeskTargetOnRay). Everything resets with ForgetStation; the reception's part with ForgetReception.
/// </summary>
public sealed partial class FrontRoomsMapWorld
{
    // ---------- The cabinet (every station) ----------

    /// <summary>The open wall key cabinet (游戏视觉's D1.6 host, 24 hooks) and the shut one the station modules show.</summary>
    public const string CabinetKit = "Kit_KeyCabinet", CabinetShutKit = "Kit_KeyCabinet_Putty";

    /// <summary>
    /// The hooks the keys hang on (Kit_KeyCabinet's sidecar anchors; its hook numbers run r * 6 + c + 1, so 11 and 8): the stair key
    /// on hook_r1_c4, where the module's KeySpot marker stands; the door key three hooks to its left, on hook_r1_c1, so the two fobs
    /// (the stair key's long white tag, the door key's round disc) hang apart.
    /// </summary>
    public const string CabinetStairHook = "hook_r1_c4", CabinetDoorHook = "hook_r1_c1";
    static readonly Vector3 CabinetStairHookFallback = new Vector3(-.2574f, 1.535f, .0228f), CabinetDoorHookFallback = new Vector3(-.1014f, 1.535f, .0228f);

    /// <summary>The open cabinet's body centre on x (its sidecar's body_centre; the kit's origin is the hinge edge): the open body
    /// stands where the shut one's centre was.</summary>
    const float CabinetBodyCentreX = -.1794f;

    /// <summary>The shut cabinet's front face, for the aim (Kit_KeyCabinet_Putty: body y 1.24-1.70, 84 mm deep).</summary>
    static readonly Vector3 CabinetFaceLocal = new Vector3(0f, 1.47f, .084f);

    /// <summary>The open cabinet takes the shut one's steel (the station's putty, research/station/03_palette.md E15).</summary>
    const string CabinetSteelFrom = "Prop_SteelAlmond", CabinetSteelTo = "Prop_SteelPutty";

    /// <summary>PLACEHOLDER strings for 叙事设计: the shut cabinet before it is unlocked at the terminal (no key opens it: the refusal
    /// grammar), and the terminal's aim until the sign-in (where E . READ SCREEN would be; 教程设计's §3b).</summary>
    public const string CabinetLockedPrompt = "LOCKED  ·  UNLOCK AT TERMINAL";

    /// <summary>Stage 2's {LOBBY_DOOR} (叙事设计's signed rows, 12-19): Unlock lobby door's STATE once E1 is unlocked, and until then.</summary>
    public const string LobbyDoorUnlockedWord = "Unlocked.", LobbyDoorLockedWord = "Locked. Take the stair key first.";

    /// <summary>Stage 2's {LOBBY_DOOR} now (an English key; the game's token hook translates it).</summary>
    public string LobbyDoorWord => ReceptionUnlocked ? LobbyDoorUnlockedWord : releaseHeld ? LobbyDoorHeldWord : LobbyDoorLockedWord;

    /// <summary>Stage 3's {LOBBY_DOOR} while Unlock lobby door waits for the floor check (叙事设计's signed row, 12-19).</summary>
    public const string LobbyDoorHeldWord = "Floor check in progress. The door unlocks after the check.";

    /// <summary>Stage 3: E1's prompt while its release waits for the floor check; the key HUD shows LOCKED / FLOOR CHECK IN PROGRESS.</summary>
    public const string ReceptionHeldPrompt = "LOCKED  ·  FLOOR CHECK IN PROGRESS";

    // The desk (terminal, guard's phone, sign-in) stands: the keys in the cabinet (12-09), or the terminal's unlock (stage 2).
    bool DeskOn => KeysInCabinet || receptionTerminalUnlock;
    public const string TerminalSignInPrompt = "E  ·  SIGN IN";

    /// <summary>
    /// The game, every run before HoldStation (FrontRooms3DGame.Reception.cs ReceptionHoldCabinet): floor 1's cabinet stays shut until
    /// the reception's sign-in. False: it is open from the start (tools' -signInOff, no reception doors, and every path that holds a
    /// station without the game's run start, the tests and the Level Designer's preview).
    /// </summary>
    public bool ReceptionCabinetHeld { get; set; }

    bool cabinetOpen, cabinetOpenPending, cabinetUnlatched;
    GameObject cabinetShut, cabinetOpenLook;

    /// <summary>This floor's station keeps its keys in its wall key cabinet (its KeySpot's host is Kit_KeyCabinet).</summary>
    public bool KeysInCabinet => hasStation && KeySpotHost(stationModule) == CabinetKit;

    /// <summary>The cabinet is shut: no key hangs in it (floor 1 before the sign-in).</summary>
    public bool CabinetShutNow => KeysInCabinet && !cabinetOpen;

    /// <summary>The unlock is done and the cabinet waits to swing open (the game unlatches it as the terminal's close-up shuts, then
    /// swings it open once its face is in view or after its wait: FrontRooms3DGame.UpdateReception).</summary>
    public bool CabinetOpenPending => KeysInCabinet && cabinetOpenPending && !cabinetOpen;

    /// <summary>The cabinet swung open (OpenStationCabinet), at its face; not raised for a cabinet open from the start.</summary>
    public event Action<Vector3> CabinetOpened;

    /// <summary>
    /// The unlocked cabinet's latch lets go, at its face (教程设计 (c), 12-09: since Red moved the terminal behind the counter its reader
    /// faces away from the cabinet, so the unlatch is heard from behind and the door swings once seen). Raised once by
    /// UnlatchStationCabinet, which the game calls the moment the terminal's close-up shuts (at once where no close-up opened: the
    /// harness, the no-terminal fallback); 声音设计 is to play the solenoid's unlatch from here, with its caption (RT6; silent until it lands). Not raised for a cabinet
    /// opened directly (OpenStationCabinet: the tools, a refused reception, the cabinet open from the start).
    /// </summary>
    public event Action<Vector3> CabinetUnlatched;

    /// <summary>The cabinet is unlocked and its latch has not let go yet (the game's UnlatchStationCabinet comes next).</summary>
    public bool CabinetUnlatchPending => CabinetOpenPending && !cabinetUnlatched;

    /// <summary>The latch let go and the door waits to swing (the game's OpenStationCabinet once the cabinet is seen, or its wait).</summary>
    public bool CabinetSwingPending => CabinetOpenPending && cabinetUnlatched;

    /// <summary>The unlatch: CabinetUnlatched once, at the cabinet's face. False unless the cabinet waits to unlatch.</summary>
    public bool UnlatchStationCabinet()
    {
        if (!CabinetUnlatchPending) return false;
        cabinetUnlatched = true;
        CabinetUnlatched?.Invoke(CabinetFacePoint());
        return true;
    }

    /// <summary>The cabinet's front for the game's in-view test (world, axis-aligned, 0.36 x 0.46 m about its face); false without one.</summary>
    public bool CabinetFaceBounds(out Bounds bounds)
    {
        bounds = default;
        if (!KeysInCabinet) return false;
        bounds = new Bounds(CabinetFacePoint(), new Vector3(.36f, .46f, .36f));
        return true;
    }

    /// <summary>E (a touch tap) on the shut cabinet before the sign-in, at its face: nothing opens and nothing is heard.</summary>
    public event Action<Vector3> CabinetTried;

    static string KeySpotHost(RoomModuleData module)
    {
        if (module == null || module.markers == null) return null;
        foreach (var mk in module.markers)
            if (mk.kind == ModuleMarkerKind.KeySpot) return mk.host;
        return null;
    }

    // SetStation's part, once the station is held: floor 1's cabinet is shut while the game holds it, every other one open.
    void CabinetBegin()
    {
        cabinetShut = cabinetOpenLook = null;
        cabinetOpenPending = cabinetUnlatched = false;
        cabinetOpen = !(KeysInCabinet && !station.floorStation && ReceptionCabinetHeld);
    }

    // ForgetStation's part: the cabinet's objects go with the station set.
    void CabinetForget()
    {
        cabinetOpen = cabinetOpenPending = cabinetUnlatched = false;
        cabinetShut = cabinetOpenLook = null;
    }

    /// <summary>A station prop was placed (FrontRoomsStationSet): the shut cabinet is remembered, and opened at once when it should be.</summary>
    internal void StationPropPlaced(string kit, GameObject spawned)
    {
        if (spawned == null || kit != CabinetShutKit || !KeysInCabinet || cabinetShut != null) return;
        cabinetShut = spawned;
        if (cabinetOpen) CabinetLookOpen();
    }

    /// <summary>
    /// The cabinet swings open: the open cabinet in the shut one's place, the station's keys on their hooks (in the chunk that holds
    /// them, if it is built; a later build hangs them as usual), CabinetOpened. False when this station has no cabinet or it is open.
    /// </summary>
    public bool OpenStationCabinet()
    {
        if (!KeysInCabinet || cabinetOpen) return false;
        cabinetOpen = true;
        cabinetOpenPending = false;
        CabinetLookOpen();
        CabinetKeysOut();
        CabinetOpened?.Invoke(CabinetFacePoint());
        return true;
    }

    // The keys go on their hooks in the chunk built now (BuildInto hangs them in a chunk built later).
    void CabinetKeysOut()
    {
        if (floorKey && !stationKeyTaken && !keysHeld.Contains(FloorKeyZone) && StationAnchor(ModuleMarkerKind.KeySpot, out var at, out var turn, out var cell)
            && built.TryGetValue(MapGrid.ChunkOf(cell), out var chunk) && !ChunkHoldsKey(chunk, FloorKeyZone))
            SpawnFloorKey(chunk, at, turn);
        if (receptionDoors && DoorKeySpot(out _, out _, out var doorCell))
        {
            var coord = MapGrid.ChunkOf(doorCell);
            if (built.TryGetValue(coord, out var doorChunk) && !ChunkHoldsKey(doorChunk, DoorKeyZone)) SpawnDoorKeyIn(doorChunk, coord);
        }
    }

    static bool ChunkHoldsKey(BuiltChunk chunk, GridCoord zone)
    {
        foreach (var k in chunk.keys)
            if (k.zone == zone && k.go != null) return true;
        return false;
    }

    // The open cabinet in the shut one's place (the shut prop kept, inactive): the key kit's host where the kit dresses keys, else
    // the plain model (WebGL dresses no key host). The shut prop goes in every case, since the keys hang where its body was.
    void CabinetLookOpen()
    {
        if (cabinetShut == null || !cabinetShut.activeSelf) return;
        var shut = cabinetShut.transform;
        var parent = shut.parent;
        if (parent != null && cabinetOpenLook == null)
        {
            var world = shut.position + shut.rotation * new Vector3(-CabinetBodyCentreX, 0f, 0f);
            var yaw = (Quaternion.Inverse(parent.rotation) * shut.rotation).eulerAngles.y;
            var local = parent.InverseTransformPoint(world);
            var host = FrontRoomsInteractableKit.DressKeyHost(parent, CabinetKit, local, yaw, out _);
            cabinetOpenLook = host != null ? host.gameObject
                : FrontRoomsKitLibrary.Spawn(CabinetKit, parent, local, yaw, null, false, FrontRoomsInteractableKit.KeyHostLabel, false);
            if (cabinetOpenLook != null)
            {
                PuttySteel(cabinetOpenLook);
                if (stationSet != null) stationSet.Adopt(cabinetOpenLook);
            }
        }
        cabinetShut.SetActive(false);
    }

    static Material puttySteel;
    static bool puttyLooked;

    // The open kit's almond steel to the shut one's putty (all LODs); a missing surface leaves it almond.
    static void PuttySteel(GameObject go)
    {
        if (!puttyLooked)
        {
            puttyLooked = true;
            puttySteel = FrontRoomsSurfaces.TryGet(CabinetSteelTo);
        }
        if (puttySteel == null) return;
        foreach (var r in go.GetComponentsInChildren<Renderer>(true))
        {
            var mats = r.sharedMaterials;
            var changed = false;
            for (var i = 0; i < mats.Length; i++)
                if (mats[i] != null && mats[i].name == CabinetSteelFrom) { mats[i] = puttySteel; changed = true; }
            if (changed) r.sharedMaterials = mats;
        }
    }

    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.SubsystemRegistration)]
    static void DeskStaticsReset()
    {
        puttySteel = null;
        puttyLooked = false;
    }

    /// <summary>
    /// A hook of the open cabinet, in world space, from the station's KeySpot (which stands on CabinetStairHook): its point and the
    /// host's turn (+Z = the room). False with no cabinet KeySpot.
    /// </summary>
    public bool CabinetHook(string hook, out Vector3 position, out Quaternion rotation, out GridCoord cell)
    {
        position = Vector3.zero;
        rotation = Quaternion.identity;
        cell = default;
        if (!KeysInCabinet || !StationAnchor(ModuleMarkerKind.KeySpot, out var spot, out var turn, out _)) return false;
        var stair = CabinetAnchor(CabinetStairHook, CabinetStairHookFallback);
        var want = hook == CabinetStairHook ? stair : CabinetAnchor(hook, hook == CabinetDoorHook ? CabinetDoorHookFallback : stair);
        position = spot + turn * (want - stair);
        rotation = turn;
        cell = CellOf(position);
        return true;
    }

    static Vector3 CabinetAnchor(string name, Vector3 fallback)
    {
        var info = FrontRoomsKitLibrary.GetInfo(CabinetKit);
        return info != null && info.TryAnchor(name, out var p) ? p : fallback;
    }

    // The shut cabinet's face centre (world): from its prop when placed, else from the KeySpot.
    Vector3 CabinetFacePoint()
    {
        if (cabinetShut != null) return cabinetShut.transform.TransformPoint(CabinetFaceLocal);
        if (!StationAnchor(ModuleMarkerKind.KeySpot, out var spot, out var turn, out _)) return Vector3.zero;
        var stair = CabinetAnchor(CabinetStairHook, CabinetStairHookFallback);
        // The KeySpot is the stair hook; the shut body's centre is CabinetBodyCentreX - stair.x along the host's x from it.
        return spot + turn * new Vector3(CabinetBodyCentreX - stair.x, CabinetFaceLocal.y - stair.y, CabinetFaceLocal.z - stair.z);
    }

    // ---------- The reception's terminal (floor 1) ----------

    /// <summary>
    /// The terminal's spot, in metres from the station's south-west corner like a module marker: on Station_FrontDesk_4x4's guard desk
    /// behind the SECURITY counter, the guard's side (Red 2026-12-09 in 游戏视觉's chat: "这个电脑不应该在这里，应该摆在security的桌子上，也就是对着secruity做着的位置",
    /// "目前位置不合理"; then, of the counter's shallow work shelf, Red 2026-12-09 13:52 in 教程设计's chat: "这里应该换一张新桌子，然后把键盘和鼠标等都fit到上面").
    /// The module's Kit_OfficeDesk (x 10.06, z 8.182, yaw 0: its top x 9.298-10.822, z 7.801-8.563, pushed against the counter's guard
    /// face, flush at 0.740 m with the counter's work shelf, the same laminate) carries it on its knee-space side, the screen toward the
    /// guard's side (yaw 0, north), its base plate just in front of the desk's cable grommet (x 10.53, z 7.90), its back 0.38 m clear of
    /// the ledge (z 7.50), its cables trailing back over the shelf. In front of it the module's Kit_Keyboard (z 8.418, 30 mm off the
    /// bezel), so "operate the computer" reads before the prompt does (教程设计, 12-09), and to its right as the guard sits Kit_Mouse on its
    /// pad; beside the keyboard's left end lies the guard's phone (LoosePhoneSpotLocal: x 10.71-10.78, z 8.32-8.52; Red 12-09, via
    /// 教程设计: "放电脑旁边"); the desk phone stands on the mouse's side, away from that spot, and the blotter, cup and ashtray on the desk's pedestal
    /// side, where the chair is pulled up. Its reader stands 0.75 m out on its axis (z 9.02, the autopilot's AutoReceptionSignStand; the
    /// eye 0.98 m from the glass), clear of the desk's front edge and of the chair. The player reads it from the guard's side, where the
    /// cabinet (x 11.25, z 9.9) also is; from the room the visitor sees its back over the ledge. Staged by 游戏视觉 (guard_desk plan).
    /// </summary>
    public static readonly Vector3 TerminalSpotLocal = new Vector3(10.44f, .74f, 8.08f);
    public const float TerminalSpotYaw = 0f;

    /// <summary>
    /// The guard's side of floor 1's SECURITY counter (Station_FrontDesk_4x4, station metres, x and z): behind the counter from its
    /// west end (x 8.9) to the east wall, from the work top's back edge (z 7.8) to the cabinet's wall (z 9.9); either end leads in (the east gap from the visitor's side,
    /// the west end from E1's side; the west end only, while the lesson closet fills the east gap, LessonClosetRow2Local).
    /// The playtest's time-to-terminal (教程设计 12-09: the events row "behind counter").
    /// </summary>
    public static readonly Vector2 GuardSideMinLocal = new Vector2(8.9f, 7.8f), GuardSideMaxLocal = new Vector2(12f, 9.9f);

    /// <summary>A world point stands on the guard's side of the reception's counter (floor 1 with the reception doors); false elsewhere.</summary>
    public bool OnGuardSide(Vector3 world)
    {
        if (!receptionDoors || !DeskOn) return false;
        var a = transform.InverseTransformPoint(StationPoint(new Vector3(GuardSideMinLocal.x, 0f, GuardSideMinLocal.y)));
        var b = transform.InverseTransformPoint(StationPoint(new Vector3(GuardSideMaxLocal.x, 0f, GuardSideMaxLocal.y)));
        var p = transform.InverseTransformPoint(world);
        return p.x >= Mathf.Min(a.x, b.x) && p.x <= Mathf.Max(a.x, b.x) && p.z >= Mathf.Min(a.z, b.z) && p.z <= Mathf.Max(a.z, b.z);
    }
    public const string TerminalKit = "Kit_CRTMonitor";

    /// <summary>The terminal's content sets (FrontRoomsTerminalContent: Resources/Terminal/Content/terminal_20.json, terminal_21.json):
    /// the guard's phone still on the guard's desk (its pages say to take it), and the phone in the hand (the pass signs in, Unlock key
    /// cabinet unlocks; it stays the set after the unlock).</summary>
    public const int TerminalSetNoHandset = 20, TerminalSetUnlock = 21;

    /// <summary>The Unlock set's memos: the visitor's pass (opening it signs in) and Unlock key cabinet (opening it unlocks). Their
    /// order on MAIN is the content set's, so these two stay first in terminal_21.json.</summary>
    public const int TerminalSignInMemo = 0, TerminalUnlockMemo = 1;

    bool receptionSignIn, receptionSignedIn, unlockAtTake, deskKeyHooked;

    /// <summary>Stage 2: Unlock lobby door was opened without the stair key in the hand (signed in; E1 stays locked).</summary>
    public event Action ReceptionReleaseRefused;

    /// <summary>Stage 3 (OP3): the raise that signs in: the eye within this of the terminal's screen (level), for this long.</summary>
    public const float RaiseSignInMetres = 1.5f, RaiseSignInSeconds = .5f;
    /// <summary>Stage 3 (OP4): Unlock lobby door waits at most this long for the floor check (教程设计's cap; 50 s since CS1, as S3's
    /// charge makes the beat up to about 44 s; a backstop only, the hold still ends with the beat; 游戏视觉 A108).</summary>
    public const float ReleaseHoldCap = 50f;
    float raiseHeldFor, releaseHeldFor;
    bool releaseHeld, floorCheck, raisedSignIn, raiseGate;
    // TW1: the raise in force is the take's own (from TakeLoosePhone), the take has been seen raised, the take's shot still runs.
    bool takeRaise, takeRaiseSeen, takeShotOn;

    /// <summary>Stage 3: the game's raise is how this floor signs in (the raise on, the phone present); the game sets it every frame. While
    /// the sign-in waits for the raise the terminal keeps set 20, so set 21 comes up with the sign-in (its MAIN confirms it).</summary>
    public bool ReceptionRaiseGate => raiseGate;
    public void SetReceptionRaiseGate(bool on)
    {
        if (raiseGate == on) return;
        raiseGate = on;
        ReceptionTerminalRefresh();
    }

    /// <summary>Stage 3: the sign-in waits for the raise (the terminal's unlock, the guard's phone taken, no sign-in yet).</summary>
    public bool ReceptionNeedsRaise => receptionDoors && receptionTerminalUnlock && receptionSignIn && !receptionSignedIn && loosePhone == null;
    /// <summary>Stage 3: the raise's progress toward the sign-in, 0..1 (tools, tests).</summary>
    public float RaiseSignInProgress => Mathf.Clamp01(raiseHeldFor / RaiseSignInSeconds);
    /// <summary>Stage 3: this floor's sign-in was made by the raise.</summary>
    public bool ReceptionRaisedSignIn => raisedSignIn;
    /// <summary>Stage 3: the raise signed in (after ReceptionSignedInSet): the game confirms it on the terminal's screen.</summary>
    public event Action ReceptionRaiseSignedIn;
    /// <summary>TW1: the raise in force is the take's own (from TakeLoosePhone until the phone is down again, or the take is over with
    /// nothing raised): it never signs in.</summary>
    public bool ReceptionTakeRaise => takeRaise;

    /// <summary>
    /// TW1 (教程设计's P2, option B, per run; 12-19): every frame from the game in play, before TickRaiseSignIn: whether the phone is raised
    /// now, and whether the game's own raise of a plain take is still to come (the launch's first plain take raises it on the next
    /// play frame). The take's raise stops being the take's once it has been seen raised and the phone is down again, or when it was
    /// never raised and nothing more is coming (the presented take's shot has closed, or no shot and no game raise): from then any
    /// raise is the player's own.
    /// </summary>
    public void TickTakeRaise(bool raised, bool gameRaiseComing)
    {
        if (!takeRaise) return;
        if (raised)
        {
            takeRaiseSeen = true;
            return;
        }
        if (takeRaiseSeen || !(takeShotOn || gameRaiseComing)) takeRaise = false;
    }
    /// <summary>Stage 3: Unlock lobby door was made with the stair key while the floor check runs; E1 waits for it.</summary>
    public bool ReceptionReleaseHeld => releaseHeld;
    /// <summary>Stage 3: the floor check runs (as the game last set it).</summary>
    public bool ReceptionFloorCheck => floorCheck;
    /// <summary>Stage 3: Unlock lobby door began to wait for the floor check.</summary>
    public event Action ReceptionReleaseHeldSet;
    /// <summary>Stage 3: the held release went through: true by ReleaseHoldCap, false as the check ended.</summary>
    public event Action<bool> ReceptionHoldEnded;
    FrontRoomsTerminalScreen receptionTerminal;
    GameObject receptionMonitor;
    bool memoHooked;

    /// <summary>The reception asks for the sign-in this run (SetReception's signIn): the cabinet opens only from it.</summary>
    public bool ReceptionSignInOn => receptionDoors && receptionSignIn;
    /// <summary>The player signed in at the terminal (or the reception asks for no sign-in).</summary>
    public bool ReceptionSignedIn => receptionDoors && receptionSignedIn;
    /// <summary>The reception's terminal (null with none).</summary>
    public FrontRoomsTerminalScreen ReceptionTerminal => receptionTerminal;
    /// <summary>The sign-in is done (the terminal's pass opened, its unlock, or the tools): raised once a floor.</summary>
    public event Action ReceptionSignedInSet;
    /// <summary>The cabinet was unlocked at the terminal (or by the tools and the fallbacks): it unlatches once no close-up is open, then swings open once seen (the game's UpdateReception).</summary>
    public event Action CabinetUnlocked;
    /// <summary>The cabinet is unlocked (waiting to swing open, or open).</summary>
    public bool CabinetUnlockedNow => KeysInCabinet && (cabinetOpen || cabinetOpenPending);

    /// <summary>This close-up target is the reception's terminal (its READ target).</summary>
    public bool IsReceptionTerminalTarget(FrontRoomsInspectable target) =>
        target != null && receptionTerminal != null && receptionTerminal.ReadTarget == target;

    /// <summary>The content set the terminal shows now (TerminalSetNoHandset or TerminalSetUnlock).</summary>
    public int TerminalSetNow => loosePhone != null || raiseGate && ReceptionNeedsRaise ? TerminalSetNoHandset : TerminalSetUnlock;

    /// <summary>The terminal's screen centre (world), for the aim and the tools; false with no terminal.</summary>
    public bool ReceptionTerminalPoint(out Vector3 position, out Quaternion rotation)
    {
        position = Vector3.zero;
        rotation = Quaternion.identity;
        if (receptionMonitor == null) return false;
        var info = FrontRoomsKitLibrary.GetInfo(TerminalKit);
        var screen = info != null && info.TryAnchor("screen", out var s) ? s : new Vector3(0f, .248f, .19f);
        position = receptionMonitor.transform.TransformPoint(screen);
        rotation = receptionMonitor.transform.rotation;
        return true;
    }

    // A point given like a module marker (metres from the station's south-west corner) in world space.
    Vector3 StationPoint(Vector3 local) =>
        transform.TransformPoint(new Vector3(station.station.x * MapGrid.CellSize + local.x, local.y, station.station.y * MapGrid.CellSize + local.z));

    /// <summary>Tools (the autopilot's walk round the counter): a point given like a module marker, in world space; false with no station.</summary>
    public bool StationPointForTools(Vector3 local, out Vector3 world)
    {
        world = Vector3.zero;
        if (!hasStation) return false;
        world = StationPoint(local);
        return true;
    }

    // SetReception's part: the guard's phone and the terminal on the guard's desk behind the counter, the cabinet held or open, and
    // the first room's lesson closet.
    void ReceptionDeskBegin(bool signIn, bool phoneOnDesk)
    {
        receptionSignIn = signIn && DeskOn;
        receptionSignedIn = !receptionSignIn;
        unlockAtTake = false;
        SpawnLessonCloset();
        if (KeysInCabinet && !receptionSignIn && !cabinetOpen) OpenStationCabinet();
        if (receptionTerminalUnlock && !receptionSignIn) UnlockReceptionAtTerminal();
        if (!DeskOn || stationSet == null) return;
        // The phone first: the terminal's set depends on it.
        if (phoneOnDesk) SpawnLoosePhone();
        var parent = stationSet.transform;
        var turn = transform.rotation * Quaternion.Euler(0f, TerminalSpotYaw, 0f);
        receptionMonitor = FrontRoomsKitLibrary.Spawn(TerminalKit, parent, parent.InverseTransformPoint(StationPoint(TerminalSpotLocal)),
            Quaternion.Inverse(parent.rotation) * turn, null, true, "Reception terminal", false);
        if (receptionMonitor != null && FrontRoomsScreenVideo.AttachDesk(receptionMonitor) != null)
            receptionTerminal = FrontRoomsTerminalScreen.Attach(receptionMonitor, TerminalSetNow);
        ReceptionNoFloorPlan();
        // After the attach: the screen's own surface is a renderer of the set too.
        if (receptionMonitor != null) stationSet.Adopt(receptionMonitor);
        if (receptionTerminal != null)
        {
            FrontRoomsTerminalScreen.MemoRead += OnReceptionMemoRead;
            memoHooked = true;
        }
        else if (receptionSignIn)
        {
            // Never a deadlock: no terminal in this build (no kit, edit mode, tools): the phone's take unlocks (at once with no phone);
            // stage 2: the stair key's take does (the key still first), with the phone in the hand or not.
            if (receptionTerminalUnlock)
            {
                Debug.LogWarning("[FrontRoomsMap] SetReception: no terminal at the desk; the stair key's take unlocks E1.");
                KeyTaken += OnDeskKeyTaken;
                deskKeyHooked = true;
                if (HoldsKeyKind(FrontRoomsKeyKind.Stair)) ReleaseAtTerminal(true);
                return;
            }
            Debug.LogWarning("[FrontRoomsMap] SetReception: no terminal at the desk; the guard's phone's take unlocks the cabinet.");
            unlockAtTake = true;
            if (loosePhone == null) UnlockCabinet();
        }
    }

    // The terminal's content set follows the desk (TerminalSetNow), never while it is read (its close-up keeps its machine).
    void ReceptionTerminalRefresh()
    {
        if (receptionMonitor == null || receptionTerminal == null || receptionTerminal.Reading) return;
        var want = TerminalSetNow;
        if (receptionTerminal.ContentKey != want) receptionTerminal = FrontRoomsTerminalScreen.Attach(receptionMonitor, want) ?? receptionTerminal;
        ReceptionNoFloorPlan();
    }

    // 教程设计's R1 (12-09): the reception's VISITOR REGISTER never offers FLOOR PLAN (游戏视觉's N5 page, which the office terminals
    // offer): the placard's forced read (D1) and the phone's map filling at it (R7) stay the reception's beat, and seven items would
    // bury Unlock key cabinet, Red's step, in the one menu a first-timer must use. After every Attach, whatever its set.
    void ReceptionNoFloorPlan()
    {
        if (receptionTerminal != null) receptionTerminal.OffersFloorPlan = false;
    }

    // The terminal's static MemoRead hook goes (ForgetReception, and the map's OnDestroy: a scene reload or a discarded prebuilt slot
    // destroys the map without ForgetStation).
    void ReceptionDeskUnhook()
    {
        if (memoHooked) FrontRoomsTerminalScreen.MemoRead -= OnReceptionMemoRead;
        memoHooked = false;
    }

    // ForgetReception's part.
    void ReceptionDeskForget()
    {
        ReceptionDeskUnhook();
        if (deskKeyHooked) KeyTaken -= OnDeskKeyTaken;
        deskKeyHooked = false;
        if (lessonCloset != null) Kill(lessonCloset);
        lessonCloset = null;
        receptionSignIn = receptionSignedIn = unlockAtTake = false;
        raiseHeldFor = releaseHeldFor = 0f;
        releaseHeld = floorCheck = raisedSignIn = raiseGate = false;
        takeRaise = takeRaiseSeen = takeShotOn = false;
        receptionTerminal = null;
        if (receptionMonitor != null) Kill(receptionMonitor);
        receptionMonitor = null;
        if (loosePhone != null) Kill(loosePhone);
        loosePhone = null;
        deskAim = DeskTarget.None;
    }

    void OnReceptionMemoRead(FrontRoomsTerminalScreen screen, int memo)
    {
        if (screen == null || screen != receptionTerminal || screen.ContentKey != TerminalSetUnlock) return;
        if (memo == TerminalSignInMemo) SignIn();
        else if (memo == TerminalUnlockMemo)
        {
            if (receptionTerminalUnlock) ReleaseAtTerminal(false);
            else UnlockCabinet();
        }
    }

    // Stage 2's Unlock lobby door, with the guard's phone in the hand: signed in as well; E1 unlocks only with the stair key in the hand
    // (Red 12-19 「有钥匙才放行第一扇门，可以」), else ReceptionReleaseRefused. Forced (no terminal: the stair key's take): no phone or key asked.
    bool ReleaseAtTerminal(bool force)
    {
        if (!receptionDoors || !receptionTerminalUnlock || receptionUnlocked || !receptionSignIn) return false;
        if (!force && loosePhone != null) return false;
        if (loosePhone == null) SignIn();
        if (!force && !HoldsKeyKind(FrontRoomsKeyKind.Stair))
        {
            ReceptionReleaseRefused?.Invoke();
            return false;
        }
        // Stage 3 (OP4): while the floor check runs the release waits (SetReceptionFloorCheck lets it go); forced, never.
        if (!force && floorCheck)
        {
            if (!releaseHeld)
            {
                releaseHeld = true;
                releaseHeldFor = 0f;
                ReceptionReleaseHeldSet?.Invoke();
            }
            return true;
        }
        releaseHeld = false;
        return UnlockReceptionAtTerminal();
    }

    /// <summary>
    /// Stage 3 (OP3), every frame from the game in play: the phone raised with the eye within RaiseSignInMetres of the terminal's screen
    /// (level distance) and on the guard's side, for RaiseSignInSeconds in a row, signs in (SignIn: ReceptionSignedInSet, then
    /// ReceptionRaiseSignedIn). A raise of the take's own (ReceptionTakeRaise, TW1) never counts. Anything else starts the count
    /// again. True on the frame it signs in.
    /// </summary>
    public bool TickRaiseSignIn(bool raised, Vector3 eye, float dt)
    {
        if (!ReceptionNeedsRaise || !raised || takeRaise || !RaiseReaches(eye))
        {
            raiseHeldFor = 0f;
            return false;
        }
        raiseHeldFor += Mathf.Max(0f, dt);
        if (raiseHeldFor < RaiseSignInSeconds) return false;
        raiseHeldFor = 0f;
        SignIn();
        if (!receptionSignedIn) return false;
        raisedSignIn = true;
        ReceptionRaiseSignedIn?.Invoke();
        return true;
    }

    /// <summary>Stage 3: a phone raised at this eye reaches the reader: the terminal's screen within RaiseSignInMetres (level), the guard's side.</summary>
    public bool RaiseReaches(Vector3 eye)
    {
        if (!ReceptionTerminalPoint(out var screen, out _) || !OnGuardSide(eye)) return false;
        var d = eye - screen;
        d.y = 0f;
        return d.sqrMagnitude <= RaiseSignInMetres * RaiseSignInMetres;
    }

    /// <summary>
    /// Stage 3 (OP4), every frame from the game: whether the floor check runs (the set piece's beat plays). A held release goes through
    /// as it stops, or ReleaseHoldCap after Unlock lobby door was made (ReceptionHoldEnded); dropped if E1 was unlocked another way.
    /// </summary>
    public void SetReceptionFloorCheck(bool running, float dt)
    {
        floorCheck = running;
        if (!releaseHeld) return;
        if (receptionUnlocked)
        {
            releaseHeld = false;
            releaseHeldFor = 0f;
            return;
        }
        releaseHeldFor += Mathf.Max(0f, dt);
        var byCap = releaseHeldFor >= ReleaseHoldCap;
        if (running && !byCap) return;
        releaseHeld = false;
        releaseHeldFor = 0f;
        UnlockReceptionAtTerminal();
        ReceptionHoldEnded?.Invoke(running);
    }

    // Stage 2 with no terminal in the build: the stair key's take unlocks E1.
    void OnDeskKeyTaken(GridCoord zone)
    {
        if (KeyKindOf(zone) == FrontRoomsKeyKind.Stair) ReleaseAtTerminal(true);
    }

    /// <summary>
    /// Stage 2's Unlock lobby door as the terminal's memo would make it (the autopilot, the bots and the tests; the harness never opens
    /// the close-up): signed in, and E1 unlocked with the stair key in the hand (<paramref name="needKey"/> false: without it, the
    /// tools' path). The guard's phone must be in the hand. False when refused, made already, or not stage 2.
    /// </summary>
    public bool ReleaseReceptionForTools(bool needKey = true)
    {
        if (loosePhone != null) return false;
        return ReleaseAtTerminal(!needKey);
    }

    // The sign-in (the visitor's pass), with the guard's phone in the hand: the terminal registers it. The cabinet stays locked.
    void SignIn()
    {
        if (!receptionDoors || receptionSignedIn || loosePhone != null) return;
        receptionSignedIn = true;
        ReceptionSignedInSet?.Invoke();
        // Stage 3: set 21 comes up with the sign-in while the raise gate kept set 20 (never while the terminal is read).
        ReceptionTerminalRefresh();
    }

    // The unlock (Unlock key cabinet), with the guard's phone in the hand: signed in as well; the cabinet waits to unlatch and swing
    // open (the game: once no close-up is open, then once seen). False when it cannot be made or is made already.
    bool UnlockCabinet()
    {
        if (!receptionDoors || !receptionSignIn || loosePhone != null || !KeysInCabinet || cabinetOpen || cabinetOpenPending) return false;
        SignIn();
        cabinetOpenPending = true;
        CabinetUnlocked?.Invoke();
        return true;
    }

    /// <summary>The sign-in as the pass would make it (tools; the harness never opens the terminal's close-up). The guard's phone must be
    /// in the hand (else false and nothing happens). The cabinet stays locked.</summary>
    public bool SignInForTools()
    {
        if (!receptionDoors || receptionSignedIn || loosePhone != null) return false;
        SignIn();
        return true;
    }

    /// <summary>
    /// The unlock as Unlock key cabinet would make it (the autopilot, the bots and the tests; the game's fallbacks: the terminal used
    /// long without it, no readable terminal). The guard's phone must be in the hand (else false and nothing happens). The cabinet
    /// still waits for the game's frame (CabinetOpenPending); OpenStationCabinet opens it at once.
    /// </summary>
    public bool UnlockCabinetForTools() => UnlockCabinet();

    // ---------- The first room's lesson closet (Red 2026-12-18 round) ----------

    /// <summary>
    /// Where the reception's lesson closet stands (Red's 12-18 round: ~/FrontRoomsMapWork/notes/floor1_start_group_plan.md section 11;
    /// 教程设计's S3, 躲藏's MarkLesson; TW8 on Red's D1, 2026-12-19 「全部按推荐」: in every layout inside the warden's sight strip): the
    /// middle of its front at floor height, station metres like a module marker, its doors toward the set piece's glass. So a player at
    /// its door is in the warden's view through the pane (SetPieceSightClear from the 13.5 m stand) unless hidden, and a hider looks
    /// down the hall through the louvres. The pane in the west wall's row 2: against the east wall at the end of the security counter
    /// (Red 2026-12-20, from pictures of six places: 「第 2 种，靠东墙」), 40 mm off the wall for its crash rail, as far north as its stand
    /// point clears the counter's face, so that the far phone is in the hidden eye's sight; it fills the counter's east gap, and the way
    /// behind the desk is round the counter's west end. Row 3: the riser and the stair key are in that strip's east end, so it stands free
    /// (its back is finished), its front 4.3 m in from the glass, its back 0.2 m clear of the placard's read stand, and at z 11.0, half a
    /// metre north of the pane's middle, so that it does not stand between the stair key's plate and the pane (z 10.5 hid the pane). The pane in
    /// the east wall's row 1: against the west wall in row 1, where E2's edge is a wall (one door). Each keeps its 1.0 x 2.1 x 0.7 m, its
    /// door's swing and its stand point (1.0 m out, a station cell, never the start area) clear of the module's props (MIT ReceptionLessonSight),
    /// and stands off the door's axis and the TV's push-in (by its place; no test looks at those two).
    /// </summary>
    public static readonly Vector3 LessonClosetRow2Local = new Vector3(11.18f, 0f, 7.06f), LessonClosetRow3Local = new Vector3(4.3f, 0f, 11f),
        LessonClosetWestLocal = new Vector3(.8f, 0f, 4.5f);

    /// <summary>
    /// The lesson closet's place for a gallery (StartGroupLayout's gallerySide and galleryRow): its point (station metres) and the way its
    /// doors face (station axes). False: no closet (the pane east with two doors, or a gallery with no place here). Pure:
    /// SpawnLessonCloset and MIT ReceptionLessonSight ask it.
    /// </summary>
    public static bool LessonClosetPlace(int gallerySide, int galleryRow, bool oneDoor, out Vector3 local, out Vector3 facing)
    {
        local = Vector3.zero;
        facing = Vector3.forward;
        if (gallerySide < 0 && (galleryRow == 2 || galleryRow == 3))
        {
            local = galleryRow == 2 ? LessonClosetRow2Local : LessonClosetRow3Local;
            facing = Vector3.left;
            return true;
        }
        if (gallerySide > 0 && galleryRow == 1 && oneDoor)
        {
            local = LessonClosetWestLocal;
            facing = Vector3.right;
            return true;
        }
        return false;
    }

    GameObject lessonCloset;

    /// <summary>The reception's lesson closet (null with none: no gallery, a floor station, or a gallery LessonClosetPlace has no place for).</summary>
    public FrontRoomsHideCloset LessonCloset => lessonCloset != null ? lessonCloset.GetComponent<FrontRoomsHideCloset>() : null;

    // One built closet (游戏视觉's FrontRoomsHideDress.Closet, its pose the front middle facing out), marked a lesson spot (躲藏's
    // FrontRoomsHideSpots.MarkLesson: a hide spot wherever it stands, read within 0.5 s), in the station set so it shows and hides with it.
    void SpawnLessonCloset()
    {
        if (lessonCloset != null || stationSet == null || !hasStation || station.floorStation || !station.HasGallery) return;
        if (!LessonClosetPlace(station.gallerySide, station.galleryRow, receptionOneDoor, out var local, out var facing)) return;
        var closet = FrontRoomsHideDress.Closet(stationSet.transform, new Pose(StationPoint(local), Quaternion.LookRotation(transform.rotation * facing, Vector3.up)));
        if (closet == null) return;
        closet.gameObject.name = "Reception lesson closet";
        lessonCloset = closet.gameObject;
        stationSet.Adopt(lessonCloset);
        FrontRoomsHideSpots.MarkLesson(closet);
    }

    // ---------- The guard's phone (floor 1) ----------

    /// <summary>
    /// Where the last guard's phone lies: on the guard's desk behind the counter (游戏视觉's Kit_OfficeDesk, Red 2026-12-09 13:52 in
    /// 教程设计's chat: "这里应该换一张新桌子，然后把键盘和鼠标等都fit到上面"), beside the keyboard's left end as the guard sits (Red 12-09, via
    /// 教程设计: "放电脑旁边"), in the spot 游戏视觉 left clear for it (x 10.71-10.78, z 8.32-8.52), face up, its top toward the terminal
    /// (so it reads upright from the guard's side, where its reader stands): Kit_Phone_Handset's base end at this point, 46 mm in from
    /// the desk's front edge (z 8.563). The autopilot takes it from the terminal's stand (AutoPhoneStand: a phone on the guard's side).
    /// </summary>
    public static readonly Vector3 LoosePhoneSpotLocal = new Vector3(10.7435f, .74f, 8.517f);

    /// <summary>
    /// Which way the phone's top points as it lies face up (station degrees, 0 = north): away from its reader, so its face reads
    /// upright to them: 180 (south, toward the terminal) on the guard's desk, read from the north; 0 when it lay on the visitor's
    /// ledge (read from the south), before 游戏视觉's new desk.
    /// </summary>
    public const float LoosePhoneTopYaw = 180f;
    public const string LoosePhoneKit = "Kit_Phone_Handset";
    /// <summary>The handset's back lies this far behind its origin (Kit_Phone_Handset: z -0.023 .. 0.015).</summary>
    const float LoosePhoneBack = .023f;
    /// <summary>The aim's point on the phone: halfway along it (it is 0.198 m long).</summary>
    const float LoosePhoneMid = .1f;

    GameObject loosePhone;

    // The aim's point on the guard's phone, from its transform (never cached: the prebuilt slot is moved at Space, Rebase).
    Vector3 LoosePhoneAimPoint => loosePhone != null ? loosePhone.transform.TransformPoint(new Vector3(0f, LoosePhoneMid, 0f)) : Vector3.zero;

    /// <summary>The guard's phone still lies on the guard's desk (the run's phone is not taken yet).</summary>
    public bool LoosePhoneWaiting => loosePhone != null;

    /// <summary>Where the guard's phone lies (the aim's point, halfway along it); false once it is taken or with none.</summary>
    public bool LoosePhonePoint(out Vector3 position)
    {
        position = LoosePhoneAimPoint;
        return loosePhone != null;
    }

    /// <summary>The guard's phone was taken off the guard's desk, at its point, and whether LoosePhonePresenter shows it (after
    /// FrontRoomsPhoneLink.ReleaseIssue: the phone is there).</summary>
    public event Action<Vector3, bool> LoosePhoneTaken;

    /// <summary>
    /// Who shows the guard's phone at its take (教程设计's R2, research/tutorial/10_proposal.md §3b: 游戏视觉's hand-off
    /// close-up with its card, built like the charging set's, FrontRoomsPhoneSetShot; its prompt row offers the phone's raise as a
    /// plan's PH3 row does). The PhoneSetPresenter grammar: called at the take, after the issue is released, with the phone's object
    /// (moved under the map) and what to call once that close-up has shut (once, also when the shot is cut short). True: the shot
    /// takes it over (shows it, then destroys it). False, or no presenter: the plain take, the object goes at once. Every take:
    /// the presenter tells the launch's first itself (游戏视觉's phone take shot, structures_assets/phone_take_shot/map_ask.md L2).
    /// </summary>
    public Func<Transform, Action, bool> LoosePhonePresenter { get; set; }

    /// <summary>The presented take's close-up has shut (LoosePhonePresenter's call back).</summary>
    public event Action LoosePhoneShotClosed;

    void SpawnLoosePhone()
    {
        if (stationSet == null) return;
        var parent = stationSet.transform;
        var at = StationPoint(LoosePhoneSpotLocal) + transform.up * LoosePhoneBack;
        // Face up (its +Z to the sky), its top (+Y) toward LoosePhoneTopYaw: away from its reader.
        var turn = transform.rotation * Quaternion.LookRotation(Vector3.up, Quaternion.Euler(0f, LoosePhoneTopYaw, 0f) * Vector3.forward);
        loosePhone = FrontRoomsKitLibrary.Spawn(LoosePhoneKit, parent, parent.InverseTransformPoint(at), Quaternion.Inverse(parent.rotation) * turn, null, false, "Guard's phone", false);
        if (loosePhone == null)
        {
            // No model (tools, edit mode): an empty marks the spot, so the take still works.
            loosePhone = new GameObject("Guard's phone");
            loosePhone.transform.SetParent(parent, false);
            loosePhone.transform.SetPositionAndRotation(at, turn);
        }
        else stationSet.Adopt(loosePhone);
    }

    /// <summary>
    /// The guard's phone leaves the guard's desk: the model goes, the phone's issue is released (FrontRoomsPhoneLink.ReleaseIssue: the
    /// phone's host is made now) and LoosePhoneTaken is raised. False when it is not there. Tools may call it (the autopilot's take).
    /// </summary>
    public bool TakeLoosePhone()
    {
        if (loosePhone == null) return false;
        var at = LoosePhoneAimPoint;
        var phone = loosePhone;
        loosePhone = null;
        deskAim = DeskTarget.None;
        // TW1: the raise from here on is the take's own until the phone is down again (TickTakeRaise).
        takeRaise = true;
        takeRaiseSeen = takeShotOn = false;
        FrontRoomsPhoneLink.ReleaseIssue();
        var presented = false;
        if (LoosePhonePresenter != null && phone.GetComponentInChildren<Renderer>(true) != null)
        {
            var shut = false;
            Action closed = () =>
            {
                if (shut || this == null) return;
                shut = true;
                takeShotOn = false;
                LoosePhoneShotClosed?.Invoke();
            };
            // Under the map before the shot sees it (a close-up keeps the parent it finds): it never goes with the station's room.
            phone.transform.SetParent(transform, true);
            // TW1: set before the call, so a closed() made inside it still clears it.
            takeShotOn = true;
            presented = LoosePhonePresenter(phone.transform, closed);
            if (!presented) takeShotOn = false;
        }
        if (!presented) Kill(phone);
        // The phone is in the hand: the terminal works now (with no terminal the take unlocks), and its set follows.
        if (unlockAtTake) UnlockCabinet();
        // Stage 2: the sign-in waits for the terminal (memo 0, or Unlock lobby door), as before.
        ReceptionTerminalRefresh();
        LoosePhoneTaken?.Invoke(at, presented);
        return true;
    }

    // ---------- The desk's targets: the shut cabinet and the guard's phone (one proxy, as the phone's targets) ----------

    /// <summary>What DeskTargetOnRay found: the shut cabinet (its refusal) or the guard's phone (its take).</summary>
    public enum DeskTarget { None, Cabinet, LoosePhone }

    /// <summary>The phone lies this far off the look ray at most to be aimed (it is small, and other things lie on and behind the counter).</summary>
    const float LoosePhoneRayOff = .12f;
    /// <summary>The shut cabinet's face is aimed within this of the look ray (it is 0.36 x 0.46 m).</summary>
    const float CabinetRayOff = .22f;

    BoxCollider deskProxy;
    DeskTarget deskAim;
    Vector3 deskAimPoint;

    /// <summary>The target DeskTargetOnRay found last.</summary>
    public DeskTarget DeskAim => deskAim;

    /// <summary>
    /// The desk target's own object while it is the aim (the guard's phone, or the shut key cabinet), else null. The aim itself is a
    /// trigger proxy with no renderer, so 交互设计's H1 interact cue (FrontRoomsInteractCue, Red 12-09) lifts this instead.
    /// </summary>
    public GameObject DeskAimObject => deskAim == DeskTarget.LoosePhone ? loosePhone : deskAim == DeskTarget.Cabinet ? cabinetShut : null;

    /// <summary>The collider the game aims for a desk target (never enabled).</summary>
    public bool IsDeskTarget(Collider c) => c != null && deskProxy != null && c == deskProxy;

    /// <summary>
    /// The desk's target on the look ray, or null: the guard's phone while it lies on the guard's desk, else the shut cabinet while the
    /// sign-in has not opened it. The game asks only when nothing else holds the aim and the phone is not raised.
    /// </summary>
    public Collider DeskTargetOnRay(Ray ray, float reach, Transform self)
    {
        deskAim = DeskTarget.None;
        if (!receptionDoors) return null;
        var eye = ray.origin;
        var dir = ray.direction.sqrMagnitude > 1e-8f ? ray.direction.normalized : Vector3.forward;
        var phoneAt = LoosePhoneAimPoint;
        if (loosePhone != null && FrontRoomsPhoneDocks.Better(eye, dir, reach, phoneAt, Vector3.zero, LoosePhoneRayOff, out _)
            && FrontRoomsPhoneDocks.Clear(eye, phoneAt + Vector3.up * .03f, self))
        {
            deskAim = DeskTarget.LoosePhone;
            deskAimPoint = phoneAt;
        }
        else if (receptionSignIn && CabinetShutNow && !cabinetOpenPending)
        {
            var face = CabinetFacePoint();
            var normal = cabinetShut != null ? cabinetShut.transform.forward : Vector3.zero;
            if (FrontRoomsPhoneDocks.Better(eye, dir, reach, face, normal, CabinetRayOff, out _) && FrontRoomsPhoneDocks.Clear(eye, face + normal * .05f, self))
            {
                deskAim = DeskTarget.Cabinet;
                deskAimPoint = face;
            }
        }
        if (deskAim == DeskTarget.None) return null;
        if (deskProxy == null)
        {
            var go = new GameObject("Desk target");
            go.transform.SetParent(transform, false);
            deskProxy = go.AddComponent<BoxCollider>();
            deskProxy.size = new Vector3(.1f, .1f, .1f);
            deskProxy.isTrigger = true;
            deskProxy.enabled = false;
        }
        deskProxy.transform.position = deskAimPoint;
        return deskProxy;
    }

    string DeskDescribe()
    {
        switch (deskAim)
        {
            case DeskTarget.LoosePhone: return PhoneGrabPrompt;
            case DeskTarget.Cabinet: return CabinetLockedPrompt;
            default: return null;
        }
    }

    // The take shows the USE look ("Take" on touch); the cabinet's refusal draws the dot and its words alone (no key opens it).
    AimKind DeskKind() => deskAim == DeskTarget.LoosePhone ? AimKind.TakeKey : AimKind.None;

    UseResult DeskUse()
    {
        var target = deskAim;
        var at = deskAimPoint;
        if (target == DeskTarget.LoosePhone) TakeLoosePhone();
        else if (target == DeskTarget.Cabinet) CabinetTried?.Invoke(at);
        return UseResult.None;
    }
}
