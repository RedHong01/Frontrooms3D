using System;
using System.Collections.Generic;
using System.Globalization;
using FrontRooms.Map;
using UnityEngine;

/// <summary>
/// The floor-1 set piece, the game's half (Red 2026-12-17 in 总控's chat, quoting the proposal, then 「就这么改」: "一楼开局区本来就是
/// 手工搭的。加一个固定房间：玩家拿到钥匙后，隔着玻璃看到敌人走过，灯一片片熄灭，然后它朝一个响铃的电话走去。"; MAP_GENERATION.md
/// "The floor-1 set piece"). The map's half is the start group's gallery (FrontRoomsStartGroup.TryGallery: a straight lit hall of
/// 6-8 cells behind a pane in the reception's west or east wall, one arch at its far end). This file plays the beat in it, once a
/// run, on floor 1, when the gallery was planned:
/// - Armed at the first key taken in the reception (the stair key, or the door key where a reception still has one:
///   map.DoorKeyTaken || map.StationKeyIsTaken). Then, as play resumes after the take (OP8, 12-19: it no longer waits for the
///   pane's view, which only stamps what the player saw: SetPiecePaneInView, setPieceSeenAt), the beat runs:
///   Walk: the Relay steps in through the far arch (from its outside cell, never seen appearing) and walks toward the glass at
///   SetPieceWalkSpeed; each lamp circuit it leaves sheds behind it (FrontRoomsTerritoryLamps.ShedNow: "darkness is where it has
///   been"). Stand: it stops SetPieceStandMetres from the glass (13.5 m, past its 12 m calm sight) and canvasses; its own circuit
///   sheds SetPieceShedInStand in. Ring: the desk phone at the far end rings (游戏视觉's FrontRoomsDeskPhoneRing); it turns
///   SetPieceTurnReaction after the first burst (Turn), walks back to the phone (ToPhone, SetPieceReturnSpeed); the ringing stops
///   as it reaches it (Answer); it stands there, then leaves by the arch (Leave) and is gone (Done): Away.
/// - It cannot lock on or chase (A40: no chase while the player learns floor 1; S3's charge, below, ends at the sealed glass): it
///   is the Relay's own rig (the Hunter, the one FrontRoomsSoundDirector binds) driven along the script while the hunter is not
///   Released; the hunter, the director and
///   the learning window never hear of it. The hunter is Dormant or Away all through: the run's first send is held from the
///   arming until SetPieceHoldAfter after the beat (FirstSendMayStep reads SetPieceHoldsFirstSend), so the two never meet.
/// - Given up (Skipped, logged): the run's first send came first or the hunter is out; the floor left (OP8, 12-19, dropped
///   the skip for no view within SetPiecePendingSeconds). The show stop then teaches as before, and it stays for the run's first send after the beat.
/// - The pane is sealed (the reception's doors are its only way out): no E on it, no break, no pry, a solid block in the opening
///   (SealSetPieceWindow, at every build of that window).
/// - Logs: one SETPIECE line per step; events rows "setpiece" (armed, start, seen, closet nudge, shed, ring, charge, no charge, answered, away, skipped).
/// - TR14 (12-17; Red 「开子对话做最急的 5 条」, 20_requests.md TR14, 10_proposal.md §15 F11): a cause seen and heard. Its steps
///   are heard through the glass while the player is in the reception (FrontRoomsRelaySound.ScriptedBehindGlass: the rig's own
///   Step, as seen, muffled by the pane); the reception's own lamps sag from when it comes within SetPieceWarnMetres (30 m, the
///   real warning's stage 1; OP8, 12-19; its stand before) until it reaches the phone and come home as it leaves
///   (SetPieceWarnStage: W1 stage 1 for the warning lamps, with the hum bed's groan and [LIGHTS DIP]; held through
///   the turn and the walk to the phone since 12-19, 教程设计: in play the room stays dim while the Relay is near); it turns on
///   the phone's first burst; the seal is
///   see-through for sight (FrontRoomsSightLine), so a lamp going out in the gallery is a shed in view. The ring's own sound is
///   the sound line's: the project has no desk-phone ring yet, so FrontRoomsAnomalies.RingHeard stays off.
/// - TR14's option (Red 12-17 「要做」): the call. After the sign-in the reception terminal's set 21 has a 6th item, Call hall
///   desk (SetPieceDialMemo; the player never reads the word gallery). Opened while the Relay walks to or stands at the glass, it rings the far phone: the cause is the
///   player's. The stand then lasts up to SetPieceDialWait for the call, and the phone rings by itself after that as before. At
///   any other time the line says No answer. and nothing rings (a ringing phone always has it coming). {LINE_214} (GuardToken)
///   prints Ringing. or No answer.
/// - TR15's line: the rule card (GoesToRingingPhone) is filed only if the player watched it walk to the phone and the ring was
///   perceived: heard (RingHeard, in the reception, during a burst) or the far phone seen ringing (游戏视觉's held red glow; in view
///   within SetPieceRingSeenMetres while it rings, the line clear but for the seal). This file posts no sound itself (rule 24).
/// - S3's charge (CS1, 2026-12-19; 教程设计 on Red's 「全部按推荐」 09:00, "安全演示放在 S3，由教程设计确认"; 20_requests.md CS1,
///   10_proposal.md §3c "S3 with the chase signals"): at the stand's end (by itself or by the player's call) a player it can see
///   through the pane (SetPieceSeesPlayer: in the reception, not Hiding, the line from its eye clear but for the seal; no range,
///   a show exception) is charged: it runs at the glass at the Relay's chase speed (Charge), stops SetPieceGlassStopMetres short of the
///   sealed glass and holds SetPieceAtGlassSeconds (AtGlass), then the phone rings (or, called, already rings) and it turns,
///   walks back to it from the glass and leaves as before. A hidden player is never charged: it stands, the phone rings, it
///   goes. The charge's first frame raises SetPieceChargeStarted (CS3's body sound, CS2's live change round it); each spot it
///   stood at and leaves raises SetPieceLeftSpot (CS2's trace). Charge and AtGlass sit inside Walk..Leave, so the first send's
///   hold, the release hold (FLOOR CHECK IN PROGRESS) and the lesson window cover them, and the sag holds through them.
/// The same on desktop, iPhone, iPad and WebGL.
/// </summary>
public sealed partial class FrontRooms3DGame
{
    // The beat (SP, tuned by eye): walk paces (m/s), the stand, the stand's shed, the listen, the turn, the answer (s).
    const float SetPieceWalkSpeed = 1.45f, SetPieceReturnSpeed = 1.6f, SetPieceLeaveSpeed = 1.45f;
    const float SetPieceStandSeconds = 2.6f, SetPieceShedInStand = .8f, SetPieceRingAfterShed = 1.1f, SetPieceListenSeconds = 1.2f;
    const float SetPieceTurnSeconds = .8f, SetPieceAnswerSeconds = 1.6f, SetPieceTurnDegPerSecond = 220f;
    // TR14: it turns this long after the phone's first burst (SetPieceListenSeconds only with no phone standing); TR15: the far
    // phone counts as seen ringing within this many metres of the eye (the whole reception to an 8-cell gallery's far desk:
    // 游戏视觉's glow is held at 1/60 of the screen height at any distance, its red wash shows round the Relay's outline).
    const float SetPieceTurnReaction = .3f, SetPieceRingSeenMetres = 40f;
    // S3's charge (CS1): where it stops at the sealed glass (its body's front a hand short of the seal) and how long it holds there.
    const float SetPieceGlassStopMetres = .8f, SetPieceAtGlassSeconds = 1.5f;
    /// <summary>TR14's option: set 21's 6th item, Call hall desk (the reception terminal's MemoRead index).</summary>
    public const int SetPieceDialMemo = 5;
    /// <summary>TR14's option: how long it stands at the glass for the player's call, once the player has signed in.</summary>
    public const float SetPieceDialWait = 12f;
    /// <summary>Where it stops: this far from the glass (past the Relay's 12 m calm sight).</summary>
    public const float SetPieceStandMetres = 13.5f;
    /// <summary>The first send stays held this long after the beat, and at most SetPiecePendingSeconds while the beat is armed (OP8:
    /// it starts as play resumes after the take, so only a long pause comes near that).</summary>
    // SetPieceHoldAfter: 20 s until the encounter pace (Red 2026-12-21: meet the Relay sooner); the beat and the hunter still never meet.
    public const float SetPieceHoldAfter = 10f, SetPiecePendingSeconds = 90f;
    /// <summary>OP8 (12-19): the reception's warning starts once it comes this near the player: the real warning's stage-1 band
    /// (FrontRoomsMapHunter's WarnStage1Enter, public as FirstSendMaxW).</summary>
    public const float SetPieceWarnMetres = FrontRoomsMapHunter.FirstSendMaxW;
    /// <summary>The view that starts it: the pane within this many degrees of the look and metres of the eye.</summary>
    public const float SetPieceViewDegrees = 50f, SetPieceViewMetres = 16f;
    // The desk at the far end: its back off the far wall, and where the Relay stands to answer (from the desk's front).
    const float SetPieceDeskGap = .04f, SetPieceDeskDepth = .762f, SetPieceAnswerStandoff = .45f;
    // The pane's opening (FrontRoomsMapWorld's window kit: 1.367 x 1.617 m of glass, 0.3665 m up) and the seal's block.
    const float SetPieceGlassCentreY = 1.175f, SetPieceGlassWidth = 1.37f, SetPieceGlassHeight = 1.62f;

