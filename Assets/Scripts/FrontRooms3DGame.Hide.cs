using System;
using System.Collections.Generic;
using System.Globalization;
using FrontRooms.Audio;
using FrontRooms.Map;
using UnityEngine;

/// <summary>
/// Hiding, the player's side (交互设计 · 躲藏, 2026-12-17; Red: "用办公室现成的地方，比如桌底和储物间。玩家进去时如果被它听到，它就会来搜。"):
/// - The spots: read from each built chunk once the map has settled (FrontRoomsHideSpots.Read: the knee space under every Kit_OfficeDesk,
///   the back corner of every storage room), kept per chunk (a rebuilt or dropped chunk's spots go with it) and handed to the Relay
///   (FrontRoomsMapHunter.SetHideSpots). Never a Run! room or its armed area, a stairwell, the start area or the station
///   (FrontRoomsHideSpots.Allowed, asked again when HIDE is offered; a lesson closet may stand in the station).
/// - The verb is USE (E, the pad's A, the touch USE disc) in the crosshair grammar: "E · HIDE" at a spot within HideReach, in front of
///   it; "E · LEAVE" inside one. The touch disc says HIDE and LEAVE (UseKind Hide, Leave). No new key, nothing about the Relay in it.
/// - Going in: the body walks to the opening and crawls in (HideEnterSeconds), the eye going down (the rig's StanceDrop) and the look
///   turning out; coming out takes HideLeaveSeconds. Each makes a small noise at the spot as it begins (HideEnterLoudness,
///   HideLeaveLoudness), heard by the Relay's path hearing (FrontRoomsMapHunter.HideNoise). Inside, the body does not move (its
///   controller off), the eye is low and the look keeps to a narrow peek round the way out.
/// - Hidden in a built closet and coming out of it the camera's near clip is HideClosetNearClip (the doors' inner side is 0.11 m from the eye), put back on
///   the way out.
/// - Back out, the body stands at the spot's stand point raised by its controller's skin (HideStandFeet), where a body that walked
///   there rests: the end of the hide and the first step after it leave the eye where it was (12-19). Where the player's controller
///   does not fit there (a desk's chair the dress rolled onto it), the way out ends at the nearest point past or beside it that it
///   fits, in the same cell (HideExitFeet, chosen as the leave begins; HideWayOutFeet), so nothing shoves the body out.
/// - A closet's door (游戏视觉's FrontRoomsHideCloset) opens as the player goes in or out and shuts once they are in; the Relay's look
///   yanks it open, and an empty look leaves it ajar again. A chunk in the camera's view is read undressed (its desks as they stand,
///   no closet built) and read again, dressed, once it is out of sight: nothing is seen to move or appear, and the chunk the player
///   stands in has its spots (12-18). Lesson closets (FrontRoomsHideSpots.MarkLesson: floor 1's reception) are read at once.
/// - The phone may be raised inside (Red to decide): while it is up its light shows the player and the spot hides nothing
///   (FrontRoomsMapHunter.HidePhoneUp). USE, and so LEAVE, waits for it to come down, as everywhere.
/// - Logs: "HIDE · ..." lines and "hide" event rows. Sound (audio as events, briefs/sound.md): HideEntering, HideLeaving and the
///   Relay's HideCheckBegan / HideCheckEnded; their captions go through the sound layer (FrontRoomsFmod.Caption) until it takes them.
/// - Found (12-19, 游戏视觉's pull-out): from the Relay's HideCheckEnded(spot, true) to its catch (HidePullOutSeconds later) it pulls
///   the player out: no LEAVE, a find as they come out holds them at the way out's end, and a closet's door stays open.
/// - Codex (TR15): FrontRoomsCodex.Learn(HideWhenItComes) only from a hide with the Relay on the map (hidden while it is there, or
///   still hidden when it steps on) or during floor 1's set piece (12-18), tried once a run; HideFirstTime once a run, when the
///   player is first hidden.
/// </summary>
public sealed partial class FrontRooms3DGame
{
    /// <summary>Going in and coming out of a hide spot, seconds (the walk to the opening comes first, at the walk's pace).</summary>
    public const float HideEnterSeconds = .6f, HideLeaveSeconds = .5f;
    /// <summary>Their noises: metres of path at the v2 loudness (times the tier's hearing), as a door eased open (6 m). Red may tune.</summary>
    public const float HideEnterLoudness = 6f, HideLeaveLoudness = 6f;
    /// <summary>HIDE is offered within this many flat metres of a spot's stand point, in front of its opening.</summary>
    public const float HideReach = 1.4f;
    /// <summary>
    /// The camera's near clip while hidden in a built closet (12-19, the see-through louvre's review; the wardrobe since): the doors'
    /// inner side stands 0.11 m from the eye, and at the game's 0.06 m a sideways peek on a screen wider than 16:9 (21:9, 32:9, a phone
    /// in landscape) or on a squarer iPad cuts it at the screen's edge. At 0.03 m the near plane's corners reach 0.092 m from the eye
    /// (32:9), at any look. Lowered while hidden and to the way out's end, then put back, as FrontRoomsInspect does at a door's glass.
    /// </summary>
    public const float HideClosetNearClip = .03f;
    /// <summary>The crosshair's words (the grammar's "E · VERB"; DisplayPrompt names the bound key). The touch disc says HIDE and LEAVE.</summary>
    public const string HidePrompt = "E  ·  HIDE", LeaveHidePrompt = "E  ·  LEAVE";
    /// <summary>Captions (stand-ins until the sound layer posts them with its sounds): going in or out, and the Relay's look.</summary>
    public const string HideDeskCaption = "[DESK CREAKS]", HideClosetCaption = "[BOXES SHIFT]", HideCheckDeskCaption = "[IT CROUCHES]", HideCheckClosetCaption = "[BOXES SCRAPE]";
    // The peek, degrees: either side of the way out, up and down (a desk's apron is low).
    const float DeskPeekYaw = 40f, DeskPeekUp = 8f, DeskPeekDown = 30f, ClosetPeekYaw = 35f, ClosetPeekUp = 20f, ClosetPeekDown = 30f;
    // The look while crawling in settles this far down; the floor's chunks are read this often; the Relay's look is captioned this near.
    const float HideSettlePitch = 6f, HideScanSeconds = .5f, HideCaptionMetres = 20f;
    // A chunk this near the camera and in its view waits to be read (dressing it would be seen).
    const float HideReadViewMetres = 40f;
    // A closet's door: open going in or out and at the Relay's look, shut inside, ajar at rest (seconds each).
    const float HideDoorOpenSeconds = .3f, HideDoorShutSeconds = .3f, HideDoorYankSeconds = .2f, HideDoorRestSeconds = .8f;
    // Coming out it opens faster than going in: the eye leaves with it, and at 0.3 s it ran into the door (0.06 m from it, 0.03 m at
    // the lesson closet). At 0.2 s it never comes nearer than it stood hidden, 0.106 m.
    const float HideDoorOutSeconds = .2f;
    static readonly Plane[] hideViewPlanes = new Plane[6];

