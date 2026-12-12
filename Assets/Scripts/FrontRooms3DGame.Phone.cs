using System;
using System.Collections.Generic;
using System.Globalization;
using System.Text;
using FrontRooms.Map;
using UnityEngine;

/// <summary>
/// The player phone, the game's side of 关卡设计's part (2026-12-03; system_design/player_phone.md A64-A75; 交互设计's
/// research/interaction/phone/CONTRACT.md sec. 4; 叙事设计's research/narrative/97_player_phone.md sec. 4-6; 教程设计's
/// research/tutorial/40_phone_teaching.md PH1-PH10; research/outlets/10_spec.md sec. 10; MAP_GENERATION.md "The player phone on
/// the map"). Everything goes through FrontRoomsPhoneLink and does nothing until the phone is there (FrontRoomsPhoneLink.Present):
/// - the reading pause (A67): the reader may open only while the player stands still (ReaderMayOpen, set every frame); while it is
///   open the world holds as for a reading close-up (timeScale 0, doors, the Relay and the run's clocks; a flag inside Playing, no
///   new Phase), Esc is the reader's, and ReaderHoldingNow / ReaderHolding tell the screens, the key HUD and the sound layer;
/// - the hands: while the phone is raised the walk is the slow gait (no run) and nothing in the world is aimed or prompted;
///   lowered, the docked phone, the charging set or an outlet takes the aim when nothing else has it (FrontRoomsMapWorld.Phone.cs);
/// - the phone's map: the room the player is in at room level (EnterRoom, with its cells on the first entry and again when its
///   layout changed), marks for things seen (the station, stepped into or shown by a plan drawn to scale, the EXIT, the stair
///   door the floor began at, locked doors tried, the rooms memos were read in), plans stored at the read count (5 s of close-up in all, or the reception gate's read; a lost sheet already once it is seen, PhoneStoreSeenSheet) and filed
///   with their notes when the close-up shuts, the charger card filed once it is read (the set's close-up shut, or the plain take),
///   the conditions that strike notes (a stair key taken, a stair door gone through, a dock), and whether the phone's room is
///   dark by its lamps' modes (信息设计's A/B look);
/// - PH3: a stored plan's close-up offers the phone's input in its prompt row (TAB  ·  PHONE, a pad's RB  ·  PHONE; on touch the
///   touch layer's PHONE chip), and that input shuts the close-up and raises the phone on this floor's map (RaiseOnMap);
/// - the three noises (A70): the dock's click and the low-battery beep into Attention and path hearing, the hum into hearing;
/// - captions clear the raised phone (they rise above its body with its lift) and wait, hidden, while the reader holds;
/// - the five phone events (97 sec. 6): hosted on their rooms, fired through PlayEvent;
/// - playtest rows (PH10): Event("phone", ...).
/// Nothing here reads the Relay for the phone (rule 11): the noises go out to it, nothing comes back.
/// </summary>
public sealed partial class FrontRooms3DGame
{
    /// <summary>True while the phone's reader holds the world (A67): screens, the key HUD and the sound layer hold as for a close-up.</summary>
    public static bool ReaderHoldingNow { get; private set; }
    /// <summary>The reading pause starts (true) or ends (false).</summary>
    public static event Action<bool> ReaderHolding;
    /// <summary>
    /// PH3: the close-up open now offers the phone's input, its plan being on the phone (stored on this floor) and the phone alive.
    /// The prompt row names the input then, and the touch layer shows its PHONE chip (交互设计), whose press arrives as
    /// FrameSnapshot.PhoneDown and raises the phone on this floor's map. Worked out every frame of a map run (UpdatePhonePlans).
    /// </summary>
    public static bool PhoneChipOffered { get; private set; }

    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.SubsystemRegistration)]
    static void ResetPhoneStatics() => PhoneChipOffered = false;

    /// <summary>The EXIT is marked once the player saw it: in view, within this many metres, in clear line of sight.</summary>
    const float PhoneExitSightMetres = 18f;

    bool phoneRun, phoneReaderHold, timeFrozenByReader;
    float phoneStill, phoneHum, phoneSightAt, phoneDockedAt, phoneSetTakenAt;
    readonly List<GridCoord> phoneCells = new List<GridCoord>(64);
    readonly Dictionary<GridCoord, int> phoneRoomStamps = new Dictionary<GridCoord, int>();
    GridCoord phoneCell, phoneRoom, phoneEntryRoom, phoneE1At, phoneE3At;
    bool phoneHasCell, phoneInRoom, phoneEntrySet, phoneRoomHasStairDoor;
    string phoneRoomName;
    readonly HashSet<GridCoord> phoneLockedMarks = new HashSet<GridCoord>();
    bool phoneExitMarked, phoneStationMarked;
    readonly Dictionary<string, float> phonePlanOpen = new Dictionary<string, float>();
    readonly HashSet<string> phonePlanStored = new HashSet<string>();
    readonly HashSet<string> phonePlanFiled = new HashSet<string>();
    string phoneReadId;
    float phoneReadAge;
    FrontRoomsInspectable phoneReadTarget;
    // The plan close-up open now: its kind and document key, worked out once a close-up (null: no plan the phone stores).
    string phoneReadKind, phoneReadKey;
    // PH3's prompt row (PhoneChipOffered): how long the close-up's hint row has been quiet, the line's fade, and its words,
    // made again only when the device in use or the language changes.
    float phoneChipQuiet, phoneChipAlpha;
    string phoneChipWords;
    int phoneChipDevice = -1;
    FrontRoomsLanguage.Language phoneChipLanguage;
    bool phoneStoredOnce, phoneRaisedAfterStore, phoneDockedOnce, phoneNotesSeen, phoneDocsSeen;
    readonly bool[] phoneEventFired = new bool[5];
    bool phoneFloorEvent, phoneE1Room, phoneE1Armed, phoneE1Gone, phoneE3Room;
    int phoneE1Floor;
    // 信息设计's A/B look (PHONE_SCREEN_SPEC.md sec. 2.2): the cells of the room the phone is in (the player's, or its dock's while
    // docked), the darkness last told, and the re-read clock.
    readonly List<GridCoord> phoneDarkCells = new List<GridCoord>(64);
    bool phoneDark, phoneDarkSent;
    float phoneDarkAt;
    string phoneScreen = "Map";

    // 叙事设计's charger card (97 sec. 5, signed, 1190eab3: item 4 as re-signed 12-03 for 教程设计's R6; proposed transcript id
    // paper_charger_card). The catalog's copy wins once it is registered. Item 2 names the cradle's two lamps (97 sec. 5, "Lamps"):
    // 游戏视觉's red and green lamps are built (FrontRoomsPhoneCharger, LANDINGS 12-03 22:58). Item 4's four no-break spaces (97
    // sec. 3.4 and 5, c3f6aee4, 12-04) keep each number with its unit on the phone's reader. Every line is also the key of
    // 设置菜单's nine language rows, which T matches exactly, so a line changes here only with its rows.
    const string ChargerCardTranscript = "paper_charger_card";
    static readonly string[] ChargerCard =
    {
        "HALVERSON VISITOR · CHARGER",
        "1 Charge in the cradle at any wall outlet.",
        "2 Red lamp: fast, to about three quarters. Green lamp: slow, to full.",
        "3 Lift the VISITOR out at any time. It cannot be used in the cradle.",
        "4 IN QUIET PLACES: the cradle's click and the charger's hum carry about 10\u00a0ft (3\u00a0m), the low-battery tone about 20\u00a0ft (6\u00a0m). Nothing else on the VISITOR carries.",
    };

    // ---------- The run ----------

    /// <summary>After MapRunStarted (the phone and its binding are up by then).</summary>
    void PhoneRunBegin()
    {
        PhoneRunOff();
        if (map == null) return;
        phoneRun = true;
        map.PhoneTargetUsed += OnPhoneTargetUsed;
        map.PhoneSetCardRead += OnPhoneSetCardRead;
        map.ReceptionPlanReadSet += OnPhoneReceptionRead;
        map.StationKeyTaken += OnPhoneStairKeyTaken;
        map.DoorLocked += OnPhoneDoorLocked;
        FrontRoomsPhoneLink.PhoneDocked += OnPhoneDocked;
        FrontRoomsPhoneLink.PhoneUndocked += OnPhoneUndocked;
        FrontRoomsPhoneLink.PhoneLowWarning += OnPhoneLowWarning;
        FrontRoomsPhoneLink.PhoneDied += OnPhoneDied;
        FrontRoomsPhoneLink.PhoneRaiseStarted += OnPhoneRaiseStarted;
        FrontRoomsPhoneLink.PhoneSegmentLost += OnPhoneSegmentLost;
        FrontRoomsPhoneLink.PhoneChargeFull += OnPhoneChargeFull;
        FrontRoomsPhoneLink.PhoneReaderChanged += OnPhoneReaderChanged;
        FrontRoomsPhoneLink.PhoneScreenChanged += OnPhoneScreenChanged;
        FrontRoomsPhoneLink.PhoneFiled += OnPhoneFiled;
        Array.Clear(phoneEventFired, 0, phoneEventFired.Length);
        phoneE1Room = phoneE1Armed = phoneE1Gone = false;
        phoneStoredOnce = phoneRaisedAfterStore = phoneDockedOnce = phoneNotesSeen = phoneDocsSeen = false;
        phoneScreen = "Map";
        phoneDarkSent = false;
        PhoneFloorReset();
        Event("phone", FrontRoomsPhoneLink.Present
            ? "run: the phone is here, " + Pct(FrontRoomsPhoneLink.Charge01) + " charge, no charger"
            : FrontRoomsPhoneLink.IssueHeld ? "run: the guard's phone lies on the reception's guard desk; no phone until it is taken"
            : "run: no phone in this build (the map side waits for FrontRoomsPhoneLink.Phone)");
    }

    /// <summary>After FloorChanged: the last floor's stair door was gone through; a new floor's rooms, marks and plans.</summary>
    void PhoneFloorBegin()
    {
        if (!phoneRun) return;
        // 97 sec. 4.2: the player went through floor n's stair door (left by its EXIT); n is the map's floor (LEVEL 0 = 1).
        if (floor >= 2) FrontRoomsPhoneLink.Happen("stairdoor:" + (floor - 1).ToString(CultureInfo.InvariantCulture));
        // 97 sec. 6: leaving a floor disarms its event; E1 belongs to the floor of the run's first dock.
        if (phoneE1Room && phoneE1Floor != floor && !phoneEventFired[0]) phoneE1Gone = true;
        PhoneFloorReset();
        // The stair door the floor began through: seen by everyone who walks out of the stairwell (floors 2 and on).
        if (map != null && map.PhoneStairDoorCell(out var door)) FrontRoomsPhoneLink.AddMark(floor, FrontRoomsPhoneLink.Mark.StairDoor, door);
    }

    void PhoneFloorReset()
    {
        phoneRoomStamps.Clear();
        phoneHasCell = phoneInRoom = phoneEntrySet = phoneRoomHasStairDoor = false;
        phoneRoomName = null;
        phoneLockedMarks.Clear();
        phoneExitMarked = phoneStationMarked = false;
        phonePlanOpen.Clear();
        phonePlanStored.Clear();
        phonePlanFiled.Clear();
        phoneReadId = null;
        phoneReadTarget = null;
        phoneReadAge = 0f;
        phoneReadKind = phoneReadKey = null;
        PhoneChipOffered = false;
        phoneChipQuiet = phoneChipAlpha = 0f;
        phoneFloorEvent = phoneE3Room = false;
        phoneHum = FrontRoomsPhoneLink.HumEverySeconds;
        phoneSightAt = 0f;
        phoneDarkCells.Clear();
        phoneDarkAt = 0f;
    }

    /// <summary>The run ends (OnDestroy) or starts again: the hold let go, every hook removed.</summary>
    void PhoneRunOff()
    {
        PhoneChipOffered = false;
        if (timeFrozenByReader) Time.timeScale = 1f;
        timeFrozenByReader = false;
        phoneReaderHold = false;
        phoneStill = 0f;
        if (ReaderHoldingNow)
        {
            ReaderHoldingNow = false;
            ReaderHolding?.Invoke(false);
        }
        FrontRoomsPhoneLink.SetReaderMayOpen(false);
        if (!phoneRun) return;
        phoneRun = false;
        if (map != null)
        {
            map.PhoneTargetUsed -= OnPhoneTargetUsed;
            map.PhoneSetCardRead -= OnPhoneSetCardRead;
            map.ReceptionPlanReadSet -= OnPhoneReceptionRead;
            map.StationKeyTaken -= OnPhoneStairKeyTaken;
            map.DoorLocked -= OnPhoneDoorLocked;
        }
        FrontRoomsPhoneLink.PhoneDocked -= OnPhoneDocked;
        FrontRoomsPhoneLink.PhoneUndocked -= OnPhoneUndocked;
        FrontRoomsPhoneLink.PhoneLowWarning -= OnPhoneLowWarning;
        FrontRoomsPhoneLink.PhoneDied -= OnPhoneDied;
        FrontRoomsPhoneLink.PhoneRaiseStarted -= OnPhoneRaiseStarted;
        FrontRoomsPhoneLink.PhoneSegmentLost -= OnPhoneSegmentLost;
        FrontRoomsPhoneLink.PhoneChargeFull -= OnPhoneChargeFull;
        FrontRoomsPhoneLink.PhoneReaderChanged -= OnPhoneReaderChanged;
        FrontRoomsPhoneLink.PhoneScreenChanged -= OnPhoneScreenChanged;
        FrontRoomsPhoneLink.PhoneFiled -= OnPhoneFiled;
    }

    // ---------- The reading pause (A67; CONTRACT sec. 4) ----------

    /// <summary>
    /// Every frame, before map play: whether the reader may open (standing still in play), and the world held while it is open.
    /// The hold is the reading close-up's (timeScale 0, the doors, the Relay and the run's clocks: UpdateMapPlay is skipped), kept
    /// as a flag inside Playing. A pause over it (Esc is the reader's; a lost focus still pauses) lets the clock go as any pause
    /// from play does, and a resume holds it again while the reader is still open.
    /// </summary>
    void UpdatePhoneReaderHold()
    {
        var may = false;
        if (phase == Phase.Playing && mapPlay && playerBody != null && floorSwap == FloorSwap.None && climbTime < 0f && (rig == null || !rig.InShot))
        {
            var v = playerBody.velocity;
            v.y = 0f;
            if (phoneReaderHold || (v.magnitude < FrontRoomsPhoneLink.StillSpeed && !moveIntent)) phoneStill += Time.unscaledDeltaTime;
            else phoneStill = 0f;
            may = phoneReaderHold || phoneStill >= FrontRoomsPhoneLink.StillSeconds;
        }
        else phoneStill = 0f;
        FrontRoomsPhoneLink.SetReaderMayOpen(may);
        var want = phase == Phase.Playing && mapPlay && FrontRoomsPhoneLink.ReaderOpen;
        if (want == phoneReaderHold)
        {
            // Held every frame it lasts: nothing that runs between (a phase change) lets the doors or the clock go under the page.
            if (want) PhoneHoldWorld();
            return;
        }
        phoneReaderHold = want;
        if (want) PhoneHoldWorld();
        else
        {
            if (timeFrozenByReader) Time.timeScale = 1f;
            timeFrozenByReader = false;
            if (map != null) map.DoorsPaused = phase != Phase.Playing && !(phase == Phase.Inspect && inspectLive);
            // C25's latch: the E that shut the reader opens no door.
            useLatch = true;
        }
        ReaderHoldingNow = want;
        ReaderHolding?.Invoke(want);
        Event("phone", want ? "reader open: the world held" : "reader shut: the world runs");
    }

    void PhoneHoldWorld()
    {
        if (Time.timeScale != 0f)
        {
            Time.timeScale = 0f;
            timeFrozenByReader = true;
        }
        if (map != null) map.DoorsPaused = true;
    }

    // ---------- The hands: the aim (CONTRACT sec. 4) ----------

    /// <summary>
    /// UpdateAim, after the map's own targets: while the phone is raised nothing in the world is aimed and no prompt shows (the
    /// input layer withholds USE then too); lowered, the docked phone, the charging set or an outlet takes the aim when nothing
    /// else has it. E, a pad's A and the touch USE reach it through UseDoor, as for a key (Kind TakeKey).
    /// </summary>
    void PhoneAim(Ray ray)
    {
        if (map == null) return;
        if (FrontRoomsPhoneLink.Raised)
        {
            aimed = null;
            prompt = null;
            aimedHold = false;
            inspectAimed = null;
            aimKind = FrontRoomsMapWorld.AimKind.None;
            return;
        }
        if (!FrontRoomsPhoneLink.Present || prompt != null || inspectAimed != null || aimed != null || playerRoot == null) return;
        var c = map.PhoneTargetOnRay(ray, Reach, playerRoot);
        if (c == null) return;
        prompt = map.Describe(c, out aimedHold);
        if (prompt == null) return;
        aimed = c;
        aimKind = map.Kind(c, playerRoot.position, out aimKeyZone, out aimKeyHeld);
    }

    // ---------- Captions clear the phone (交互设计 12-03) ----------

    /// <summary>The card's bottom stays this far (canvas units) above the phone's body, its top this far under the screen's top.</summary>
    const float CaptionPhoneGap = 12f, CaptionTopGap = 24f;
    static readonly Vector3[] captionCorners = new Vector3[4];
    Vector2 captionAtBase, captionAtSet;
    bool captionAtHeld;

    /// <summary>
    /// UpdateHud, after UpdateCaptions: while the phone is up the caption card rises until it clears the phone's body
    /// (FrontRoomsPhone.BodyRect, screen pixels at Lift 1), riding the phone's own lift (0.35 s up, 0.15 s down), never past
    /// the screen's top; down, it is back where the HUD's layout put it (desktop: 208 over the bottom; phones: under the dot).
    /// A layout that moves the card while it is lifted (a resize, the safe area) becomes the new place to lift from. While
    /// the reader holds the world the card is hidden, as under a reading close-up (UpdateCaptions).
    /// </summary>
    void PhoneCaptionLift()
    {
        if (captionPanel == null) return;
        var rt = (RectTransform)captionPanel.transform;
        if (!captionAtHeld || rt.anchoredPosition != captionAtSet) captionAtBase = rt.anchoredPosition;
        var lift = 0f;
        var phoneLift = FrontRoomsPhoneLink.Lift;
        if (phoneLift > 0f && captionPanel.activeInHierarchy && hudCanvas != null)
        {
            var body = FrontRoomsPhoneLink.BodyRect;
            if (body.width > 0f && body.height > 0f)
            {
                // An overlay canvas: world corners are screen pixels, bottom-left origin, as BodyRect is.
                rt.anchoredPosition = captionAtBase;
                rt.GetWorldCorners(captionCorners);
                var scale = Mathf.Max(.01f, hudCanvas.scaleFactor);
                if (captionCorners[2].x > body.xMin && captionCorners[0].x < body.xMax)
                {
                    var need = body.yMax + CaptionPhoneGap * scale - captionCorners[0].y;
                    var room = Screen.height - CaptionTopGap * scale - captionCorners[2].y;
                    if (need > 0f) lift = Mathf.Min(need, Mathf.Max(0f, room)) / scale * phoneLift;
                }
            }
        }
        var at = captionAtBase + new Vector2(0f, Mathf.Round(lift));
        if (rt.anchoredPosition != at) rt.anchoredPosition = at;
        captionAtSet = at;
        captionAtHeld = true;
    }

    // ---------- The phone's map: rooms, marks, the hum, the events (UpdateMapPlay: the world runs) ----------

    void UpdatePhoneMap(float dt)
    {
        if (!phoneRun || !FrontRoomsPhoneLink.Present || map == null || playerRoot == null) return;
        var cell = map.CellOf(playerRoot.position);
        if (!phoneHasCell || cell != phoneCell)
        {
            phoneHasCell = true;
            phoneCell = cell;
            PhoneEnter(cell);
        }
        PhoneSightings(dt);
        PhoneDarkTick(dt);
        PhoneHum(dt);
        PhoneEventsTick();
    }

    /// <summary>The player stepped into <paramref name="cell"/>: a new room (or one whose layout changed) goes to the phone.</summary>
    void PhoneEnter(GridCoord cell)
    {
        if (!map.PhoneSpaceAt(cell, phoneCells, out var id, out var name, out var stamp))
        {
            // No room here (floor 1's start strip, under its own light): look A, unless the phone sits in a dock.
            if (!FrontRoomsPhoneLink.Docked)
            {
                phoneDarkCells.Clear();
                PhoneDarkSend(false);
            }
            return;
        }
        var changed = !phoneRoomStamps.TryGetValue(id, out var sent) || sent != stamp;
        if (phoneInRoom && id == phoneRoom && !changed) return;
        phoneInRoom = true;
        phoneRoom = id;
        phoneRoomName = name;
        phoneRoomHasStairDoor = map.HasExitArea && phoneCells.Contains(map.ExitFrontCell);
        FrontRoomsPhoneLink.Cell[] cells = null;
        if (changed)
        {
            cells = map.PhoneCells(phoneCells, id);
            phoneRoomStamps[id] = stamp;
        }
        FrontRoomsPhoneLink.EnterRoom(floor, id, name, cells);
        // PHONE_SCREEN_SPEC.md sec. 2.2: every room entry decides the look again (a docked phone keeps its dock's room).
        if (!FrontRoomsPhoneLink.Docked)
        {
            phoneDarkCells.Clear();
            phoneDarkCells.AddRange(phoneCells);
            PhoneDarkSend(true);
        }
        // 97 sec. 6: a floor's entry room is the first room EnterRoom reports on it.
        if (!phoneEntrySet)
        {
            phoneEntrySet = true;
            phoneEntryRoom = id;
        }
        if (map.InStation(cell)) PhoneStationMark();
    }

    /// <summary>
    /// Mark.Station at the station's room (its id, as EnterRoom names it), once a floor: when the player steps in, and when a
    /// read plan drawn to scale shows it (交互设计 12-03: a plan read counts as a thing seen). A landing copy is a typical floor,
    /// not to scale: its SECURITY DESK says there is one, not where, so it marks nothing.
    /// </summary>
    void PhoneStationMark()
    {
        if (phoneStationMarked || map == null || !map.PhoneStationRoom(out var room)) return;
        phoneStationMarked = true;
        FrontRoomsPhoneLink.AddMark(floor, FrontRoomsPhoneLink.Mark.Station, room);
    }

    /// <summary>
    /// 信息设计's A/B look (PHONE_SCREEN_SPEC.md sec. 2.2): the phone is told whether the room it is in is dark by its lamps' modes
    /// (FrontRoomsMapWorld.PhoneRoomDark): at every room entry, at a dock and an undock (the docked phone follows its dock's room),
    /// and within a second of a mode change (PhoneDarkTick). <paramref name="always"/>: tell it even when nothing changed.
    /// Modes only, never the lamps' levels: the Relay's dimming never switches the look (rule 11).
    /// </summary>
    void PhoneDarkSend(bool always)
    {
        var dark = map != null && map.PhoneRoomDark(phoneDarkCells);
        if (!always && phoneDarkSent && dark == phoneDark) return;
        phoneDark = dark;
        phoneDarkSent = true;
        FrontRoomsPhoneLink.SetRoomDark(dark);
    }

    /// <summary>The room at <paramref name="at"/> (a dock's face, the player after an undock) becomes the phone's room for its look.</summary>
    void PhoneDarkAt(Vector3 at)
    {
        if (map == null) return;
        if (!map.PhoneSpaceAt(map.CellOf(at), phoneDarkCells, out _, out _, out _)) phoneDarkCells.Clear();
        PhoneDarkSend(true);
    }

    /// <summary>The phone's room is read again every second of running world: a lamp whose mode changed switches the look.</summary>
    void PhoneDarkTick(float dt)
    {
        phoneDarkAt -= dt;
        if (phoneDarkAt > 0f) return;
        phoneDarkAt = 1f;
        PhoneDarkSend(false);
    }

    /// <summary>The EXIT seen: in the view, within PhoneExitSightMetres, nothing solid between (four times a second).</summary>
    void PhoneSightings(float dt)
    {
        if (phoneExitMarked || cam == null) return;
        phoneSightAt -= dt;
        if (phoneSightAt > 0f) return;
        phoneSightAt = .25f;
        if (!map.PhoneExitSightPoint(out var at)) return;
        var eye = cam.transform.position;
        var to = at - eye;
        if (to.sqrMagnitude > PhoneExitSightMetres * PhoneExitSightMetres || to.sqrMagnitude < 1e-4f) return;
        var v = cam.WorldToViewportPoint(at);
        if (v.z <= 0f || v.x < 0f || v.x > 1f || v.y < 0f || v.y > 1f) return;
        // To a point just short of the door's line, so the shut leaf itself never blocks the look.
        if (!FrontRoomsPhoneDocks.Clear(eye, at - to.normalized * .35f, playerRoot)) return;
        phoneExitMarked = true;
        FrontRoomsPhoneLink.AddMark(floor, FrontRoomsPhoneLink.Mark.Exit, map.ExitFrontCell);
        Event("phone", "mark: EXIT seen from " + map.CellOf(playerRoot.position));
    }

    /// <summary>A70: the charger's hum while docked, heard 3 m out (0 Attention), once every HumEverySeconds of running world.</summary>
    void PhoneHum(float dt)
    {
        if (!FrontRoomsPhoneLink.Docked)
        {
            phoneHum = FrontRoomsPhoneLink.HumEverySeconds;
            return;
        }
        phoneHum -= dt;
        if (phoneHum > 0f) return;
        phoneHum += FrontRoomsPhoneLink.HumEverySeconds;
        PhoneNoise(1, FrontRoomsPhoneLink.DockPoint);
    }

    /// <summary>
    /// A70's three noises: 0 the dock's click (3 m, +1 Attention), 1 the hum (3 m, 0), 2 the low-battery beep (6 m, +1). Nothing
    /// is heard from inside a stairwell (Red, 2026-10-22: the stairwell is a safe zone), so charging there is safe.
    /// </summary>
    void PhoneNoise(int kind, Vector3 at)
    {
        if (map == null || map.InStairwell(map.CellOf(at))) return;
#if FRONTROOMS_RELAY_V2
        RelayNoise(kind == 0 ? RelayNoiseKind.PhoneDock : kind == 1 ? RelayNoiseKind.PhoneHum : RelayNoiseKind.PhoneBeep, at);
        if (kind != 1) RelayDisturb(kind == 0 ? FrontRoomsRelayDisturbanceKind.PhoneDock : FrontRoomsRelayDisturbanceKind.PhoneBeep, at);
#elif UNITY_EDITOR
        AutopilotNoise(AutoCauseOther, at, PhoneNoiseMetres(kind));
#else
        relay?.Noise(at, PhoneNoiseMetres(kind));
#endif
    }

    static float PhoneNoiseMetres(int kind) => kind == 2 ? FrontRoomsPhoneLink.LowBeepMetres : kind == 1 ? FrontRoomsPhoneLink.HumMetres : FrontRoomsPhoneLink.DockClickMetres;

    // ---------- The five phone events (97 sec. 6, A73) ----------

    /// <summary>
    /// Each fires once a run, one a floor (the first to come), only with the charging set taken and the phone Up, alive and its
    /// reader shut. E1 DateWrong in the room of the run's first dock, from the first Undocked; E2 PlanGarbled in B2's entry room
    /// with the Map shown; E3 ForeignNote in the room a memo was filed in on B3, with Notes shown; E4 DateWrong in B5's stair-door
    /// room (the room in front of its EXIT); E5 ForeignNote in B7's entry room, with Notes shown.
    /// </summary>
    void PhoneEventsTick()
    {
        if (phoneFloorEvent || !phoneInRoom || !FrontRoomsPhoneLink.HasCharger || !FrontRoomsPhoneLink.Up || FrontRoomsPhoneLink.Dead || FrontRoomsPhoneLink.ReaderOpen) return;
        if (!phoneEventFired[0] && phoneE1Armed && !phoneE1Gone && floor == phoneE1Floor && phoneRoom == phoneE1At)
            PhoneEventFire(0, FrontRoomsPhoneLink.PhoneEvent.DateWrong, 3f, FrontRoomsStationPaper.RunStamp);
        else if (!phoneEventFired[1] && floor == 3 && phoneEntrySet && phoneRoom == phoneEntryRoom && phoneScreen == "Map")
            PhoneEventFire(1, FrontRoomsPhoneLink.PhoneEvent.PlanGarbled, 2f, null);
        else if (!phoneEventFired[2] && floor == 4 && phoneE3Room && phoneRoom == phoneE3At && phoneScreen == "Notes")
            PhoneEventFire(2, FrontRoomsPhoneLink.PhoneEvent.ForeignNote, 5f, PhoneLevelText("LEVEL B3") + " · " + FrontRoomsLanguage.T("YOU ARE HERE"));
        else if (!phoneEventFired[3] && floor == 6 && phoneRoomHasStairDoor)
            PhoneEventFire(3, FrontRoomsPhoneLink.PhoneEvent.DateWrong, 3f, YearBack(FrontRoomsStationPaper.RunStamp));
        else if (!phoneEventFired[4] && floor == 8 && phoneEntrySet && phoneRoom == phoneEntryRoom && phoneScreen == "Notes")
            PhoneEventFire(4, FrontRoomsPhoneLink.PhoneEvent.ForeignNote, 5f, FrontRoomsLanguage.T("LEVEL 0") + " · " + FrontRoomsLanguage.T("YOU ARE HERE"));
    }

    void PhoneEventFire(int index, FrontRoomsPhoneLink.PhoneEvent e, float seconds, string text)
    {
        phoneEventFired[index] = true;
        phoneFloorEvent = true;
        FrontRoomsPhoneLink.PlayEvent(e, seconds, text);
        Event("phone", "event E" + (index + 1) + " " + e + " on floor " + floor + " in " + phoneRoomName + " " + phoneRoom);
    }

    /// <summary>MM-DD-YY one year back (97 E4: the plans' PRINTED 11/89 year).</summary>
    static string YearBack(string stamp)
    {
        if (string.IsNullOrEmpty(stamp) || stamp.Length < 8 || !int.TryParse(stamp.Substring(6, 2), NumberStyles.Integer, CultureInfo.InvariantCulture, out var year)) return stamp;
        return stamp.Substring(0, 6) + ((year + 99) % 100).ToString("00", CultureInfo.InvariantCulture);
    }

    // ---------- Plans: stored at the read count, filed when the close-up shuts ----------

    /// <summary>
    /// Every frame of a map run, in every phase (a reading close-up holds the world): the plan close-up open now. Its time counts
    /// per plan and floor; at PlanReadSeconds in all the plan is stored (PH2, before the close-up shuts). A close-up open for
    /// DocumentReadSeconds or more is filed as a document when it shuts (97 sec. 4.3). PH3's offer follows the store: the plan on
    /// the phone and the phone alive (PhoneChipOffered, read by the prompt row, the close-up's input and the touch layer).
    /// </summary>
    void UpdatePhonePlans()
    {
        PhoneChipOffered = false;
        if (!phoneRun) return;
        var target = phase == Phase.Inspect && FrontRoomsInspect.Active && !FrontRoomsInspect.Closing ? FrontRoomsInspect.Current : null;
        var id = target != null && target.Def != null ? target.Def.transcript : null;
        if (id != phoneReadId || target != phoneReadTarget)
        {
            if (phoneReadId != null && phoneReadAge >= FrontRoomsPhoneLink.DocumentReadSeconds) PhoneFilePlan(phoneReadId, phoneReadTarget);
            phoneReadId = id;
            phoneReadTarget = target;
            phoneReadAge = 0f;
            // Once a close-up, not every frame (the floor and the sheet stay while it is open).
            phoneReadKind = PlanOf(id);
            phoneReadKey = phoneReadKind != null && phoneReadKind != "q16" ? PlanKey(phoneReadKind, id, target) : null;
        }
        // N5 (FrontRooms3DGame.OfficeTerminals.cs): a terminal's close-up counts here alone; its FLOOR PLAN page by the same count
        // (教程设计's PH2, 12-09: every plan is stored at PlanReadSeconds of it open, never at the opening).
        if (TerminalPlanCounts(target)) return;
        if (id == null || !FrontRoomsPhoneLink.Present) return;
        var dt = FrontRoomsInspect.Dt;
        phoneReadAge += dt;
        var key = phoneReadKey;
        if (key == null) return;
        phonePlanOpen.TryGetValue(key, out var seconds);
        seconds += dt;
        phonePlanOpen[key] = seconds;
        if (seconds >= FrontRoomsPhoneLink.PlanReadSeconds) PhoneStorePlan(phoneReadKind, target, key);
        PhoneChipOffered = phonePlanStored.Contains(key) && !FrontRoomsPhoneLink.Dead;
    }

    // ---------- PH3: a stored plan's close-up raises the phone on its map (教程设计 40 beats 1.1, 1.2) ----------

    /// <summary>How long the close-up's hint row stays quiet before PH3's line shows (the touch chip's PhoneChipQuiet).</summary>
    const float PhoneChipQuietSeconds = .3f;

    /// <summary>
    /// The phone's input in the plan's close-up (TAB, a pad's RB or second button, the touch layer's PHONE chip: FrameSnapshot.
    /// PhoneDown), offered once the plan is on the phone, after CancelAfter as every exit (C6): the close-up shuts and the phone
    /// rises on this floor's map. The phone's host runs first in the frame and reads no raise input while a close-up is open, so
    /// this press raises the phone once; RaiseOnMap keeps a HOLD phone up until the input's next press.
    /// </summary>
    void PhoneChipPressed()
    {
        if (!PhoneChipOffered || FrontRoomsInspect.Age < FrontRoomsShotTimings.Inspect.CancelAfter) return;
        EndInspect(false);
        PhoneChipOffered = false;
        FrontRoomsPhoneLink.RaiseOnMap(floor);
        Event("phone", "PHONE in a plan's close-up: the phone rises on " + FloorLabel(floor) + "'s map");
    }

    /// <summary>
    /// PH3's prompt row (beat 1.1; 叙事设计 97 sec. 3, signed): in a stored plan's close-up the phone's input, "TAB  ·  PHONE" (a
    /// pad's "RB  ·  PHONE"; both as the phone names them, the word through the tables), once the close-up's own hints are done,
    /// fading in as a hint does. Not in the full view (the hints wait there too), and not on touch, where the touch layer's PHONE
    /// chip is the prompt (交互设计's). False: the row is the close-up's hint as before.
    /// </summary>
    bool PhoneChipLine(bool inspecting, out string words, out float alpha)
    {
        words = null;
        alpha = 0f;
        // The hints first, every one. On a handheld the first is BACK's glyph on its button, with no words, so HintText is empty
        // for its whole slot while HintAlpha runs (交互设计's review 12-04: a handheld's pad saw RB  ·  PHONE come, give way to
        // CLOSER and come back). The row is quiet once neither has shown for PhoneChipQuietSeconds, the touch chip's own wait
        // (FrontRoomsTouchControlsView.PhoneChipQuiet): two hint slots meet at alpha 0 for one frame.
        var hinting = !string.IsNullOrEmpty(FrontRoomsInspect.HintText) || FrontRoomsInspect.HintAlpha > 0f;
        if (!inspecting || hinting || FrontRoomsInspect.FullView || FrontRoomsInspectFullView.Showing) phoneChipQuiet = 0f;
        else phoneChipQuiet += FrontRoomsInspect.Dt;
        if (!PhoneChipOffered || phoneChipQuiet < PhoneChipQuietSeconds)
        {
            phoneChipAlpha = 0f;
            phoneChipWords = null;
            return false;
        }
        words = PhoneChipWords();
        if (words == null)
        {
            phoneChipAlpha = 0f;
            return false;
        }
        var fade = FrontRoomsSettings.ReduceFlashing ? FrontRoomsInspectCatalog.HintFadeCalm : FrontRoomsInspectCatalog.HintFadeIn;
        phoneChipAlpha = Mathf.Min(1f, phoneChipAlpha + FrontRoomsInspect.Dt / fade);
        alpha = phoneChipAlpha;
        return true;
    }

    /// <summary>PH3's words for the device in use, as DisplayPrompt tells it: a pad its button, a keyboard its key, touch none.</summary>
    string PhoneChipWords()
    {
        var mode = mobileTouch != null ? mobileTouch.Mode : FrontRoomsTouchControls.InputMode.Touch;
        var device = (FrontRoomsHandheld.Active ? mode == FrontRoomsTouchControls.InputMode.Gamepad : FrontRoomsInput.PadInUse) ? 1
            : !FrontRoomsHandheld.Active || mode == FrontRoomsTouchControls.InputMode.Keyboard ? 0 : 2;
        if (device == 2) return null;
        if (phoneChipWords == null || device != phoneChipDevice || FrontRoomsLanguage.Current != phoneChipLanguage)
        {
            phoneChipDevice = device;
            phoneChipLanguage = FrontRoomsLanguage.Current;
            var control = device == 1 ? FrontRoomsPhoneLink.PadName : FrontRoomsPhoneLink.KeyName;
            phoneChipWords = string.IsNullOrEmpty(control) ? null : control + "  ·  " + FrontRoomsLanguage.T("PHONE");
        }
        return phoneChipWords;
    }

    /// <summary>The plan a transcript id is: station (P1, P2), landing (P4, P5), sheet (P6), q16 (P3), or null.</summary>
    static string PlanOf(string transcript)
    {
        if (string.IsNullOrEmpty(transcript)) return null;
        if (transcript.StartsWith("placard_station_room", StringComparison.Ordinal)) return "station";
        if (transcript.StartsWith("placard_landing_", StringComparison.Ordinal)) return "landing";
        if (transcript.StartsWith("placard_live_", StringComparison.Ordinal)) return "sheet";
        if (transcript == "placard_q16") return "q16";
        return null;
    }

    /// <summary>97 sec. 4.3's document id: plan:n:station, plan:n:landing, plan:n:q16, plan:n:sheet:k (a lost sheet: SheetPlanKey).</summary>
    string PlanKey(string kind, string transcript, FrontRoomsInspectable target)
    {
        var n = floor.ToString(CultureInfo.InvariantCulture);
        if (kind != "sheet") return "plan:" + n + ":" + kind;
        var sheet = sheetDirector != null && target != null ? sheetDirector.SheetOf(target.gameObject) : null;
        if (sheet != null) return SheetPlanKey(sheet);
        // A print the director no longer holds (SheetOf finds every lost sheet still on a wall): its print serial, marked t so it can
        // never be another sheet's number key (both count from 1).
        return "plan:" + n + ":sheet:t" + transcript.Substring("placard_live_".Length);
    }

    /// <summary>
    /// A lost sheet's document id, plan:n:sheet:k with k the director's number for it (the SHEET lines' #k, never another sheet's in
    /// the run): the same for its close-up (PlanKey), its store on sight (PhoneStoreSeenSheet) and every re-hang of it (the same
    /// Sheet). Its Input.sheet, read here before, is 0 for every lost sheet (the drawing numbers the print itself), so all the sheets
    /// of a floor shared plan:n:sheet:0 and only the first was ever stored.
    /// </summary>
    string SheetPlanKey(FrontRoomsLostSheetDirector.Sheet sheet) =>
        "plan:" + floor.ToString(CultureInfo.InvariantCulture) + ":sheet:" + sheet.number.ToString(CultureInfo.InvariantCulture);

    /// <summary>
    /// 20_design.md section 10 item 3 (Red 2026-12-09, all as recommended): a lost sheet goes into the phone's records once the
    /// director's seen latch holds it (Ready, in view, within 6 m for 3 frames: FrontRoomsLostSheetDirector.SheetSeen), not only after
    /// PlanReadSeconds of its close-up; PH2's count stays for every other plan. The close-up's own store (PhoneStorePlan "sheet" under
    /// SheetPlanKey), so a later close-up finds it stored and offers PH3's chip at once, and nothing is stored twice; only in a run
    /// with the phone here (UpdatePhonePlans' rules); once a sheet (a re-hung snapshot is the same sheet under the same key and never
    /// latches again). One SHEET line (the director's Log) and the store's Event row when it stores.
    /// </summary>
    void PhoneStoreSeenSheet(FrontRoomsLostSheetDirector.Sheet sheet)
    {
        if (!phoneRun || !FrontRoomsPhoneLink.Present || map == null || sheet == null) return;
        var key = SheetPlanKey(sheet);
        if (phonePlanStored.Contains(key)) return;
        PhoneStorePlan("sheet", null, key, sheet);
        // the director's own SHEET line (FrontRooms3DGame.LostSheet.cs sets its Log)
        if (phonePlanStored.Contains(key) && sheetDirector != null && sheetDirector.Log != null)
            sheetDirector.Log("#" + sheet.number + " stored into the phone on sight as " + key + ", route " + sheet.input.routeCount + " cells"
                + (sheet.input.endsAtKeyDoor ? " to a key door" : ""));
    }

    /// <summary>The reception gate's read (5 s of its close-up, or its look fallback): the station plan is stored, and filed.</summary>
    void OnPhoneReceptionRead()
    {
        if (!FrontRoomsPhoneLink.Present || map == null) return;
        var key = "plan:" + floor.ToString(CultureInfo.InvariantCulture) + ":station";
        PhoneStorePlan("station", null, key);
        if (!phonePlanFiled.Contains(key)) PhoneFilePlan(FrontRoomsInspectCatalog.StationPlacardTranscript(map.ExitLocked), null);
    }

    // seen: a lost sheet stored on sight (PhoneStoreSeenSheet), which has no close-up target.
    void PhoneStorePlan(string kind, FrontRoomsInspectable target, string key, FrontRoomsLostSheetDirector.Sheet seen = null)
    {
        if (map == null || !phonePlanStored.Add(key)) return;
        FrontRoomsPhoneLink.Plan plan = null;
        switch (kind)
        {
            case "station":
                plan = map.PhoneStationPlan(floor, key);
                break;
            case "landing":
                if (playerRoot != null || target != null)
                    plan = map.PhoneLandingPlan(floor, map.CellOf(playerRoot != null ? playerRoot.position : target.transform.position), key);
                break;
            case "sheet":
                var sheet = seen ?? (sheetDirector != null && target != null ? sheetDirector.SheetOf(target.gameObject) : null);
                if (sheet != null) plan = FrontRoomsMapWorld.PhoneSheetPlan(floor, sheet.input, key);
                break;
            case "terminal":
                // N5: the FLOOR PLAN page as it shows (FrontRooms3DGame.OfficeTerminals.cs).
                plan = TerminalPhonePlan(target, key);
                break;
        }
        if (plan == null)
        {
            Event("phone", "plan " + key + " read, but nothing to store");
            return;
        }
        FrontRoomsPhoneLink.StorePlan(plan);
        if (plan.stationShown && !plan.schematic) PhoneStationMark();
        phoneStoredOnce = true;
        // 教程设计's RT (12-09): a note may wait for this floor's first plan on the phone (the VISITOR card's item 2: noteUse plan:n).
        FrontRoomsPhoneLink.Happen("plan:" + floor.ToString(CultureInfo.InvariantCulture));
        Event("phone", "plan stored on floor " + floor + ": " + plan.source + (seen != null ? ", on sight" : ""));
    }

    /// <summary>
    /// 97 sec. 4.3: a plan read is filed as a document (kind Plan): its title the transcript's first line; its body the transcript
    /// without the head lines and marks; its note the plan's LEVEL and its item-4 line without the number, each through the
    /// language table; noteUse key:stair:n on the locked sheets, stairdoor:n on the Phase 0 ones. A lost-player sheet takes its
    /// floor's item-4 line (as the station plan on a floor whose EXIT is locked, else as Phase 0).
    /// </summary>
    void PhoneFilePlan(string transcript, FrontRoomsInspectable target)
    {
        if (!FrontRoomsPhoneLink.Present || map == null) return;
        var kind = PlanOf(transcript);
        var lines = kind != null ? FrontRoomsInspectCatalog.Transcript(transcript) : null;
        if (lines == null || lines.Length == 0) return;
        var key = PlanKey(kind, transcript, target);
        string level, item4 = null;
        if (kind == "sheet")
        {
            level = PhoneLevelPrinted(floor);
            item4 = map.ExitLocked ? "4 STAIR DOORS ARE LOCKED. KEY AT SECURITY DESK." : "4 EXIT BY STAIR, ONE FLOOR DOWN.";
        }
        else
        {
            var first = Clean(lines[0]);
            var at = first.IndexOf("LEVEL", StringComparison.Ordinal);
            level = at >= 0 ? first.Substring(at) : null;
            foreach (var line in lines)
            {
                var plain = Clean(line);
                if (plain.StartsWith("4 ", StringComparison.Ordinal))
                {
                    item4 = plain;
                    break;
                }
            }
        }
        var d = new FrontRoomsPhoneLink.Document
        {
            id = key,
            kind = FrontRoomsPhoneLink.DocumentKind.Plan,
            title = FrontRoomsLanguage.T(Clean(lines[0])),
            body = DocumentBody(lines, 0),
            floor = floor,
            room = phoneRoom,
            roomName = phoneInRoom ? phoneRoomName : null,
        };
        if (level != null && item4 != null)
        {
            d.note = PhoneLevelText(level) + " · " + WithoutNumber(FrontRoomsLanguage.T(item4));
            d.noteUse = (item4.IndexOf("LOCKED", StringComparison.Ordinal) >= 0 ? "key:stair:" : "stairdoor:") + floor.ToString(CultureInfo.InvariantCulture);
        }
        phonePlanFiled.Add(key);
        FrontRoomsPhoneLink.FileDocument(d);
        Event("phone", "filed " + key + (d.noteUse != null ? " (" + d.noteUse + ")" : ""));
    }

    /// <summary>Floor <paramref name="f"/>'s LEVEL as its sheets print it, in English: LEVEL 0, LEVEL B1 .. B9, LEVEL B10+ past B9
    /// (the landing and lost-player sheets share the cap).</summary>
    static string PhoneLevelPrinted(int f) =>
        f <= 1 ? "LEVEL 0" : f - 1 >= 10 ? "LEVEL B10+" : "LEVEL B" + (f - 1).ToString(CultureInfo.InvariantCulture);

    /// <summary>
    /// A printed LEVEL through the language tables, which hold LEVEL 0 and LEVEL B{0} (设置菜单, 12-03; FloorLabel's way): "LEVEL B3"
    /// or "LEVEL B10+" goes out as F("LEVEL B{0}", "3" or "10+"), anything else through T.
    /// </summary>
    static string PhoneLevelText(string level)
    {
        const string basement = "LEVEL B";
        if (level != null && level.Length > basement.Length && level.StartsWith(basement, StringComparison.Ordinal))
            return FrontRoomsLanguage.F("LEVEL B{0}", level.Substring(basement.Length));
        return FrontRoomsLanguage.T(level);
    }

    /// <summary>97 sec. 5: the charger card (G1), filed once read (PhoneSetCardRead); its note (item 1) is struck at the first dock.</summary>
    void PhoneFileChargerCard()
    {
        var lines = FrontRoomsInspectCatalog.Transcript(ChargerCardTranscript) ?? ChargerCard;
        if (lines.Length < 2) return;
        FrontRoomsPhoneLink.FileDocument(new FrontRoomsPhoneLink.Document
        {
            id = "paper:charger_card",
            kind = FrontRoomsPhoneLink.DocumentKind.Memo,
            title = FrontRoomsLanguage.T(Clean(lines[0])),
            body = DocumentBody(lines, 1),
            floor = floor,
            room = phoneRoom,
            roomName = phoneInRoom ? phoneRoomName : null,
            note = WithoutNumber(FrontRoomsLanguage.T(Clean(lines[1]))),
            noteUse = "dock",
        });
        Event("phone", "filed paper:charger_card");
    }

    /// <summary>The transcript as a page: no head lines (\u0002), no marks (\u0001), each line through the language table.</summary>
    static string DocumentBody(string[] lines, int from)
    {
        var b = new StringBuilder(256);
        for (var i = from; i < lines.Length; i++)
        {
            var line = lines[i];
            if (line == null || (line.Length > 0 && line[0] == '\u0002')) continue;
            if (b.Length > 0) b.Append('\n');
            b.Append(FrontRoomsLanguage.T(Clean(line)));
        }
        return b.ToString();
    }

    static string Clean(string line) => line == null ? string.Empty : line.Replace("\u0001", string.Empty);

    /// <summary>A numbered item without its number ("4 EXIT ..." becomes "EXIT ..."), in any language's digits.</summary>
    static string WithoutNumber(string line)
    {
        if (string.IsNullOrEmpty(line)) return line;
        var i = 0;
        while (i < line.Length && char.IsDigit(line[i])) i++;
        if (i == 0) return line;
        while (i < line.Length && char.IsWhiteSpace(line[i])) i++;
        return line.Substring(i);
    }

    // ---------- The map's and the phone's events ----------

    void OnPhoneTargetUsed(FrontRoomsMapWorld.PhoneTarget target, Vector3 point, Vector3 normal)
    {
        switch (target)
        {
            case FrontRoomsMapWorld.PhoneTarget.Set:
                Event("phone", "charger taken on floor " + floor + " at the station");
                phoneSetTakenAt = Time.unscaledTime;
                break;
            case FrontRoomsMapWorld.PhoneTarget.Refused:
                Event("phone", "outlet refused: no charger");
                break;
        }
    }

    /// <summary>
    /// The set's card is read (FrontRoomsMapWorld.PhoneSetCardRead): <paramref name="shown"/> when 游戏视觉's close-up of the set and its
    /// card shut (the launch's first take, 40_phone_teaching.md beat 3.3), else the plain take. The card is filed now.
    /// </summary>
    void OnPhoneSetCardRead(bool shown)
    {
        if (shown) Event("phone", "charger card close-up shut after "
            + (Time.unscaledTime - phoneSetTakenAt).ToString("0.0", CultureInfo.InvariantCulture) + " s");
        PhoneFileChargerCard();
    }

    /// <summary>97 sec. 4.2: floor n's stair key taken.</summary>
    void OnPhoneStairKeyTaken(Vector3 at) => FrontRoomsPhoneLink.Happen("key:stair:" + floor.ToString(CultureInfo.InvariantCulture));

    /// <summary>
    /// A locked door the player tried (DoorLocked: a keyless map door, the EXIT before its key, a reception door, a registered
    /// locked door; by USE or the body): marked at the cell in front of the door on the player's side (MapWorld.PhoneLockCell:
    /// the phone draws it there), once a cell a floor; never in the title's stream rooms, where the phone draws no room.
    /// </summary>
    void OnPhoneDoorLocked(Vector3 at)
    {
        if (!FrontRoomsPhoneLink.Present || map == null || playerRoot == null) return;
        var d = at - playerRoot.position;
        d.y = 0f;
        if (d.sqrMagnitude > 9f) return;
        if (!map.PhoneLockCell(at, playerRoot.position, out var cell)) return;
        if (phoneLockedMarks.Add(cell)) FrontRoomsPhoneLink.AddMark(floor, FrontRoomsPhoneLink.Mark.LockedDoor, cell);
    }

    void OnPhoneDocked(Vector3 point, Vector3 normal)
    {
        PhoneNoise(0, point);
        // 97 sec. 5 (the card's noteUse), 40_phone_teaching.md beat 4.3: a dock strikes the charger card's note (Records keep the
        // condition for the run, so every dock may post it).
        FrontRoomsPhoneLink.Happen("dock");
        phoneDockedAt = elapsed;
        phoneHum = FrontRoomsPhoneLink.HumEverySeconds;
        // The docked phone's look follows its dock's room (the cell in front of the receptacle's face).
        PhoneDarkAt(point + normal * .3f);
        // 97 sec. 6, E1: the room of the run's first dock.
        if (!phoneDockedOnce && phoneInRoom)
        {
            phoneDockedOnce = true;
            phoneE1Room = true;
            phoneE1Floor = floor;
            phoneE1At = phoneRoom;
        }
        Event("phone", "docked on floor " + floor + " in " + PhonePlace() + " at " + Pct(FrontRoomsPhoneLink.Charge01));
    }

    void OnPhoneUndocked(bool walkedAway)
    {
        if (phoneE1Room && !phoneE1Gone) phoneE1Armed = true;
        if (playerRoot != null) PhoneDarkAt(playerRoot.position);
        Event("phone", "undocked (" + (walkedAway ? "walked away" : "taken") + ") at " + Pct(FrontRoomsPhoneLink.Charge01) + " after "
            + (elapsed - phoneDockedAt).ToString("0.0", CultureInfo.InvariantCulture) + " s");
    }

    void OnPhoneLowWarning()
    {
        if (playerRoot != null) PhoneNoise(2, playerRoot.position);
        Event("phone", "low warning on floor " + floor + (map != null && playerRoot != null ? " in " + map.CellOf(playerRoot.position) : ""));
    }

    void OnPhoneDied() => Event("phone", "died on floor " + floor);

    void OnPhoneRaiseStarted()
    {
        if (!phoneStoredOnce || phoneRaisedAfterStore) return;
        phoneRaisedAfterStore = true;
        Event("phone", "first raise after a plan was stored");
    }

    void OnPhoneSegmentLost(int left) => Event("phone", "segment lost, " + left.ToString(CultureInfo.InvariantCulture) + " left");
    void OnPhoneChargeFull() => Event("phone", "charge full");
    void OnPhoneReaderChanged(bool open) => Event("phone", open ? "a page opened in the reader" : "the reader shut");

    void OnPhoneScreenChanged(string screen)
    {
        phoneScreen = screen;
        if (screen == "Notes" && !phoneNotesSeen)
        {
            phoneNotesSeen = true;
            Event("phone", "Notes shown for the first time");
        }
        else if (screen == "Documents" && !phoneDocsSeen)
        {
            phoneDocsSeen = true;
            Event("phone", "Documents shown for the first time");
        }
    }

    /// <summary>A page filed by anyone: DocumentSource marks its room (plans aside: they carry YOU ARE HERE); E3's memo room on B3.</summary>
    void OnPhoneFiled(string id)
    {
        if (string.IsNullOrEmpty(id) || id.StartsWith("plan:", StringComparison.Ordinal) || !phoneInRoom) return;
        FrontRoomsPhoneLink.AddMark(floor, FrontRoomsPhoneLink.Mark.DocumentSource, phoneRoom);
        if (floor == 4 && !phoneE3Room && id.StartsWith("memo:", StringComparison.Ordinal))
        {
            phoneE3Room = true;
            phoneE3At = phoneRoom;
        }
    }

    string PhonePlace()
    {
        if (map == null || playerRoot == null) return "?";
        var cell = map.CellOf(playerRoot.position);
        if (map.InStation(cell)) return "the station";
        if (map.InStairwell(cell)) return "a stairwell";
        return phoneInRoom ? phoneRoomName + " " + phoneRoom : cell.ToString();
    }

    static string Pct(float charge01) => Mathf.RoundToInt(Mathf.Clamp01(charge01) * 100f).ToString(CultureInfo.InvariantCulture) + " %";
}