    /// <summary>The beat's stages. 12-19 (CS1): S3's Charge and AtGlass sit between Stand and Ring on purpose, inside Walk..Leave,
    /// which the first send's hold, the release hold, the lesson window and WarnStagedNow (the black and white) read as ranges. Keep the
    /// order; tell 关卡设计 (the release hold), 躲藏 (the lesson window) and 游戏视觉 (FrontRoomsWarnLook) before changing it.</summary>
    public enum SetPieceStage { Off, Armed, Walk, Stand, Charge, AtGlass, Ring, Turn, ToPhone, Answer, Leave, Done, Skipped }

    /// <summary>Where the beat is (tools and tests).</summary>
    public SetPieceStage SetPieceNow => setPieceStage;
    /// <summary>Why it was given up or never armed (null while it may still play or once it played).</summary>
    public string SetPieceWhy => setPieceWhy;
    /// <summary>The circuits it shed, in order (tools).</summary>
    public int SetPieceSheds => setPieceSheds;

    /// <summary>S3 (CS1): the charge's first frame, from its body (the point SetPieceWarnFrom gives the warning lamps): CS3's body
    /// sound plays once behind the glass, CS2's live change starts round it. This file plays and shows nothing itself.</summary>
    public static event Action<Vector3> SetPieceChargeStarted;
    /// <summary>S3 (CS1, CS2's trace): a spot on the gallery's line it stood at and now leaves, its feet, once each: its stand (in
    /// both branches; atGlass false) and, after a charge, its stop at the glass (atGlass true).</summary>
    public static event Action<Vector3, bool> SetPieceLeftSpot;

    /// <summary>S3 (CS1): whether the stand's end charges: a player it can see through the pane who is not hiding; never a hidden one.</summary>
    public static bool SetPieceCharges(bool playerHiding, bool seenThroughPane) => !playerHiding && seenThroughPane;

    /// <summary>The stages that play the beat (Walk..Leave, S3's charge inside): the run's first send and the release hold wait
    /// on them, and the rig is the set piece's.</summary>
    public static bool SetPieceStagePlays(SetPieceStage stage) => stage >= SetPieceStage.Walk && stage <= SetPieceStage.Leave;

    /// <summary>OP8 (12-19): the beat starts once armed and in play (the stair key's close-up over); the pane's view is not asked.</summary>
    public static bool SetPieceStartsAtTake(bool armed, bool inPlay) => armed && inPlay;

    /// <summary>OP8 (12-19): the reception's warning while the set piece plays: the player in the reception, the beat from its
    /// walk-in to its reaching the phone (Walk..ToPhone), once it has come within SetPieceWarnMetres of the player (latched).</summary>
    public static bool SetPieceWarns(SetPieceStage stage, bool cameNear, bool playerInReception) =>
        playerInReception && cameNear && stage >= SetPieceStage.Walk && stage <= SetPieceStage.ToPhone;

    /// <summary>S3 (CS1): the "seen" line from the Relay's eye (ModuleUnits.RelayEye over <paramref name="relayFeet"/>) to a
    /// player's eye: clear but for marked colliders (the seal; FrontRoomsSightLine). It starts inside its body and stops short of
    /// the player's. No light test (rule 11: darkness is never cover). No range: a show exception, so every watching player sees
    /// the demonstration (in play it sees 12 m calm, 15 m in a chase).</summary>
    public static bool SetPieceSightClear(Vector3 relayFeet, Vector3 playerEye)
    {
        var from = relayFeet + Vector3.up * ModuleUnits.RelayEye;
        var d = playerEye - from;
        var length = d.magnitude;
        var shortOf = ModuleUnits.PlayerRadius + .15f;
        if (length <= shortOf) return true;
        return FrontRoomsSightLine.Clear(from, playerEye - d / length * shortOf);
    }