    /// <summary>Sound (audio as events only): the player began to go into a hide spot (its Opening and Kind).</summary>
    public static event Action<FrontRoomsHideSpot> HideEntering;
    /// <summary>Sound: the player began to come out of a hide spot.</summary>
    public static event Action<FrontRoomsHideSpot> HideLeaving;
    /// <summary>
    /// Where the way out that HideLeaving announces ends: the body's feet at the end (raised by its skin; the eye is PlayerEye over
    /// them), set just before HideLeaving fires (HideExitFeet: the spot's stand point, or the nearest point past or beside it where the
    /// player's controller does not fit there) and kept until the next leave: read it from HideLeaving to the end of that hide. For the
    /// hide camera's way out.
    /// </summary>
    public static Vector3 HideWayOutFeet { get; private set; }
    /// <summary>The first time this run the player is hidden (the phone's codex learns hiding: FrontRoomsCodex.Learn once it lands).</summary>
    public static event Action<FrontRoomsHideSpot> HideFirstTime;

    sealed class HideChunk
    {
        public GameObject root;
        // False: read in the camera's view, undressed; read again, dressed, once out of sight.
        public bool dressed;
        public readonly List<FrontRoomsHideSpot> spots = new List<FrontRoomsHideSpot>();
    }

    readonly Dictionary<GridCoord, HideChunk> hideChunks = new Dictionary<GridCoord, HideChunk>();
    readonly List<FrontRoomsHideSpot> hideSpots = new List<FrontRoomsHideSpot>();
    // Office closets planned where the desks leave an Office zone thin: offered to nobody until 游戏视觉's closet is built there.
    readonly List<FrontRoomsHideSpot> hidePlanned = new List<FrontRoomsHideSpot>();
    readonly List<GridCoord> hideBuilt = new List<GridCoord>();
    readonly List<GridCoord> hideGone = new List<GridCoord>();
    // Lesson closets (FrontRoomsHideSpots.MarkLesson), outside the chunks, kept in step every scan.
    readonly List<FrontRoomsHideSpot> hideLessonSpots = new List<FrontRoomsHideSpot>();
    FrontRoomsMapWorld hideMap;
    int hideFloor = -1, hideNextId;
    Vector3 hideRootAt;
    float hideScanClock;
    FrontRoomsMapHunter hideRelay;
    // The player with a spot: the spot, the phase, seconds into it, the walk's share of going in, where the body began, the look.
    FrontRoomsHideSpot hideSpot;
    FrontRoomsHidePhase hidePhase;
    float hideTime, hideWalkSeconds, hideYawFrom, hidePitchFrom, hideYawOut, hideDropFrom;
    Vector3 hideFrom;
    // What the crosshair offers this frame (HIDE on it, LEAVE inside it), this run's hides, and whether the codex has heard.
    FrontRoomsHideSpot hideAimed;
    int hidesThisRun;
    bool hideFirstDone;
    bool hideRuleDone;   // TR15: HIDE WHEN IT COMES tried this run (a hide with the Relay on the map)
    // The camera's near clip the hide lowered from in a closet (0: not lowered).
    float hideNearFrom;
    // Where the way out ends (HideExitFeet, chosen as the leave begins); not chosen: the stand point's HideStandFeet.
    Vector3 hideExitFeet;
    bool hideExitChosen;

    /// <summary>The player is in a hide spot (going in, in, or coming out).</summary>
    public bool Hiding => hidePhase != FrontRoomsHidePhase.None;
    /// <summary>The floor's hide spots as read so far, the ones in use (tools and logs).</summary>
    public IReadOnlyList<FrontRoomsHideSpot> HideSpots => hideSpots;
    /// <summary>The floor's office closets planned so far, waiting for their dressing (FrontRoomsHideSpot.Planned).</summary>
    public IReadOnlyList<FrontRoomsHideSpot> HidePlannedClosets => hidePlanned;

    // ---------- Hooks ----------