    SetPieceStage setPieceStage;
    string setPieceWhy;
    StartGroupLayout setPieceLayout;
    float setPieceArmedAt = -1f, setPieceStageAt, setPieceEndedAt = -1f, setPieceSeenAt = -1f;
    Vector3 setPieceFeet, setPieceFacing;
    bool setPieceMoving, setPieceOwnsRig, setPieceStandShedTried, setPieceSawToPhone, setPieceRingPerceived;
    // S3: it stood at the glass's 13.5 m (Stand reached), it charged, the far phone was rung this beat (once).
    bool setPieceStood, setPieceCharged, setPieceRang;
    // OP8: it has come within SetPieceWarnMetres of the player this beat (the reception's warning, latched until the phone).
    bool setPieceNear;
    // OP5: the lesson closet's door has swung wider this beat (once).
    bool setPieceNudged;
    float setPieceRingAt = -1f;
    bool setPieceDialPending, setPieceDialled, setPieceDialHooked;
    string setPieceLine = "No answer.";

    /// <summary>TR14's option: what {LINE_214} says (an English key): Ringing. once the player's call went through or while the
    /// far phone rings, else No answer.</summary>
    public string SetPieceLineWord => setPieceLine;
    FrontRooms.Audio.FrontRoomsRelaySound setPieceSound;
    int setPieceSheds, setPieceLeg;
    readonly List<GridCoord> setPieceScratch = new List<GridCoord>();
    /// <summary>The gallery's first cells that never shed in the beat (G0..G2, 0-9 m from the glass): the lit ground between.</summary>
    const int SetPieceLitCells = 3;
    readonly List<FrontRoomsLampCircuits.Key> setPieceShed = new List<FrontRoomsLampCircuits.Key>();
    FrontRoomsLampCircuits.Key setPiecePrevCircuit;
    GameObject setPieceProps;
    FrontRoomsDeskPhoneRing setPiecePhone;
    FrontRoomsMapWorld setPieceSealMap;
    readonly List<GameObject> setPieceSeals = new List<GameObject>();

    /// <summary>
    /// The run's first send waits (FirstSendMayStep): from the arming until the beat starts (as play resumes; OP8), at most SetPiecePendingSeconds;
    /// while it plays; and SetPieceHoldAfter after it. Never off floor 1.
    /// </summary>
    bool SetPieceHoldsFirstSend =>
        floor == 1 && (setPieceStage == SetPieceStage.Armed && setPieceArmedAt >= 0f && elapsed - setPieceArmedAt < SetPiecePendingSeconds
            || SetPiecePlaying
            || setPieceStage == SetPieceStage.Done && elapsed - setPieceEndedAt < SetPieceHoldAfter);

    bool SetPiecePlaying => SetPieceStagePlays(setPieceStage);

    // ---------- The run's start (ReceptionRunBegin, right after the station is held, before Begin) ----------

    void SetPieceRunBegin()
    {
        SetPieceClear();
        setPieceWhy = null;
        setPieceStage = SetPieceStage.Off;
        // Floor 1's start (the floor number may still be the last run's here: the prebuild sets it just after).
        if (map == null || stationPlan == null || !map.HasStation || map.StationLayout.floorStation) return;
        setPieceLayout = map.StationLayout;
        if (!setPieceLayout.HasGallery)
        {
            setPieceWhy = "no gallery (" + (stationPlan.galleryWhy ?? (FrontRoomsStartGroup.GalleryOn ? "not planned" : "switched off")) + ")";
            Log("SETPIECE · floor 1 has " + setPieceWhy + "; the show stop teaches the first sighting as before");
            Event("setpiece", "none: " + setPieceWhy);
            return;
        }
        setPieceStage = SetPieceStage.Armed;
        setPieceArmedAt = -1f;
        // TR14's option: the reception terminal's Call hall desk (static event; a handler of a game that is gone takes itself off).
        FrontRoomsTerminalScreen.MemoRead -= OnSetPieceMemoRead;
        FrontRoomsTerminalScreen.MemoRead += OnSetPieceMemoRead;
        setPieceDialHooked = true;
        map.WindowBuilt -= OnSetPieceWindowBuilt;
        map.WindowBuilt += OnSetPieceWindowBuilt;
        setPieceSealMap = map;
        SealSetPieceWindowIfBuilt();
        var l = setPieceLayout;
        Log("SETPIECE · the gallery: " + (stationPlan.gallery ?? "?") + ", G0 " + l.Gallery(0) + " to " + l.GalleryArchIn + ", arch to " + l.GalleryArchOut
            + ", the pane on the " + (l.gallerySide < 0 ? "west" : "east") + " wall of " + l.GalleryWindowIn + " (sealed); the beat arms at the first key taken in the reception"
            + (territoryLamps != null && territoryLamps.Enabled ? "" : "; the territory lamps are off, so nothing sheds"));
    }

    // The run goes (a new run, OnDestroy): the props and the seals, the rig given back.
    void SetPieceClear()
    {
        SetPieceDropProps();
        foreach (var seal in setPieceSeals)
            if (seal != null)
            {
                FrontRoomsSightLine.SetSeeThrough(seal.GetComponent<Collider>(), false);
                Destroy(seal);
            }
        setPieceSeals.Clear();
        FrontRoomsSightLine.Prune();
        if (setPieceSealMap != null) setPieceSealMap.WindowBuilt -= OnSetPieceWindowBuilt;
        setPieceSealMap = null;
        if (setPieceOwnsRig) ReleaseSetPieceRig();
        setPieceShed.Clear();
        setPieceSheds = 0;
        setPieceStandShedTried = setPieceSawToPhone = setPieceRingPerceived = setPieceStood = setPieceCharged = setPieceRang = setPieceNear = setPieceNudged = false;
        setPieceRingAt = -1f;
        setPieceDialPending = setPieceDialled = false;
        setPieceLine = "No answer.";
        if (setPieceDialHooked) FrontRoomsTerminalScreen.MemoRead -= OnSetPieceMemoRead;
        setPieceDialHooked = false;
        setPiecePrevCircuit = default;
        setPieceEndedAt = setPieceSeenAt = -1f;
    }

    // ---------- Each frame of map play (UpdateRelayRig's first call): the beat, and the rig while it plays ----------

    /// <summary>
    /// UpdateRelayRig's hook: advance the beat; true while the set piece drives the Hunter rig this frame (then UpdateRelayRig
    /// does nothing else). Never while the hunter is Released.
    /// </summary>
    bool SetPieceDrivesRig(float dt)
    {
        if (setPieceStage == SetPieceStage.Off) return false;
        if (floor != 1 || map == null || !map.HasStation || !map.StationLayout.HasGallery)
        {
            SkipSetPiece(floor != 1 ? "floor 1 left" : "the station or its gallery went");
            SetPieceDropProps();
            if (setPieceOwnsRig) ReleaseSetPieceRig();
            return false;
        }
        // The far desk and its phone stand with their chunk while floor 1 lasts, before and after the beat too.
        UpdateSetPieceProps();
        if (setPieceStage == SetPieceStage.Done || setPieceStage == SetPieceStage.Skipped)
        {
            if (setPieceOwnsRig) ReleaseSetPieceRig();
            return false;
        }
        if (relay != null && relay.Released)
        {
            SkipSetPiece("the Relay is out");
            return false;
        }
        if (setPieceStage == SetPieceStage.Armed)
        {
            UpdateSetPieceArmed();
            return false;
        }
        AdvanceSetPiece(dt);
        NoteSetPieceSeen();
        if (!SetPiecePlaying)
        {
            if (setPieceOwnsRig) ReleaseSetPieceRig();
            return false;
        }
        DriveSetPieceRig(dt);
        return true;
    }