    /// <summary>StartRunInPlace: a new run's body is in no spot, and the floor's spots are read again.</summary>
    void ResetHide()
    {
        hideSpot = null;
        hidePhase = FrontRoomsHidePhase.None;
        hideTime = 0f;
        hideAimed = null;
        hidesThisRun = 0;
        hideFirstDone = false;
        hideRuleDone = false;
        hideExitChosen = false;
        HideForgetFloor();
        UnbindHideRelay();
        HideNearClip();
    }

    /// <summary>The body is the hide's (its controller off): UpdateMapPlay neither climbs nor moves it, and nothing falls.</summary>
    bool HideOwnsBody => hidePhase != FrontRoomsHidePhase.None;

    /// <summary>
    /// UpdateMapPlay, after the shots' locks and before the look is applied: the floor's spots kept up, the Relay told where the player
    /// is, and in a spot the body placed, the eye lowered and the look held. True while in a spot: no move and no run this frame.
    /// </summary>
    bool HideHoldsBody(float dt, ref float lookYaw, ref float lookPitch)
    {
        HideKeepUp(dt);
        if (hidePhase == FrontRoomsHidePhase.None || hideSpot == null || playerRoot == null || playerBody == null) return false;
        hideTime += dt;
        // The hide's own moves are no steps: no footstep, no step noise.
        stepTime = 0f;
        var drop = Mathf.Max(0f, EyeHeight - hideSpot.EyeHeight);
        switch (hidePhase)
        {
            case FrontRoomsHidePhase.Entering:
            {
                // The walk to the opening, then the crawl in: the eye goes down and the look turns out as it crawls.
                var crawl = Mathf.Clamp01((hideTime - hideWalkSeconds) / HideEnterSeconds);
                var walk = hideWalkSeconds > 0f ? Mathf.Clamp01(hideTime / hideWalkSeconds) : 1f;
                var s = Mathf.SmoothStep(0f, 1f, crawl);
                var stand = HideStandFeetNow;
                PlaceHideBody(crawl <= 0f ? Vector3.Lerp(hideFrom, stand, Mathf.SmoothStep(0f, 1f, walk)) : Vector3.Lerp(stand, hideSpot.HidePoint, s));
                SetHideDrop(Mathf.Lerp(hideDropFrom, drop, s));
                var turn = Mathf.SmoothStep(0f, 1f, Mathf.Clamp01(hideTime / (hideWalkSeconds + HideEnterSeconds)));
                lookYaw = Mathf.LerpAngle(hideYawFrom, hideYawOut, turn);
                lookPitch = Mathf.Lerp(hidePitchFrom, HideSettlePitch, turn);
                if (crawl >= 1f) SetHidePhase(FrontRoomsHidePhase.Hidden);
                break;
            }
            case FrontRoomsHidePhase.Hidden:
                PlaceHideBody(hideSpot.HidePoint);
                SetHideDrop(drop);
                ClampHideLook(ref lookYaw, ref lookPitch);
                break;
            case FrontRoomsHidePhase.Leaving:
            {
                var t = Mathf.Clamp01(hideTime / HideLeaveSeconds);
                var s = Mathf.SmoothStep(0f, 1f, t);
                PlaceHideBody(Vector3.Lerp(hideSpot.HidePoint, HideOutFeetNow, s));
                SetHideDrop(Mathf.Lerp(drop, 0f, s));
                // Found as they came out: held at the way out's end until the catch.
                if (t >= 1f && !HidePulledOut) EndHide();
                break;
            }
        }
        return true;
    }

    /// <summary>
    /// UpdateAim, before the reception desk's and the phone's targets: inside a spot only LEAVE is aimed (nothing while going in or out);
    /// outside, a spot in front of the player within HideReach takes the aim when nothing else has it. The kind is TakeKey, the Use look
    /// with words, as the phone's targets (the touch disc's word comes from HideTouchKind).
    /// </summary>
    void HideAim(Ray ray)
    {
        hideAimed = null;
#if !FRONTROOMS_RELAY_V2
        // Hiding is the v2 Relay's (FrontRoomsMapHunter.Hide.cs): without it no spot is offered.
        return;
#else
        if (map == null || playerRoot == null) return;
        if (hidePhase != FrontRoomsHidePhase.None)
        {
            aimed = null;
            inspectAimed = null;
            aimedHold = false;
            prompt = null;
            aimKind = FrontRoomsMapWorld.AimKind.None;
            if (!HideLeaveOffered(hidePhase, FrontRoomsPhoneLink.Raised, HidePulledOut)) return;
            hideAimed = hideSpot;
            prompt = LeaveHidePrompt;
            aimKind = FrontRoomsMapWorld.AimKind.TakeKey;
            aimKeyZone = default;
            aimKeyHeld = false;
            return;
        }
        if (FrontRoomsPhoneLink.Raised || prompt != null || inspectAimed != null || aimed != null || !HideAllowedNow()) return;
        var spot = HideSpotOnRay(ray);
        if (spot == null) return;
        hideAimed = spot;
        prompt = HidePrompt;
        aimKind = FrontRoomsMapWorld.AimKind.TakeKey;
        aimKeyZone = default;
        aimKeyHeld = false;
#endif
    }

    /// <summary>UpdateAim, once E's press is known: true when HIDE or LEAVE has the aim (nothing behind it takes E); a press goes in or comes out.</summary>
    bool HidePress(bool pressed)
    {
        if (hideAimed == null) return false;
        if (pressed)
        {
            if (hidePhase == FrontRoomsHidePhase.None) BeginHide(hideAimed);
            else if (hidePhase == FrontRoomsHidePhase.Hidden) BeginLeaveHide();
        }
        return true;
    }

    /// <summary>UpdateMobileTouchPrompt: the USE disc's word while HIDE or LEAVE has the aim (keyed on the hide, never on the prompt's words).</summary>
    FrontRoomsTouchControls.UseKind HideTouchKind(FrontRoomsTouchControls.UseKind kind)
    {
        if (hideAimed == null || phase != Phase.Playing) return kind;
        return hidePhase == FrontRoomsHidePhase.Hidden ? FrontRoomsTouchControls.UseKind.Leave : FrontRoomsTouchControls.UseKind.Hide;
    }

    // ---------- Going in and coming out ----------

    // Playing, on the map, not climbing, stepping clear, in a shot or changing floors.
    bool HideAllowedNow() => phase == Phase.Playing && map != null && playerBody != null && playerBody.enabled && climbTime < 0f && !pullClear.HasValue
        && (rig == null || !rig.InShot) && (glassShot == null || !glassShot.Active) && floorSwap == FloorSwap.None;

    // The nearest spot the ray meets in its aim box within reach, nothing solid in front of it but the closet's own door (ajar it stands
    // 0.04 m past the box's front, nudged 0.11 m), the player in front of its opening.
    FrontRoomsHideSpot HideSpotOnRay(Ray ray)
    {
        if (hideSpots.Count == 0) return null;
        var feet = playerRoot.position;
        var cast = AimCast(ray, out var hit);
        var solid = cast ? hit.distance + FrontRoomsInspect.SurfaceSlack : Reach;
        FrontRoomsHideSpot best = null;
        var bestDistance = float.MaxValue;
        for (var i = 0; i < hideSpots.Count; i++)
        {
            var s = hideSpots[i];
            var toStand = HideFlat(s.StandPoint - feet);
            if (toStand.sqrMagnitude > HideReach * HideReach) continue;
            if (Vector3.Dot(HideFlat(feet - s.HidePoint), s.Out) <= .2f) continue;
            var own = cast && s.Closet != null && hit.collider.transform.IsChildOf(s.Closet.transform);
            if (!s.AimBox.IntersectRay(ray, out var distance) || distance > Reach || distance > solid && !own || distance >= bestDistance) continue;
            if (!FrontRoomsHideSpots.Allowed(map, s, out _)) continue;
            // Floor 1's lesson closet (12-19, 教程设计 S3 with 关卡设计): offered while the set piece's Relay stands at the glass, and
            // since TW7 from the reception's warning in its walk-in (the first flicker), not only from Stand (LessonOffered).
            if (s.Lesson && !LessonOffered(setPieceStage, setPieceNear)) continue;
            best = s;
            bestDistance = distance;
        }
        return best;
    }

    void BeginHide(FrontRoomsHideSpot spot)
    {
        if (spot == null || playerRoot == null || playerBody == null) return;
        hideSpot = spot;
        hideFrom = playerRoot.position;
        hideWalkSeconds = Mathf.Min(.6f, HideFlat(spot.StandPoint - hideFrom).magnitude / Walk);
        hideYawFrom = yaw;
        hidePitchFrom = pitch;
        hideYawOut = Mathf.Atan2(spot.Out.x, spot.Out.z) * Mathf.Rad2Deg;
        hideDropFrom = rig != null ? rig.StanceDrop : 0f;
        playerBody.enabled = false;
        SetHidePhase(FrontRoomsHidePhase.Entering);
        HideDoor(spot, 1f, HideDoorOpenSeconds);
        hidesThisRun++;
        var heard = HideNoiseAt(spot, HideEnterLoudness);
        HideEntering?.Invoke(spot);
        FrontRoomsFmod.Caption(spot.Kind == FrontRoomsHideKind.Desk ? HideDeskCaption : HideClosetCaption, spot.Opening);
        Event("hide", "in " + spot.Kind + " " + spot.Id + (heard ? ", heard" : ""));
        Log("HIDE · going into " + spot + " at " + elapsed.ToString("0.0", CultureInfo.InvariantCulture) + " s (" + FloorLabel(floor) + ", hide " + hidesThisRun
            + " this run): " + HideRelayReport(heard));
    }

    void BeginLeaveHide()
    {
        if (hideSpot == null || HidePulledOut) return;
        SetHidePhase(FrontRoomsHidePhase.Leaving);
        hideExitFeet = HideExitFeet(hideSpot, playerBody != null ? playerBody.skinWidth : 0f, playerBody, map);
        hideExitChosen = true;
        HideWayOutFeet = hideExitFeet;
        HideDoor(hideSpot, 1f, HideDoorOutSeconds);
        var heard = HideNoiseAt(hideSpot, HideLeaveLoudness);
        HideLeaving?.Invoke(hideSpot);
        FrontRoomsFmod.Caption(hideSpot.Kind == FrontRoomsHideKind.Desk ? HideDeskCaption : HideClosetCaption, hideSpot.Opening);
        Event("hide", "out " + hideSpot.Kind + " " + hideSpot.Id + (heard ? ", heard" : ""));
        Log("HIDE · coming out of " + hideSpot + " at " + elapsed.ToString("0.0", CultureInfo.InvariantCulture) + " s: " + HideRelayReport(heard));
    }

    // Out, standing at the way out's end (HideOutFeetNow: the stand point raised by the skin, or where the body fits past or beside
    // it): the body's controller back on, the eye up.
    void EndHide()
    {
        if (playerRoot != null && hideSpot != null) playerRoot.position = HideOutFeetNow;
        hideExitChosen = false;
        HideDoor(hideSpot, FrontRoomsHideCloset.DefaultOpen, HideDoorRestSeconds);
        if (playerBody != null) playerBody.enabled = true;
        Physics.SyncTransforms();
        SetHideDrop(0f);
        hideSpot = null;
        SetHidePhase(FrontRoomsHidePhase.None);
    }