    void UpdateSetPieceArmed()
    {
        if (setPieceArmedAt < 0f)
        {
            var taken = map.DoorKeyTaken || map.StationKeyIsTaken;
            if (!taken) return;
            setPieceArmedAt = elapsed;
            Log("SETPIECE · armed: " + (map.DoorKeyTaken ? "the door key" : "the stair key") + " taken at " + elapsed.ToString("0.0", CultureInfo.InvariantCulture)
                + " s; the beat starts as play resumes (OP8), and the run's first send waits for it");
            Event("setpiece", "armed");
        }
        if (relay != null && relay.FirstSendDone)
        {
            SkipSetPiece("the run's first send came first");
            return;
        }
        // OP8 (12-19, Red 「按这个改」 in 教程设计's chat): the beat starts as play resumes after the take, not at the pane's view,
        // so stage 3's hold runs from the take and no path leaves the reception before it ends; the view only stamps what the
        // player saw (NoteSetPieceSeen). The 90 s skip for no view is gone.
        if (!SetPieceStartsAtTake(setPieceArmedAt >= 0f, phase == Phase.Playing)) return;
        StartSetPiece();
    }

    // The pane in view: the player in the station, the pane's opening in the frustum, within the angle and the distance, the line clear.
    bool SetPiecePaneInView(out float metres, out float degrees)
    {
        metres = degrees = 0f;
        if (cam == null || playerRoot == null || !map.InStation(map.CellOf(playerRoot.position))) return false;
        var centre = SetPiecePaneCentre();
        var eye = cam.transform.position;
        var to = centre - eye;
        metres = to.magnitude;
        if (metres > SetPieceViewMetres || metres < .3f) return false;
        degrees = Vector3.Angle(cam.transform.forward, to);
        if (degrees > SetPieceViewDegrees) return false;
        if (!FrontRoomsDeskStill.InView(cam, new Bounds(centre, new Vector3(.2f, SetPieceGlassHeight, SetPieceGlassWidth)))) return false;
        // The line to a point just short of the glass (the seal's block stands in the opening itself).
        var near = centre - to.normalized * .3f;
        return !Physics.Linecast(eye, near, ~0, QueryTriggerInteraction.Ignore);
    }

    // The pane's centre, world: on the wall line between the station cell and G0, the glass's height.
    Vector3 SetPiecePaneCentre()
    {
        var l = setPieceLayout;
        var cs = MapGrid.CellSize;
        var x = l.gallerySide < 0 ? l.station.x * cs : (l.station.x + l.station.w) * cs;
        var z = (l.station.y + l.galleryRow + .5f) * cs;
        return map.transform.TransformPoint(new Vector3(x, SetPieceGlassCentreY, z));
    }

    // A point on the gallery's centre line, world, <paramref name="metres"/> from the glass.
    Vector3 SetPieceLine(float metres)
    {
        var l = setPieceLayout;
        var cs = MapGrid.CellSize;
        var x = (l.gallerySide < 0 ? l.station.x * cs : (l.station.x + l.station.w) * cs) + l.gallerySide * metres;
        var z = (l.station.y + l.galleryRow + .5f) * cs;
        return map.transform.TransformPoint(new Vector3(x, 0f, z));
    }

    // The far wall's distance from the glass, and the answer spot's (in front of the desk).
    float SetPieceFarWall => setPieceLayout.galleryLength * MapGrid.CellSize;
    float SetPieceAnswerMetres => SetPieceFarWall - SetPieceDeskGap - SetPieceDeskDepth - SetPieceAnswerStandoff;

    // ---------- The beat ----------

    // The way in and out: through the far arch's real opening (MapArch's span, off-centre by the edge's hash), so the body
    // never clips the wall beside it. Out: SetPieceArchStandoff outside the wall line; In: as far inside; Line: on the gallery's
    // centre line at the opening, kept clear of the desk's front.
    const float SetPieceArchStandoff = .75f, SetPieceArchOutside = 1.6f, SetPieceDeskClear = .6f;

    void SetPieceArch(out Vector3 outside, out Vector3 inside, out Vector3 line, out Vector3 gone)
    {
        var l = setPieceLayout;
        var a = l.GalleryArchIn.y < l.GalleryArchOut.y ? l.GalleryArchIn : l.GalleryArchOut;
        MapArch.Opening(map.Cache.Generator.Seed, a, true, out _, out var centre);
        var cs = MapGrid.CellSize;
        var x = a.x * cs + centre;
        var wallZ = (a.y + 1) * cs;
        var outward = l.galleryArchSide;
        outside = map.transform.TransformPoint(new Vector3(x, 0f, wallZ + outward * SetPieceArchStandoff));
        inside = map.transform.TransformPoint(new Vector3(x, 0f, wallZ - outward * SetPieceArchStandoff));
        gone = map.transform.TransformPoint(new Vector3(x, 0f, wallZ + outward * SetPieceArchOutside));
        var glassX = l.gallerySide < 0 ? l.station.x * cs : (l.station.x + l.station.w) * cs;
        var along = Mathf.Min(Mathf.Abs(x - glassX), SetPieceFarWall - SetPieceDeskGap - SetPieceDeskDepth - SetPieceDeskClear);
        line = SetPieceLine(along);
    }

    void StartSetPiece()
    {
        SetPieceArch(out _, out _, out _, out var gone);
        setPieceFeet = gone;
        setPieceFacing = SetPieceFlat(SetPieceLine(SetPieceStandMetres) - gone);
        setPieceLeg = 0;
        setPiecePrevCircuit = default;
        SetPieceStageTo(SetPieceStage.Walk);
        Log("SETPIECE · it starts at " + elapsed.ToString("0.0", CultureInfo.InvariantCulture) + " s (" + (elapsed - setPieceArmedAt).ToString("0.0", CultureInfo.InvariantCulture)
            + " s after the arming, as play resumes; OP8): the Relay steps in by the far arch");
        Event("setpiece", "start");
    }