    void SetHidePhase(FrontRoomsHidePhase next)
    {
        hidePhase = next;
        hideTime = 0f;
        if (next == FrontRoomsHidePhase.None) hideSpot = null;
#if FRONTROOMS_RELAY_V2
        relay?.SetHiding(hideSpot, hidePhase);
#endif
        if (next != FrontRoomsHidePhase.Hidden || hideSpot == null) return;
        // In while it pulls them out (found going in): the door stays open.
        if (!HidePulledOut) HideDoor(hideSpot, 0f, HideDoorShutSeconds);
        Log("HIDE · hidden in " + hideSpot + " at " + elapsed.ToString("0.0", CultureInfo.InvariantCulture) + " s" + HideCheckText());
        HideLearnRule();
        if (hideFirstDone) return;
        hideFirstDone = true;
        Event("hide", "first hide this run");
        HideFirstTime?.Invoke(hideSpot);
    }

    /// <summary>
    /// Floor 1's lesson window (12-19, 教程设计 S3 with 关卡设计): the set piece's Relay stands at the gallery glass, SetPieceStage
    /// Stand..Leave. The lesson closet (FrontRoomsHideSpots.MarkLesson) offers E · HIDE then, and from the warning in the walk-in (LessonOffered).
    /// A pure function of the stage, for tests.
    /// </summary>
    public static bool LessonWindowOpen(SetPieceStage stage) => stage >= SetPieceStage.Stand && stage <= SetPieceStage.Leave;

    /// <summary>
    /// TW7 (教程设计 12-19, research/tutorial/10_proposal.md §3d H1, 20_requests.md TW7; Red 「全部按推荐」 19:1x in 教程设计's chat):
    /// the lesson closet offers E · HIDE from the reception's warning in the walk-in, its first flicker (OP8's latch: the set piece's
    /// Relay came within SetPieceWarnMetres while it walks in, setPieceNear), not only from Stand: since OP8 the warning starts 4-8 s
    /// before Stand. Then Stand..Leave as LessonWindowOpen. HIDE WHEN IT COMES is still learned only in LessonWindowOpen (HideTeaches,
    /// read every frame while hidden): a player who hides at the flicker learns it at Stand, still hidden, as the Relay stands at the
    /// glass. LessonWindowOpen keeps its meaning (FrontRoomsSetPieceTests pins it). A pure function, for tests.
    /// </summary>
    public static bool LessonOffered(SetPieceStage stage, bool warned) => LessonWindowOpen(stage) || warned && stage == SetPieceStage.Walk;

    /// <summary>TR15: a hide teaches HIDE WHEN IT COMES with the Relay on the map, or in floor 1's lesson window. Pure, for tests.</summary>
    public static bool HideTeaches(bool relayOnMap, SetPieceStage stage) => relayOnMap || LessonWindowOpen(stage);

    bool SetPieceOnStage => LessonWindowOpen(setPieceStage);

    /// <summary>LEAVE is offered in a spot (in, not going in or out), the phone down, unless the Relay is pulling the player out. Pure, for tests.</summary>
    public static bool HideLeaveOffered(FrontRoomsHidePhase phase, bool phoneRaised, bool pulledOut) => phase == FrontRoomsHidePhase.Hidden && !phoneRaised && !pulledOut;

    /// <summary>
    /// Where the Relay's hands reach in its pull-out (游戏视觉's arms: FrontRoomsRelayRig.PullTarget, set in UpdateRelayRig): in the
    /// spot or going in, 0.8 of the spot's eye height over its hidden feet; found as they came out (held at the way out's end), the
    /// player's chest, 0.25 m under the eye, so the hands reach the standing player (12-19, the louvre review; 游戏视觉's OK).
    /// </summary>
    Vector3 HidePullTarget
    {
        get
        {
            FrontRoomsHideSpot spot = null;
#if FRONTROOMS_RELAY_V2
            if (relay != null) spot = relay.HidePullSpot;
#endif
            if (spot == null) spot = hideSpot;
            if (hidePhase == FrontRoomsHidePhase.Leaving && cam != null) return cam.transform.position - Vector3.up * .25f;
            if (spot != null) return spot.HidePoint + Vector3.up * (spot.EyeHeight * .8f);
            return playerRoot != null ? playerRoot.position : Vector3.zero;
        }
    }

    // The Relay found the player and is pulling them out (its HidePullSpot): the catch comes at the end, nothing gets them out.
    bool HidePulledOut
    {
        get
        {
#if FRONTROOMS_RELAY_V2
            return relay != null && relay.HidePullSpot != null;
#else
            return false;
#endif
        }
    }

    // TR15 (总控's list, Red 12-17): HIDE WHEN IT COMES is learned only by a hide with the Relay on the map: hidden while it is there,
    // or still hidden when it steps on (Away and Arrive are backstage); or (12-18, floor 1's lesson, 教程设计 S3) hidden while the set
    // piece's Relay stands at the gallery glass (SetPieceStage Stand..Leave: it is not on the map then). Tried once a run:
    // FrontRoomsCodex.Learn stores it once, and the phone holds a new rule for the next landing or the caught card.
    void HideLearnRule()
    {
        if (hideRuleDone || hidePhase != FrontRoomsHidePhase.Hidden || hideSpot == null) return;
        var onStage = SetPieceOnStage;
        if (!HideTeaches(relay != null && relay.OnMap, setPieceStage)) return;
        hideRuleDone = true;
        if (FrontRoomsCodex.Learn(FrontRoomsRule.HideWhenItComes)) Log("HIDE · codex: HIDE WHEN IT COMES learned" + (onStage ? " (the set piece)" : ""));
    }

    /// <summary>
    /// Where a hide has the body at a spot's stand point (the walk in ends there, and the way out where the controller fits there:
    /// HideExitFeet): the stand point raised by the
    /// body's skin. A CharacterController that has walked rests its skin (skinWidth, 0.03 m for the player) over the floor. Put on the
    /// floor itself, a body sat on a knife edge: as float rounding fell, either it stayed 3 cm low until its first step lifted it in one
    /// frame (desks and storage corners in 游戏视觉's hide camera films, every spot in a clone), or the controller's overlap recovery
    /// lifted it 3 cm at once on the first move after EndHide (the filmed closet: PhysX pushes a capsule touching the floor out by its
    /// contact offset). Raised by the skin it rests where a walked body rests, and neither happens (12-19; in a clone: walked 30.0 mm
    /// over the floor, put back here 30.0 mm, after a step 30.0 mm). Public for the hide camera (the way out's end: HideWayOutFeet).
    /// </summary>
    public static Vector3 HideStandFeet(FrontRoomsHideSpot spot, float skinWidth) => spot.StandPoint + Vector3.up * skinWidth;

    Vector3 HideStandFeetNow => HideStandFeet(hideSpot, playerBody != null ? playerBody.skinWidth : 0f);

    // The way out's end: the one chosen as the leave began, else the stand point's.
    Vector3 HideOutFeetNow => hideExitChosen ? hideExitFeet : HideStandFeetNow;

    // Where the way out may end instead of the stand point: (along the way out, across it) in metres, nearest first. A closet takes
    // only those straight out: its door swings out beside the stand point as the leave begins.
    static readonly Vector2[] HideExitTries =
    {
        new Vector2(0f, 0f), new Vector2(.25f, 0f), new Vector2(0f, -.4f), new Vector2(0f, .4f), new Vector2(.25f, -.4f), new Vector2(.25f, .4f),
        new Vector2(.5f, 0f), new Vector2(.5f, -.4f), new Vector2(.5f, .4f), new Vector2(0f, -.7f), new Vector2(0f, .7f), new Vector2(.25f, -.7f),
        new Vector2(.25f, .7f), new Vector2(.5f, -.7f), new Vector2(.5f, .7f),
    };

    /// <summary>
    /// Where the way out of <paramref name="spot"/> ends: its stand point raised by the skin (HideStandFeet) when the player's
    /// controller fits there (FrontRoomsHideSpots.ControllerClear), else the nearest point past or beside it (HideExitTries; a
    /// closet's only straight out) in the stand point's cell that it fits. None fits: the stand point all the same. 12-19: a desk whose stand tries
    /// were all blocked (the dress rolls its chair onto them) kept its stand point inside the chair, and the end of the hide had the
    /// controller's overlap recovery shove the body 0.4-0.5 m out in one frame (2 desks of 24, 106 spots in all, over six map seeds;
    /// every other stand point was clean; their ways out now end 0.70 m beside). Public for the tests.
    /// </summary>
    public static Vector3 HideExitFeet(FrontRoomsHideSpot spot, float skinWidth, Collider ignore, FrontRoomsMapWorld world)
    {
        var across = Vector3.Cross(Vector3.up, spot.Out);
        foreach (var t in HideExitTries)
        {
            if (spot.Closet != null && t.y != 0f) continue;
            var p = spot.StandPoint + spot.Out * t.x + across * t.y;
            if (world != null && world.CellOf(p) != spot.StandCell) continue;
            if (FrontRoomsHideSpots.ControllerClear(p, skinWidth, ignore)) return p + Vector3.up * skinWidth;
        }
        return HideStandFeet(spot, skinWidth);
    }

    void PlaceHideBody(Vector3 feet)
    {
        if (playerBody.enabled) playerBody.enabled = false;
        playerRoot.position = feet;
    }

    void SetHideDrop(float drop)
    {
        if (rig != null && !Mathf.Approximately(rig.StanceDrop, drop)) rig.StanceDrop = drop;
    }

    // The peek: within the spot's yaw either side of the way out, and its up and down.
    void ClampHideLook(ref float lookYaw, ref float lookPitch)
    {
        var desk = hideSpot.Kind == FrontRoomsHideKind.Desk;
        var side = desk ? DeskPeekYaw : ClosetPeekYaw;
        var off = Mathf.Clamp(Mathf.DeltaAngle(hideYawOut, lookYaw), -side, side);
        lookYaw = hideYawOut + off;
        lookPitch = Mathf.Clamp(lookPitch, -(desk ? DeskPeekUp : ClosetPeekUp), desk ? DeskPeekDown : ClosetPeekDown);
    }

    static Vector3 HideFlat(Vector3 v) => new Vector3(v.x, 0f, v.z);

    // A closet's door, if the spot is one and its closet still stands.
    static void HideDoor(FrontRoomsHideSpot spot, float open01, float seconds)
    {
        if (spot != null && spot.Closet != null) spot.Closet.SetOpen(open01, seconds);
    }