    // OP8: what the player saw, now that the beat does not wait for it: the first time the pane is in view while it plays (the
    // "seen" log and event), and the warning's latch, once it comes within SetPieceWarnMetres of the player.
    void NoteSetPieceSeen()
    {
        if (!SetPiecePlaying || playerRoot == null) return;
        if (setPieceSeenAt < 0f && phase == Phase.Playing && SetPiecePaneInView(out var metres, out var degrees))
        {
            setPieceSeenAt = elapsed;
            Log("SETPIECE · the pane seen at " + elapsed.ToString("0.0", CultureInfo.InvariantCulture) + " s (" + (elapsed - setPieceArmedAt).ToString("0.0", CultureInfo.InvariantCulture)
                + " s after the arming, in " + setPieceStage + ", the pane " + metres.ToString("0.0", CultureInfo.InvariantCulture) + " m off, "
                + degrees.ToString("0", CultureInfo.InvariantCulture) + " deg from the look)");
            Event("setpiece", "seen");
        }
        if (!setPieceNear && SetPieceFlat(playerRoot.position - setPieceFeet).magnitude <= SetPieceWarnMetres)
        {
            setPieceNear = true;
            Log("SETPIECE · it comes within " + SetPieceWarnMetres.ToString("0", CultureInfo.InvariantCulture) + " m of the player in " + setPieceStage
                + ": the reception's warning starts");
        }
        // OP5 (教程设计's S3; TW8, 12-20): at the reception's first flicker the lesson closet's door swings a little wider by itself, so the
        // eye goes to it as E · HIDE opens (LessonOffered). Asked again each frame of the walk-in while the closet refuses (its door moves,
        // the player is in its way or in it), never once the warden stands. The picture only: the closet tells the sound
        // (FrontRoomsHideCloset.Nudged).
        if (!setPieceNear || setPieceNudged || setPieceStage != SetPieceStage.Walk) return;
        var closet = map.LessonCloset;
        if (closet == null || !closet.Nudge()) return;
        setPieceNudged = true;
        Log("SETPIECE · the lesson closet's door swings wider");
        Event("setpiece", "closet nudge");
    }

    void SetPieceStageTo(SetPieceStage stage)
    {
        setPieceStage = stage;
        setPieceStageAt = elapsed;
        setPieceLeg = 0;
    }

    void SkipSetPiece(string why)
    {
        if (setPieceStage == SetPieceStage.Skipped || setPieceStage == SetPieceStage.Done || setPieceStage == SetPieceStage.Off) return;
        var was = setPieceStage;
        setPieceWhy = why;
        if (setPiecePhone != null) setPiecePhone.Ring(false);
        if (setPieceOwnsRig) ReleaseSetPieceRig();
        setPieceStage = SetPieceStage.Skipped;
        setPieceEndedAt = elapsed;
        Log("SETPIECE · given up (" + why + ") in " + was + "; the show stop teaches as before");
        Event("setpiece", "skipped: " + why);
    }

    void AdvanceSetPiece(float dt)
    {
        var t = elapsed - setPieceStageAt;
        setPieceMoving = false;
        SetPieceArch(out var outside, out var inside, out var line, out var gone);
        if (setPieceStage >= SetPieceStage.Charge && setPieceStage <= SetPieceStage.ToPhone) NoteSetPieceRing();
        switch (setPieceStage)
        {
            case SetPieceStage.Walk:
            {
                // In: the outside standoff, through the opening, onto the line, then along it toward the glass to the stand.
                var target = setPieceLeg == 0 ? outside : setPieceLeg == 1 ? inside : setPieceLeg == 2 ? line : SetPieceLine(SetPieceStandMetres);
                if (setPieceDialPending && setPieceLeg >= 2)
                {
                    setPieceDialPending = false;
                    SetPieceRing("the player's call from the reception terminal, now it is on the gallery's line");
                    break;
                }
                if (WalkSetPiece(target, SetPieceWalkSpeed, dt))
                {
                    if (setPieceLeg < 3) setPieceLeg++;
                    else
                    {
                        setPieceStood = true;
                        SetPieceStageTo(SetPieceStage.Stand);
                        Log("SETPIECE · it stands " + SetPieceStandMetres.ToString("0.0", CultureInfo.InvariantCulture) + " m from the glass");
                    }
                }
                ShedBehindSetPiece();
                break;
            }
            case SetPieceStage.Stand:
                FaceSetPiece(SetPiecePaneCentre(), dt);
                if (t >= SetPieceShedInStand && !setPieceStandShedTried)
                {
                    setPieceStandShedTried = true;
                    if (territoryLamps != null && territoryLamps.Enabled) ShedSetPieceCircuit(territoryLamps.Circuits.CircuitOf(map.CellOf(setPieceFeet)), "where it stands");
                }
                // TR14's option: signed in, it stands up to SetPieceDialWait for the player's call; then the phone rings by itself.
                // S3 (CS1): at the stand's end a player it can see through the pane is charged first (SetPieceStandEnds).
                if (t >= (map.ReceptionSignedIn ? SetPieceDialWait : SetPieceStandSeconds)) SetPieceStandEnds(false);
                break;
            case SetPieceStage.Charge:
                // S3 (CS1): straight at the glass along the gallery's line at its chase speed; it stops short of the seal.
                if (WalkSetPiece(SetPieceLine(SetPieceGlassStopMetres), SetPieceChargeSpeed, dt))
                {
                    SetPieceStageTo(SetPieceStage.AtGlass);
                    Log("SETPIECE · it stops at the sealed glass, " + SetPieceGlassStopMetres.ToString("0.0", CultureInfo.InvariantCulture) + " m off");
                }
                break;
            case SetPieceStage.AtGlass:
                FaceSetPiece(SetPiecePaneCentre(), dt);
                if (t >= SetPieceAtGlassSeconds) SetPieceRing(setPieceDialled ? "the player's call, after the charge" : "by itself, after the charge");
                break;
            case SetPieceStage.Ring:
                // TR14: it turns on the ring's first burst (burst 1 starts with Ring(true)), a beat's reaction later; the old fixed
                // listen only when no phone stands (the far chunk not built).
                if (setPieceRingAt < 0f && setPiecePhone != null && setPiecePhone.Bursts >= 1)
                {
                    setPieceRingAt = elapsed;
                    Log("SETPIECE · the first ring: it turns to the phone");
                }
                if (setPieceRingAt >= 0f ? elapsed - setPieceRingAt >= SetPieceTurnReaction : t >= SetPieceListenSeconds) SetPieceStageTo(SetPieceStage.Turn);
                break;
            case SetPieceStage.Turn:
                FaceSetPiece(SetPieceLine(SetPieceAnswerMetres), dt);
                if (t >= SetPieceTurnSeconds)
                {
                    // S3 (CS2's trace): the spot it stood at and leaves now: the glass after a charge, else its stand.
                    if (setPieceCharged || setPieceStood) SetPieceLeaves(setPieceCharged);
                    SetPieceStageTo(SetPieceStage.ToPhone);
                }
                break;
            case SetPieceStage.ToPhone:
                // The rule card (交互设计's codex): learnt only if the player watched it go to the phone and (TR15) the ring was heard
                // or the phone seen ringing (NoteSetPieceRing).
                if (!setPieceSawToPhone && SetPiecePaneInView(out _, out _)) setPieceSawToPhone = true;
                if (WalkSetPiece(SetPieceLine(SetPieceAnswerMetres), SetPieceReturnSpeed, dt))
                {
                    if (setPiecePhone != null) setPiecePhone.Ring(false);
                    if (setPieceSawToPhone && setPieceRingPerceived && FrontRoomsCodex.Learn(FrontRoomsRule.GoesToRingingPhone)) Log("SETPIECE · codex: it goes to a ringing phone (learnt)");
                    else if (!setPieceRingPerceived) Log("SETPIECE · codex: not filed (the ring was neither heard nor seen)");
                    else if (!setPieceSawToPhone) Log("SETPIECE · codex: not filed (its walk to the phone was not watched)");
                    SetPieceStageTo(SetPieceStage.Answer);
                    Log("SETPIECE · it reaches the phone; the ringing stops (" + (setPiecePhone != null ? setPiecePhone.Bursts : 0) + " rings)");
                    Event("setpiece", "answered");
                }
                break;
            case SetPieceStage.Answer:
                FaceSetPiece(SetPieceLine(SetPieceFarWall + 1f), dt);
                if (t >= SetPieceAnswerSeconds) SetPieceStageTo(SetPieceStage.Leave);
                break;
            case SetPieceStage.Leave:
            {
                // Out: onto the line at the opening, through it, and on out of sight; then it is Away.
                var target = setPieceLeg == 0 ? line : setPieceLeg == 1 ? inside : setPieceLeg == 2 ? outside : gone;
                if (WalkSetPiece(target, SetPieceLeaveSpeed, dt))
                {
                    if (setPieceLeg < 3) setPieceLeg++;
                    else
                    {
                        setPieceEndedAt = elapsed;
                        SetPieceStageTo(SetPieceStage.Done);
                        Log("SETPIECE · it leaves by the arch: Away at " + elapsed.ToString("0.0", CultureInfo.InvariantCulture) + " s (" + setPieceSheds
                            + " circuit(s) shed); the first send stays held " + SetPieceHoldAfter.ToString("0", CultureInfo.InvariantCulture) + " s more");
                        Event("setpiece", "away");
                    }
                }
                break;
            }
        }
    }