    // The chunk lies in the camera's view and near it: reading it now (desks dressed, closets built) would be seen.
    bool HideChunkInView(GridCoord chunk, ref bool planesReady)
    {
        if (cam == null || map == null) return false;
        var a = map.CellCenter(new GridCoord(chunk.x * MapGrid.ChunkCells, chunk.y * MapGrid.ChunkCells));
        var b = map.CellCenter(new GridCoord(chunk.x * MapGrid.ChunkCells + MapGrid.ChunkCells - 1, chunk.y * MapGrid.ChunkCells + MapGrid.ChunkCells - 1));
        var box = new Bounds((a + b) * .5f + Vector3.up * 2f, new Vector3(Mathf.Abs(b.x - a.x) + MapGrid.CellSize, 4f, Mathf.Abs(b.z - a.z) + MapGrid.CellSize));
        if (box.SqrDistance(cam.transform.position) > HideReadViewMetres * HideReadViewMetres) return false;
        if (!planesReady)
        {
            GeometryUtility.CalculateFrustumPlanes(cam, hideViewPlanes);
            planesReady = true;
        }
        return GeometryUtility.TestPlanesAABB(hideViewPlanes, box);
    }

    // ---------- The Relay ----------

    // Each frame: the floor's spots kept up, the Relay bound and told where the player is (and whether the phone is up).
    void HideKeepUp(float dt)
    {
        if (relay != hideRelay) BindHideRelay();
        hideScanClock -= dt;
        if (hideScanClock <= 0f)
        {
            hideScanClock = HideScanSeconds;
            HideScan();
        }
#if FRONTROOMS_RELAY_V2
        if (relay != null)
        {
            relay.HidePhoneUp = FrontRoomsPhoneLink.Raised;
            relay.SetHiding(hideSpot, hidePhase);
        }
#endif
        // TR15: hidden when the Relay steps onto the map: the rule is learned then.
        HideLearnRule();
        HideNearClip();
    }

    // Each frame and at a run's reset: the near clip lowered while hidden in a built closet and coming out of it, put back otherwise (never raised past what
    // it found, never lowered twice).
    void HideNearClip()
    {
        if (cam == null) return;
        var low = (hidePhase == FrontRoomsHidePhase.Hidden || hidePhase == FrontRoomsHidePhase.Leaving) && hideSpot != null && hideSpot.Closet != null;
        if (low && hideNearFrom <= 0f && cam.nearClipPlane > HideClosetNearClip)
        {
            hideNearFrom = cam.nearClipPlane;
            cam.nearClipPlane = HideClosetNearClip;
        }
        else if (!low && hideNearFrom > 0f)
        {
            cam.nearClipPlane = hideNearFrom;
            hideNearFrom = 0f;
        }
    }

    void BindHideRelay()
    {
        UnbindHideRelay();
        hideRelay = relay;
        if (hideRelay == null) return;
#if FRONTROOMS_RELAY_V2
        hideRelay.HideCheckBegan += OnHideCheckBegan;
        hideRelay.HideCheckEnded += OnHideCheckEnded;
        hideRelay.SetHideSpots(hideSpots);
        hideRelay.SetHiding(hideSpot, hidePhase);
#endif
    }

    void UnbindHideRelay()
    {
#if FRONTROOMS_RELAY_V2
        if (hideRelay != null)
        {
            hideRelay.HideCheckBegan -= OnHideCheckBegan;
            hideRelay.HideCheckEnded -= OnHideCheckEnded;
        }
#endif
        hideRelay = null;
    }

    // A hide spot's noise to the Relay's path hearing: true when it was taken (it comes to check the spot).
    bool HideNoiseAt(FrontRoomsHideSpot spot, float loudness)
    {
#if FRONTROOMS_RELAY_V2
        return relay != null && relay.Released && relay.HideNoise(spot, loudness);
#else
        return false;
#endif
    }

    string HideRelayReport(bool heard)
    {
#if FRONTROOMS_RELAY_V2
        if (relay == null) return "no Relay";
        if (!relay.Released) return "the Relay is off the map (" + relay.State + ")";
        return (heard ? "HEARD: " : "unheard: ") + relay.LastHideReport + "; it is " + relay.State + ", " + RelayDistance().ToString("0.0", CultureInfo.InvariantCulture) + " m away";
#else
        return "no Relay v2";
#endif
    }

    string HideCheckText()
    {
#if FRONTROOMS_RELAY_V2
        if (relay == null || !relay.Released) return "";
        // Red 12-19: what it does about this entry (pulls them out, searches, walks on), in the Relay's words.
        var mine = relay.HideCheckSpot == hideSpot && hideSpot != null ? " (it means to check this spot: " + relay.HideCheckWhy + ")" : "";
        return mine + "; Relay: " + relay.LastHideReport;
#else
        return "";
#endif
    }

#if FRONTROOMS_RELAY_V2
    void OnHideCheckBegan(FrontRoomsHideSpot spot)
    {
        if (spot == null) return;
        var mine = spot == hideSpot;
        Event("hide check", spot.Kind + " " + spot.Id + " (" + relay.HideCheckWhy + ")" + (mine ? ", the player's" : ""));
        Log("HIDE · the Relay checks " + spot + " (" + relay.HideCheckWhy + ") at " + elapsed.ToString("0.0", CultureInfo.InvariantCulture) + " s"
            + (mine ? ", the player's spot" : hidePhase != FrontRoomsHidePhase.None ? ", the player is in " + hideSpot : ""));
        if (playerRoot != null && HideFlat(spot.Opening - playerRoot.position).magnitude <= HideCaptionMetres)
            FrontRoomsFmod.Caption(spot.Kind == FrontRoomsHideKind.Desk ? HideCheckDeskCaption : HideCheckClosetCaption, spot.Opening);
        HideDoor(spot, 1f, HideDoorYankSeconds);
    }