    static Vector3 SetPieceFlat(Vector3 v) => new Vector3(v.x, 0f, v.z);

    void SetPieceRing(string why)
    {
        SetPieceStageTo(SetPieceStage.Ring);
        setPieceRingAt = -1f;
        if (!setPieceRang) SetPieceRingPhone(why);
    }

    // The far phone starts ringing, once a beat (S3: a call that ends the stand in a charge rings it before the Ring stage).
    void SetPieceRingPhone(string why)
    {
        setPieceRang = true;
        if (setPiecePhone != null) setPiecePhone.Ring(true);
        Log("SETPIECE · the phone at the far end rings (" + why + ")" + (setPiecePhone == null ? " (no phone: the far chunk is not built)" : ""));
        Event("setpiece", "ring " + (setPieceDialled ? "(the player's call)" : "(by itself)"));
    }

    // S3 (CS1): the stand's end, by itself or by the player's call. A player it can see through the pane who is not hiding is
    // charged first (a call rings the phone meanwhile, and it turns to it after the hold at the glass); else the phone rings now.
    void SetPieceStandEnds(bool called)
    {
        var why = called ? "the player's call from the reception terminal" : "by itself";
        var hiding = Hiding;
        var seen = !hiding && SetPieceSeesPlayer();
        if (!SetPieceCharges(hiding, seen))
        {
            Log("SETPIECE · the stand ends: " + (hiding ? "the player is hiding" : "the player is not seen through the pane") + ", so no charge");
            Event("setpiece", hiding ? "no charge: hiding" : "no charge: not seen");
            SetPieceRing(why);
            return;
        }
        if (called) SetPieceRingPhone(why);
        setPieceCharged = true;
        SetPieceLeaves(false);
        SetPieceStageTo(SetPieceStage.Charge);
        Log("SETPIECE · it sees the player through the pane: it charges the glass at " + SetPieceChargeSpeed.ToString("0.0", CultureInfo.InvariantCulture)
            + " m/s from " + SetPieceStandMetres.ToString("0.0", CultureInfo.InvariantCulture) + " m");
        Event("setpiece", "charge");
        SetPieceChargeStarted?.Invoke(setPieceFeet);
    }

    // S3 (CS2's trace): a spot on the gallery's line it stood at and leaves now.
    void SetPieceLeaves(bool atGlass)
    {
        Log("SETPIECE · it leaves " + (atGlass ? "the glass (the charge's stop)" : "where it stood"));
        SetPieceLeftSpot?.Invoke(setPieceFeet, atGlass);
    }

    // S3 (CS1): it sees the player through the pane: the player in the reception (the gallery's only view of anyone is the pane)
    // and the sight line clear (SetPieceSightClear).
    bool SetPieceSeesPlayer() =>
        cam != null && playerRoot != null && map != null && map.InStation(map.CellOf(playerRoot.position))
        && SetPieceSightClear(setPieceFeet, cam.transform.position);

    // S3 (CS1): the charge's pace: the Relay's chase speed for the run's tier (ChasePace's reading), never below its walk.
    float SetPieceChargeSpeed => Mathf.Max(SetPieceWalkSpeed, hunterTuning.chaseSpeed * ChasePace);

    // TR14's option: the reception terminal's MemoRead. Set 20 has 4 memos, so index SetPieceDialMemo is set 21's Call hall desk.
    void OnSetPieceMemoRead(FrontRoomsTerminalScreen screen, int memo)
    {
        if (this == null) { FrontRoomsTerminalScreen.MemoRead -= OnSetPieceMemoRead; return; }
        if (memo != SetPieceDialMemo || map == null || screen == null || screen != map.ReceptionTerminal) return;
        SetPieceDial();
    }

    // The call: rings the far phone now while it stands at the glass or walks the gallery's line, as it reaches the line if it is
    // still in the arch; else the line says what it is (Ringing. while the phone rings, No answer.) and nothing new rings. Runs from
    // inside the terminal's key handling before the page is laid out, so {LINE_214} reads the result.
    void SetPieceDial()
    {
        // S3: during the charge and its hold at the glass the call rings the phone too; it turns to it after the hold.
        var charging = setPieceStage == SetPieceStage.Charge || setPieceStage == SetPieceStage.AtGlass;
        var take = setPieceStage == SetPieceStage.Stand || charging || setPieceStage == SetPieceStage.Walk && setPieceLeg >= 2;
        if (take || setPieceStage == SetPieceStage.Walk)
        {
            setPieceDialled = true;
            setPieceRingPerceived = true;
            setPieceLine = "Ringing.";
            if (setPieceStage == SetPieceStage.Stand) SetPieceStandEnds(true);
            else if (charging) { if (!setPieceRang) SetPieceRingPhone("the player's call from the reception terminal, during the charge"); }
            else if (take) SetPieceRing("the player's call from the reception terminal");
            else
            {
                setPieceDialPending = true;
                Log("SETPIECE · the player's call from the reception terminal: it rings as the Relay reaches the gallery's line");
            }
        }
        else
        {
            setPieceLine = setPiecePhone != null && setPiecePhone.Ringing ? "Ringing." : "No answer.";
            Log("SETPIECE · the hall desk called from the reception terminal in " + setPieceStage + ": " + setPieceLine);
        }
        Event("setpiece", "call: " + setPieceLine);
    }

    // TR15: the ring perceived, once: heard (FrontRoomsAnomalies.RingHeard, the sound line's, with the player in the reception during
    // a burst) or the far phone seen ringing (in the camera's frustum within SetPieceRingSeenMetres, the line clear but for the seal;
    // 游戏视觉's held red glow makes it readable at that range).
    void NoteSetPieceRing()
    {
        if (setPieceRingPerceived || setPiecePhone == null || !setPiecePhone.Ringing || cam == null || playerRoot == null) return;
        if (FrontRoomsAnomalies.RingHeard && setPiecePhone.Bursting && map.InStation(map.CellOf(playerRoot.position)))
        {
            setPieceRingPerceived = true;
            Log("SETPIECE · the ring heard in the reception");
            return;
        }
        var at = setPiecePhone.transform.position + Vector3.up * .12f;
        var eye = cam.transform.position;
        if ((at - eye).sqrMagnitude > SetPieceRingSeenMetres * SetPieceRingSeenMetres) return;
        if (!FrontRoomsDeskStill.InView(cam, new Bounds(at, new Vector3(.3f, .2f, .3f))) || !FrontRoomsSightLine.Clear(eye, at)) return;
        setPieceRingPerceived = true;
        Log("SETPIECE · the far phone seen ringing (" + (at - eye).magnitude.ToString("0.0", CultureInfo.InvariantCulture) + " m)");
    }

    /// <summary>
    /// TR14: the W1 stage the warning lamps take while the hunter is not Released (FrontRooms3DGame.cs, beside the hunter's own): 1
    /// with the player in the reception from when the set piece's Relay comes within SetPieceWarnMetres of the player (OP8, 12-19:
    /// the real warning's 30 m, in the walk-in; its stand before) until it reaches the phone (SetPieceWarns: Walk..ToPhone, S3's
    /// charge too), so the reception's own lamps sag with it near and come home as it answers and leaves (W1's bursts; Reduce
    /// Flashing's slow sags); else 0, as before. 12-19 (教程设计): held through the turn and the walk to the phone, as in play the
    /// room stays dim while the Relay is near; letting go at the turn would teach that the lights come back when it turns away.
    /// </summary>
    int SetPieceWarnStage =>
        floor == 1 && SetPieceWarns(setPieceStage, setPieceNear,
            map != null && playerRoot != null && map.InStation(map.CellOf(playerRoot.position))) ? 1 : 0;

    /// <summary>TR14: where the warning lamps take the Relay to be while the set piece plays (its rig's feet); else <paramref name="otherwise"/>.</summary>
    Vector3 SetPieceWarnFrom(Vector3 otherwise) => SetPiecePlaying ? setPieceFeet : otherwise;

    // Step toward <paramref name="target"/> at <paramref name="speed"/>, turning toward it; true once there.
    bool WalkSetPiece(Vector3 target, float speed, float dt)
    {
        var to = SetPieceFlat(target - setPieceFeet);
        var d = to.magnitude;
        if (d <= .02f)
        {
            setPieceFeet = new Vector3(target.x, setPieceFeet.y, target.z);
            return true;
        }
        var step = Mathf.Min(d, speed * dt);
        setPieceFeet += to / d * step;
        setPieceMoving = step > 0f;
        FaceSetPiece(target, dt);
        return d - step <= .02f;
    }

    void FaceSetPiece(Vector3 point, float dt)
    {
        var want = SetPieceFlat(point - setPieceFeet);
        if (want.sqrMagnitude < 1e-4f) return;
        var from = Quaternion.LookRotation(setPieceFacing.sqrMagnitude > 1e-4f ? setPieceFacing : want, Vector3.up);
        var to = Quaternion.LookRotation(want, Vector3.up);
        setPieceFacing = Quaternion.RotateTowards(from, to, SetPieceTurnDegPerSecond * dt) * Vector3.forward;
    }

    // Walk: each circuit it has left on its way to the glass sheds behind it, once.
    void ShedBehindSetPiece()
    {
        if (territoryLamps == null || !territoryLamps.Enabled) return;
        var cell = map.CellOf(setPieceFeet);
        if (!setPieceLayout.InGallery(cell)) return;
        var here = territoryLamps.Circuits.CircuitOf(cell);
        if (setPiecePrevCircuit.Valid && here.Valid && !here.Equals(setPiecePrevCircuit))
            ShedSetPieceCircuit(setPiecePrevCircuit, "behind it");
        if (here.Valid) setPiecePrevCircuit = here;
    }

    // One circuit, once: never one that would darken the gallery's first SetPieceLitCells cells (the lit cells between the glass
    // and the dark, so the hole reads; 50_lamp_territory.md 4.1's rule 4 for the show stop), never twice.
    void ShedSetPieceCircuit(FrontRoomsLampCircuits.Key key, string where)
    {
        if (!key.Valid || setPieceShed.Contains(key)) return;
        setPieceShed.Add(key);
        var why = "";
        territoryLamps.ShedCellsOf(key, setPieceScratch);
        for (var i = 0; i < SetPieceLitCells && why.Length == 0; i++)
            if (setPieceScratch.Contains(setPieceLayout.Gallery(i))) why = " (it holds G" + i + ", which stays lit)";
        var shed = why.Length == 0 && territoryLamps.ShedNow(key);
        if (shed) setPieceSheds++;
        else if (why.Length == 0) why = " (not sheddable now)";
        Log("SETPIECE · circuit " + key + " " + where + (shed ? " sheds, " + setPieceScratch.Count + " cells" : " does not shed" + why));
        Event("setpiece", (shed ? "shed " : "no shed ") + where);
    }

    // ---------- The rig ----------