    void OnHideCheckEnded(FrontRoomsHideSpot spot, bool found)
    {
        if (spot == null) return;
        Event("hide check", spot.Kind + " " + spot.Id + (found ? ": FOUND the player" : ": empty"));
        if (!found) HideDoor(spot, FrontRoomsHideCloset.DefaultOpen, HideDoorRestSeconds);
        Log("HIDE · the Relay's check of " + spot + (found ? " FOUND the player: it pulls them out, the catch in "
            + FrontRoomsMapHunter.HidePullOutSeconds(spot).ToString("0.0", CultureInfo.InvariantCulture) + " s" : " was empty")
            + " at " + elapsed.ToString("0.0", CultureInfo.InvariantCulture) + " s");
    }
#endif

    // ---------- The floor's spots ----------

    void HideForgetFloor()
    {
        hideChunks.Clear();
        hideSpots.Clear();
        hidePlanned.Clear();
        hideLessonSpots.Clear();
        hideMap = null;
        hideFloor = -1;
        hideScanClock = 0f;
#if FRONTROOMS_RELAY_V2
        relay?.SetHideSpots(hideSpots);
#endif
    }

    // Every built chunk read once its rooms are furnished (the map settled): in the camera's view undressed, once out of sight dressed
    // (12-18); a dropped or rebuilt chunk's spots go; a new floor or a moved root starts again; lesson closets are kept in step every
    // scan. The Relay gets the list whenever it changes.
    void HideScan()
    {
        if (map == null) return;
        if (map != hideMap || floor != hideFloor || map.transform.position != hideRootAt)
        {
            HideForgetFloor();
            hideMap = map;
            hideFloor = floor;
            hideRootAt = map.transform.position;
        }
        // Lesson closets stand outside the chunks (floor 1's reception props are the map's) and need no dressing.
        var changed = FrontRoomsHideSpots.SyncLessonSpots(map, hideLessonSpots, ref hideNextId);
        if (!map.Settled)
        {
            if (changed) HidePublish();
            return;
        }
        hideBuilt.Clear();
        map.BuiltChunks(hideBuilt);
        hideGone.Clear();
        foreach (var pair in hideChunks)
            if (pair.Value.root == null || !hideBuilt.Contains(pair.Key) || map.ChunkRoot(pair.Key) != pair.Value.root) hideGone.Add(pair.Key);
        changed |= hideGone.Count > 0;
        for (var i = 0; i < hideGone.Count; i++) hideChunks.Remove(hideGone[i]);
        var synced = false;
        var planes = false;
        var read = 0;
        var readInView = 0;
        var dressedNow = 0;
        var added = 0;
        for (var i = 0; i < hideBuilt.Count; i++)
        {
            var coord = hideBuilt[i];
            hideChunks.TryGetValue(coord, out var known);
            if (known != null && known.dressed) continue;
            var root = map.ChunkRoot(coord);
            if (root == null) continue;
            // Dressing (chairs out, closets built) is never seen: a chunk in the camera's view is read undressed, its desks as they stand,
            // and read again, dressed, once it is out of sight. (12-18: before, a chunk in view was not read at all, so the chunk the
            // player stood in offered no spot.)
            var inView = HideChunkInView(coord, ref planes);
            if (known != null && inView) continue;
            if (!synced)
            {
                Physics.SyncTransforms();
                synced = true;
            }
            var entry = new HideChunk { root = root, dressed = !inView };
            added += FrontRoomsHideSpots.Read(map, coord, root, entry.spots, ref hideNextId, playerBody, entry.dressed);
            hideChunks[coord] = entry;
            if (known != null) dressedNow++;
            else
            {
                read++;
                if (inView) readInView++;
            }
            changed = true;
        }
        if (!changed) return;
        HidePublish();
        var desks = 0;
        var closets = 0;
        var lessons = 0;
        var undressed = 0;
        for (var i = 0; i < hideSpots.Count; i++)
        {
            var s = hideSpots[i];
            if (s.Kind == FrontRoomsHideKind.Desk) desks++;
            else if (s.Lesson) lessons++;
            else if (s.Closet != null) closets++;
        }
        foreach (var pair in hideChunks)
            if (!pair.Value.dressed) undressed++;
        Log("HIDE · " + FloorLabel(floor) + ": " + hideSpots.Count + " hide spots (" + desks + " desks, " + closets + " office closets, "
            + (hideSpots.Count - desks - closets - lessons) + " storage corners, " + lessons + " lesson) and " + hidePlanned.Count
            + " office closets planned (unbuilt) in " + hideChunks.Count + " chunks (" + undressed + " in view, undressed); " + read + " read now ("
            + readInView + " in view, +" + added + " spots), " + dressedNow + " dressed now, " + hideGone.Count + " gone");
    }

    // The floor's spots, its chunks' and its lesson closets', to the player's aim and the Relay.
    void HidePublish()
    {
        hideSpots.Clear();
        hidePlanned.Clear();
        foreach (var pair in hideChunks)
            foreach (var s in pair.Value.spots)
                (s.Planned ? hidePlanned : hideSpots).Add(s);
        hideSpots.AddRange(hideLessonSpots);
        // The player's own spot, its chunk read again: the same place keeps them.
        if (hideSpot != null && !hideSpots.Contains(hideSpot))
        {
            for (var i = 0; i < hideSpots.Count; i++)
                if ((hideSpots[i].HidePoint - hideSpot.HidePoint).sqrMagnitude < .0025f) { hideSpot = hideSpots[i]; break; }
        }
#if FRONTROOMS_RELAY_V2
        relay?.SetHideSpots(hideSpots);
#endif
    }
}