    void DriveSetPieceRig(float dt)
    {
        if (hunter == null) return;
        if (!setPieceOwnsRig)
        {
            setPieceOwnsRig = true;
            hunter.gameObject.SetActive(true);
            hunter.rotation = Quaternion.LookRotation(setPieceFacing.sqrMagnitude > 1e-4f ? setPieceFacing : Vector3.forward, Vector3.up);
        }
        hunter.position = setPieceFeet;
        if (setPieceFacing.sqrMagnitude > 1e-4f) hunter.rotation = Quaternion.LookRotation(setPieceFacing, Vector3.up);
        if (hunterRig == null) return;
        var staring = setPieceStage == SetPieceStage.Stand || setPieceStage == SetPieceStage.AtGlass;
        var listening = staring || setPieceStage == SetPieceStage.Ring || setPieceStage == SetPieceStage.Answer;
        var listenAt = staring ? SetPiecePaneCentre()
            : setPieceStage == SetPieceStage.Ring || setPieceStage == SetPieceStage.Answer ? SetPieceLine(SetPieceFarWall) + Vector3.up * .8f : (Vector3?)null;
        hunterRig.SetListenTarget(listening ? listenAt : null);
        hunterRig.CeilingHeight = MapGrid.CeilingHeight(map.ZoneOf(map.CellOf(setPieceFeet)).height);
        hunterRig.DoorSqueeze = 0f;
        // TR14: its steps heard through the glass while the player is in the reception (the sound line's FrontRoomsRelaySound).
        SetPieceStepsBehindGlass(playerRoot != null && map.InStation(map.CellOf(playerRoot.position)));
        // S3: the charge is its run (the run cycle at the tier's pace, ChasePace, so the feet keep up).
        var charging = setPieceStage == SetPieceStage.Charge;
        hunterRig.TickAnimation(dt, setPieceMoving ? (charging ? FrontRoomsRelayRig.MotionState.Run : FrontRoomsRelayRig.MotionState.Walk)
            : staring ? FrontRoomsRelayRig.MotionState.Search : FrontRoomsRelayRig.MotionState.IdleListen,
            setPieceMoving, charging ? ChasePace : 1f);
    }

    void ReleaseSetPieceRig()
    {
        setPieceOwnsRig = false;
        SetPieceStepsBehindGlass(false);
        if (hunterRig != null) hunterRig.SetListenTarget(null);
        if (hunter != null && (relay == null || !relay.Released)) hunter.gameObject.SetActive(false);
    }

    void SetPieceStepsBehindGlass(bool on)
    {
        if (hunterRig == null) return;
        if (setPieceSound == null) setPieceSound = hunterRig.GetComponent<FrontRooms.Audio.FrontRoomsRelaySound>();
        if (setPieceSound != null) setPieceSound.ScriptedBehindGlass = on;
    }

    // ---------- The far desk and its phone, while the far cell's chunk is built ----------

    void SetPieceDropProps()
    {
        if (setPiecePhone != null) setPiecePhone.Ring(false);
        setPiecePhone = null;
        if (setPieceProps != null) Destroy(setPieceProps);
        setPieceProps = null;
    }

    void UpdateSetPieceProps()
    {
        if (!map.IsChunkBuiltAt(setPieceLayout.GalleryArchIn))
        {
            SetPieceDropProps();
            return;
        }
        if (setPieceProps != null) return;
        setPieceProps = new GameObject("Set piece far desk");
        setPieceProps.transform.SetParent(map.transform, false);
        var l = setPieceLayout;
        var cs = MapGrid.CellSize;
        // The desk's back to the far wall (its user side, +Z, toward the glass), across the gallery's line.
        var wallX = (l.gallerySide < 0 ? l.station.x * cs : (l.station.x + l.station.w) * cs) + l.gallerySide * SetPieceFarWall;
        var deskX = wallX - l.gallerySide * (ModuleUnits.WallHalf + SetPieceDeskGap + SetPieceDeskDepth * .5f);
        var z = (l.station.y + l.galleryRow + .5f) * cs;
        var yaw = l.gallerySide < 0 ? 90f : 270f;
        setPieceProps.transform.localPosition = new Vector3(deskX, 0f, z);
        setPieceProps.transform.localRotation = Quaternion.Euler(0f, yaw, 0f);
        FrontRoomsKitLibrary.Spawn("Kit_OfficeDesk", setPieceProps.transform, Vector3.zero, 0f, null, true, "set piece desk", false);
        FrontRoomsKitLibrary.Spawn("Kit_TaskChair_Charcoal", setPieceProps.transform, new Vector3(-.25f, 0f, .7f), 200f, null, true, "set piece chair", false);
        var phone = FrontRoomsKitLibrary.Spawn("Kit_DeskPhone_Corded", setPieceProps.transform, new Vector3(.58f, .74f, .02f), 15f, null, false, "set piece desk phone", false);
        // 游戏视觉's ringing desk phone (the handset's rattle, the line key's LED; FrontRoomsDeskPhoneRing.AnyRingBurst for the sound line).
        // TR14: toward the desk's outer edge (x 0.58), so it shows past the Relay standing on the gallery's line.
        setPiecePhone = phone != null ? FrontRoomsDeskPhoneRing.Attach(phone) : null;
        if (setPieceRang && setPieceStage >= SetPieceStage.Charge && setPieceStage <= SetPieceStage.ToPhone)
            setPiecePhone?.Ring(true);
    }

    // ---------- The sealed pane ----------

    void OnSetPieceWindowBuilt(FrontRoomsMapWorld.Window window, FrontRoomsMapWorld.GlassBreakRecord record) => SealSetPieceWindow(window);

    void SealSetPieceWindowIfBuilt()
    {
        if (map == null || !setPieceLayout.HasGallery) return;
        var w = map.NearestIntactWindowForTools(SetPiecePaneCentre());
        if (w != null) SealSetPieceWindow(w);
    }

    // The set piece's pane: no aim, no break, no pry; a solid block in the opening, so the reception's doors stay its only way out.
    void SealSetPieceWindow(FrontRoomsMapWorld.Window window)
    {
        if (window == null || !setPieceLayout.HasGallery) return;
        if (window.edge != MapGrid.EdgeId(setPieceLayout.GalleryWindowIn, setPieceLayout.Gallery(0))) return;
        if (window.pane != null)
            foreach (var c in window.pane.GetComponentsInChildren<Collider>(true)) c.enabled = false;
        if (window.latch != null) window.latch.enabled = false;
        if (window.root == null || window.root.Find("Set piece seal") != null) return;
        var seal = new GameObject("Set piece seal");
        seal.transform.SetParent(window.root, false);
        var box = seal.AddComponent<BoxCollider>();
        box.center = new Vector3(0f, SetPieceGlassCentreY, 0f);
        box.size = new Vector3(SetPieceGlassWidth + .1f, SetPieceGlassHeight + .1f, .08f);
        // TR14: solid for the body, see-through for the eye (FrontRoomsSightLine): a lamp going out behind it is seen.
        FrontRoomsSightLine.SetSeeThrough(box, true);
        setPieceSeals.Add(seal);
    }
}
