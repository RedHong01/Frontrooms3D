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
/// - Going in: the body walks to the opening and crawls in (HideEnterSecondsFor: a desk takes longer), the eye going down (the rig's
///   StanceDrop) and the look turning out; coming out takes HideLeaveSecondsFor. Each makes a small noise at the spot as it begins (HideEnterLoudness,
///   HideLeaveLoudness), heard by the Relay's path hearing (FrontRoomsMapHunter.HideNoise). Inside, the body does not move (its
///   controller off), the eye is low and the look keeps to a narrow peek round the way out.
/// - The camera never goes through anything (12-19, the clip review; Red 「同时目前的被抓和躲藏的cutscene，我需要你确保任何情况下都不能
///   穿模」): the eye follows the spot's own path in and out (HideEyeAt: under a desk it drops in front of the desk first, then slides
///   under, never through the top, the apron or the brace; elsewhere the straight line), the body straight under it. A desk's walk in
///   ends where the body and that path are clear (HideEntryFeet: the stand point, or the nearest clear point beside or past it); a
///   desk with none stays a spot but is not offered (HideSpotOffered, logged once).
/// - In any spot, from the frame after the press to the end of the way out (a found pull-out and the catch included), the camera's
///   near clip is HideClosetNearClip (HideNearLowered; 12-19: at the game's 0.06 the near plane's corners reach past a closet's doors,
///   0.11 m from the hidden eye, and past a desk's parts on wide screens); put back once out, or at a run's reset.
/// - Back out, the body stands at the spot's stand point raised by its controller's skin (HideStandFeet), where a body that walked
///   there rests: the end of the hide and the first step after it leave the eye where it was (12-19). Where the player's controller
///   does not fit there (a desk's chair the dress rolled onto it), the way out ends at the nearest point past or beside it that it
///   fits, in the same cell (HideExitFeet, chosen as the leave begins; HideWayOutFeet), so nothing shoves the body out; a desk's
///   where the crawl's eye path is clear too (12-19).
/// - A closet's door (游戏视觉's FrontRoomsHideCloset) opens as the player goes in or out and shuts once they are in; on the way out it
///   opens quicker, so the eye never catches it up (HideDoorLeaveSeconds). The Relay's look yanks it open, it stays open while it looks
///   in or pulls them out, and an empty look leaves it ajar again. A chunk in the camera's view is read undressed (its desks as they stand,
///   no closet built) and read again, dressed, once it is out of sight: nothing is seen to move or appear, and the chunk the player
///   stands in has its spots (12-18). Lesson closets (FrontRoomsHideSpots.MarkLesson: floor 1's reception) are read at once.
///   F7 (D4 i), 12-19: such a desk offers HIDE only when its knee holds nothing drawn but its own and its walk in can end clear
///   (FrontRoomsHideSpot.KneeHeld, HideSpotOffered); a chair pushed in waits for the dressed read, out of sight.
/// - The phone may be raised inside: while it is up its light shows the player and the spot hides nothing
///   (FrontRoomsMapHunter.HidePhoneUp). USE, and so LEAVE, waits for it to come down, as everywhere. In the browser build it comes
///   down in a built closet, whose door would cut it (Red 12-19 21:04).
/// - Logs: "HIDE · ..." lines and "hide" event rows. Sound (audio as events, briefs/sound.md): HideEntering, HideLeaving and the
///   Relay's HideCheckBegan / HideCheckEnded; their captions go through the sound layer (FrontRoomsFmod.Caption) until it takes them.
/// - A chair in the way (Red 12-19 19:38: 「如果椅子正好挡在中间，就取决于椅子是否在画面里，那玩家会把椅子扒开，然后再爬进去」, and D4
///   21:04 「全部按推荐」): a desk whose way in only a caster chair blocks (FrontRoomsCasterChair) offers HIDE all the same. On the press,
///   with the chair in view, the look goes to its back, the hand pushes it aside (HideChairPushSeconds) and the hide begins as ever;
///   out of view it is moved aside at once, silently, as the dressing does. The player is in the open meanwhile (no hide phase yet).
/// - Found (12-19, 游戏视觉's pull-out): from the Relay's HideCheckEnded(spot, true) to its catch (HidePullOutSeconds later) it pulls
///   the player out: no LEAVE, a find as they come out holds them at the way out's end, and a closet's door stays open.
/// - The Relay at the spot (12-19, the clip review's D1 A; Red 21:04 「全部按推荐」): while it looks into the player's spot, or stands
///   within HideRelayNear of where they would come out, there is no LEAVE, and HIDE is not offered at a spot it looks into or stands
///   by (HideLeaveOffered, HideRelayInTheWay): the camera would pass through it. A player who had just begun to come out when its look
///   begins flinches back in (HideFlinchSeconds) and is found there. Its hands come to the opening and stop there (HidePullTargetFor).
/// - Codex (TR15): FrontRoomsCodex.Learn(HideWhenItComes) only from a hide with the Relay on the map (hidden while it is there, or
///   still hidden when it steps on) or during floor 1's set piece (12-18), tried once a run; HideFirstTime once a run, when the
///   player is first hidden.
/// </summary>
public sealed partial class FrontRooms3DGame
{
    /// <summary>Going in and coming out of a hide spot, seconds (the walk to the opening comes first, at the walk's pace).</summary>
    public const float HideEnterSeconds = .6f, HideLeaveSeconds = .5f;
    /// <summary>A desk's. Red 2026-12-20, asked with a picture when a player counts as hidden there, 0.6 s or as the head is under the edge:
    /// 「B：1.4 秒」. The hide camera's desk moves are written for these (their gates: FrontRoomsHideCameraKeys.DeskIn 1.40, DeskOut 0.85).</summary>
    public const float HideDeskEnterSeconds = 1.4f, HideDeskLeaveSeconds = .85f;
    /// <summary>The seconds in and out of this spot.</summary>
    public static float HideEnterSecondsFor(FrontRoomsHideSpot spot) => spot != null && spot.Kind == FrontRoomsHideKind.Desk ? HideDeskEnterSeconds : HideEnterSeconds;
    public static float HideLeaveSecondsFor(FrontRoomsHideSpot spot) => spot != null && spot.Kind == FrontRoomsHideKind.Desk ? HideDeskLeaveSeconds : HideLeaveSeconds;
    /// <summary>Their noises: metres of path at the v2 loudness (times the tier's hearing), as a door eased open (6 m). Red may tune.</summary>
    public const float HideEnterLoudness = 6f, HideLeaveLoudness = 6f;
    /// <summary>HIDE is offered within this many flat metres of a spot's stand point, in front of its opening.</summary>
    public const float HideReach = 1.4f;
    /// <summary>
    /// The camera's near clip in a hide spot, every kind (12-19): first for a closet's see-through doors (the louvre's review; the
    /// wardrobe since), whose inner side stands 0.11 m from the hidden eye: at the game's 0.06 m a sideways peek cuts it at the screen's
    /// edge, most on a screen wider than 16:9 (21:9, 32:9, a phone in landscape) or on a squarer iPad. Since the clip review (Red
    /// 「确保任何情况下都不能穿模」) in every spot, from the frame after the press to the end of the way out: the closet's way out (its
    /// moving door 0.10 m or more from the eye's path, the look free: HideDoorLeaveSeconds) and a desk's crawl (its parts 0.134 m from
    /// the eye's path) clear it on every screen. At 0.03 m the near plane's corners reach 0.092 m from the eye (32:9), at any look.
    /// Lowered and put back as FrontRoomsInspect does at a door's glass (HideNearLowered, HideNearClip).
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
    /// <summary>
    /// The Relay this near (m, flat) to where the player would come out of their spot, or to their walk into one: no LEAVE, no HIDE (12-19,
    /// D1 A). Its hood hangs 0.93 m ahead of its feet; the player's body is 0.30 m round.
    /// </summary>
    public const float HideRelayNear = 1.5f;
    /// <summary>Back in from a way out only just begun when the Relay's look begins (D1 A): at most this long.</summary>
    public const float HideFlinchSeconds = .45f;
    /// <summary>
    /// The push that clears a chair out of the way in (Red 12-19 19:38, D4): the look to its back, the hand on it HideChairContactSeconds
    /// in (the chair rolls from there: FrontRoomsCasterChair, Pushed with Hand), the hide after HideChairPushSeconds. A step up to it
    /// comes first when it is out of reach (HideChairReach, flat, to the back), at most HideChairStepSeconds.
    /// </summary>
    public const float HideChairPushSeconds = .45f, HideChairContactSeconds = .18f, HideChairReach = .75f, HideChairStepSeconds = .4f;
    // How far each side of the way in a chair is taken clear (m), and the farthest it is pushed.
    const float HideChairLane = .36f, HideChairMostMetres = 1.3f, HidePictureLane = .24f, HidePictureKneel = .5f;
    /// <summary>
    /// A closet's door, seconds each: open going in, open coming out, shut inside, yanked by the Relay's look, back to ajar. Coming out
    /// it is the eye's race: the eye starts 0.106 m behind the shut door and leaves in HideLeaveSeconds. Open in 0.18 s the wardrobe's
    /// door never comes nearer to the eye's path (HideEyeAt) than it was shut, whatever the way out's end (the stand point, 0.25 or 0.5 m
    /// past it), begun while the door still shuts, or broken off by the flinch; from a lesson closet, whose stand point is nearer the
    /// hinge, 0.101 m at 0.5 m past it (the near plane's corners reach 0.0916 m at 32:9). In 0.2 s it comes to 0.096 m, a lesson closet's
    /// to 0.081; in the 0.3 s of the way in it would stand in the eye's way. The way in is clear: at least 0.17 m, a lesson closet's 0.15
    /// (12-20, the wardrobe with its eye 0.125 m behind the door plane).
    /// </summary>
    public const float HideDoorOpenSeconds = .3f, HideDoorLeaveSeconds = .18f, HideDoorShutSeconds = .3f, HideDoorYankSeconds = .2f, HideDoorRestSeconds = .8f;
    // Open past this much, a door can stand in the walk in from beside its hinge (HideDoorInWalk).
    const float HideDoorWide = .5f;
    /// <summary>A closet it found empty: the door falls to ajar in this while the Relay stands back from its swing
    /// (FrontRoomsRelayRig.SwingAhead); in 0.8 s it was still swinging where the Relay already walked (review 12-20).</summary>
    public const float HideDoorDropSeconds = .4f;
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
    /// <summary>Where the last walk into a spot ends (its stand feet, or beside something that stands on them), set just before HideEntering:
    /// the hide camera's way in starts there.</summary>
    public static Vector3 HideWayInFeet { get; private set; }
    /// <summary>The first time this run the player is hidden (the phone's codex learns hiding: FrontRoomsCodex.Learn once it lands).</summary>
    public static event Action<FrontRoomsHideSpot> HideFirstTime;

    /// <summary>A chair in the way of a spot's way in, and the push that clears it: flat direction and metres.</summary>
    struct HideChairMove
    {
        public FrontRoomsCasterChair chair;
        public Vector3 direction;
        public float metres;
    }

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
    // The camera's near clip the hide lowered from (0: not lowered).
    float hideNearFrom;
    // Where the way out ends (HideExitFeet, chosen as the leave begins); not chosen: the stand point's HideStandFeet.
    Vector3 hideExitFeet;
    bool hideExitChosen;
    // Where the walk in ends (HideEntryFeet, chosen at the press).
    Vector3 hideEntryFeet;
    // The push before a hide: the spot it is for (null: none), the chairs, where each goes, the walk in's end behind them, the clocks.
    FrontRoomsHideSpot hidePushSpot;
    readonly HideChairMove[] hidePushMoves = new HideChairMove[2], hidePlanMoves = new HideChairMove[2];
    readonly List<FrontRoomsCasterChair> hideChairsNear = new List<FrontRoomsCasterChair>(8);
    int hidePushCount;
    Vector3 hidePushEntry;
    float hidePushStep, hidePushTime, hidePushDrop, hidePushYaw, hidePushPitch;
    bool hidePushDone;
    // The flinch back in (D1 A): the share of the way out still to run back, and the seconds it has for it (0: none).
    float hideFlinch, hideFlinchLeft;
    float hideLeaveWait;   // LEAVE pressed with a chair in the way: the seconds left until they come out after it
    // The offer-time test (HideSpotOffered) of the spots the aim met since the last scan, and the refusals logged this floor.
    readonly Dictionary<FrontRoomsHideSpot, bool> hideOfferSeen = new Dictionary<FrontRoomsHideSpot, bool>();
    readonly HashSet<FrontRoomsHideSpot> hideRefusedLogged = new HashSet<FrontRoomsHideSpot>();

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
        hideFlinch = hideFlinchLeft = hideLeaveWait = 0f;
        hidePushSpot = null;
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
        if (hidePushSpot != null) return HidePushStep(dt, ref lookYaw, ref lookPitch);
        if (hidePhase == FrontRoomsHidePhase.None || hideSpot == null || playerRoot == null || playerBody == null) return false;
        hideTime += dt;
        // The hide's own moves are no steps: no footstep, no step noise.
        stepTime = 0f;
#if UNITY_WEBGL && !UNITY_EDITOR
        // D3 (Red 12-19 21:04 「全部按推荐」): the browser build draws the raised phone in the world, where a built closet's door (0.11 m
        // from the eye) cuts it: in a closet it comes down again. Native builds draw it over everything and keep it.
        if (hideSpot.Closet != null && FrontRoomsPhone.Raised) FrontRoomsPhone.Lower();
#endif
        var drop = Mathf.Max(0f, EyeHeight - hideSpot.EyeHeight);
        switch (hidePhase)
        {
            case FrontRoomsHidePhase.Entering:
            {
                // The walk to the opening (to the walk-in end chosen at the press, HideEntryFeet), then the crawl in: the eye goes down
                // along the spot's path (HideEyeAt, 12-19: under a desk it drops in front of the desk first, then slides under), the body
                // straight under it, and the look turns out as it crawls.
                var enterSeconds = HideEnterSecondsFor(hideSpot);
                var crawl = Mathf.Clamp01((hideTime - hideWalkSeconds) / enterSeconds);
                var walk = hideWalkSeconds > 0f ? Mathf.Clamp01(hideTime / hideWalkSeconds) : 1f;
                var stand = hideEntryFeet;
                if (crawl <= 0f)
                {
                    PlaceHideBody(Vector3.Lerp(hideFrom, stand, Mathf.SmoothStep(0f, 1f, walk)));
                    SetHideDrop(hideDropFrom);
                }
                else PlaceHideEye(HideEyeAt(hideSpot, stand + Vector3.up * (EyeHeight - hideDropFrom), HideEyeNow, crawl), stand.y, Mathf.SmoothStep(0f, 1f, crawl));
                var turn = Mathf.SmoothStep(0f, 1f, Mathf.Clamp01(hideTime / (hideWalkSeconds + enterSeconds)));
                lookYaw = Mathf.LerpAngle(hideYawFrom, hideYawOut, turn);
                lookPitch = Mathf.Lerp(hidePitchFrom, HideSettlePitch, turn);
                if (crawl >= 1f) SetHidePhase(FrontRoomsHidePhase.Hidden);
                break;
            }
            case FrontRoomsHidePhase.Hidden:
                if (hideFlinchLeft > 0f)
                {
                    // Back in along the way out's own path, the look brought back into the peek with it (D1 A).
                    var share = Mathf.Clamp01(dt / hideFlinchLeft);
                    hideFlinchLeft = Mathf.Max(0f, hideFlinchLeft - dt);
                    hideFlinch = hideFlinchLeft > 0f ? Mathf.Lerp(hideFlinch, 0f, share) : 0f;
                    var from = HideOutFeetNow;
                    PlaceHideEye(HideEyeAt(hideSpot, from + Vector3.up * EyeHeight, HideEyeNow, 1f - hideFlinch), from.y, 1f - Mathf.SmoothStep(0f, 1f, hideFlinch));
                    float yawIn = lookYaw, pitchIn = lookPitch;
                    ClampHideLook(ref yawIn, ref pitchIn);
                    lookYaw = Mathf.LerpAngle(lookYaw, yawIn, share);
                    lookPitch = Mathf.Lerp(lookPitch, pitchIn, share);
                    break;
                }
                PlaceHideBody(hideSpot.HidePoint);
                SetHideDrop(drop);
                ClampHideLook(ref lookYaw, ref lookPitch);
                if (hideLeaveWait <= 0f) break;
                // LEAVE pressed, a chair rolling out of the way: out after it, unless the Relay has come meanwhile
                hideLeaveWait -= dt;
                if (HidePulledOut || HideRelayAtSpot)
                {
                    hideLeaveWait = 0f;
                    if (!HidePulledOut) HideDoor(hideSpot, 0f, HideDoorShutSeconds);
                }
                else if (hideLeaveWait <= 0f)
                {
                    hideExitFeet = HideExitFeet(hideSpot, playerBody.skinWidth, playerBody, map);
                    HideComeOut();
                }
                break;
            case FrontRoomsHidePhase.Leaving:
            {
                // The same path back (12-19), from the hidden eye to the standing eye over the way out's end (HideOutFeetNow).
                var t = Mathf.Clamp01(hideTime / HideLeaveSecondsFor(hideSpot));
                var end = HideOutFeetNow;
                PlaceHideEye(HideEyeAt(hideSpot, end + Vector3.up * EyeHeight, HideEyeNow, 1f - t), end.y, 1f - Mathf.SmoothStep(0f, 1f, t));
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
        if (hidePhase != FrontRoomsHidePhase.None || hidePushSpot != null)
        {
            aimed = null;
            inspectAimed = null;
            aimedHold = false;
            prompt = null;
            aimKind = FrontRoomsMapWorld.AimKind.None;
            if (hideLeaveWait > 0f || !HideLeaveOffered(hidePhase, FrontRoomsPhoneLink.Raised, HidePulledOut, HideRelayAtSpot)) return;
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
            if (hidePhase == FrontRoomsHidePhase.None) HideOrPush(hideAimed);
            else if (hidePhase == FrontRoomsHidePhase.Hidden && hideFlinchLeft <= 0f) BeginLeaveHide();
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
            // 12-19, the clip review: a desk whose walk in can end nowhere clear (a chair in the way of the body or of the crawl's eye
            // path) stays a spot but is not offered (HideSpotOffered, kept for the scan's half second; the refusal logged once).
            if (!HideOffered(s)) continue;
            // D1 A: not at a spot the Relay looks into or stands by.
            if (HideRelayBlocks(s, feet, s.StandPoint)) continue;
            if (HideDoorInWalk(s, feet)) continue;
            if (!FrontRoomsHideSpots.Allowed(map, s, out _)) continue;
            // Floor 1's lesson closet (12-19, 教程设计 S3 with 关卡设计): offered while the set piece's Relay stands at the glass, and
            // since TW7 from the reception's warning in its walk-in (the first flicker), not only from Stand (LessonOffered).
            if (s.Lesson && !LessonOffered(setPieceStage, setPieceNear)) continue;
            best = s;
            bestDistance = distance;
        }
        return best;
    }

    /// <summary>
    /// A closet's door stands wide open (HideDoorWide: the first 0.4 s of its way back to ajar after a hide) and the walk in from
    /// <paramref name="feet"/> to the stand point would pass within the eye's reach of it: from beside the wardrobe on the hinge's side,
    /// where it would come to 0.03 m. HIDE waits for it. Any other walk in clears it by 0.15 m or more (12-20). Public for the tests.
    /// </summary>
    public static bool HideDoorInWalk(FrontRoomsHideSpot s, Vector3 feet)
    {
        if (s.Closet == null || s.Closet.Open01 <= HideDoorWide || !s.Closet.OpeningWorld(out _, out _, out var half, out _, out _)) return false;
        var along = HideFlat(s.StandPoint - feet);
        var hinge = HideFlat(s.Closet.Hinge.position - feet);
        var t = along.sqrMagnitude > 1e-6f ? Mathf.Clamp01(Vector3.Dot(hinge, along) / along.sqrMagnitude) : 0f;
        // the door is as wide as its opening
        var reach = 2f * half + FrontRoomsHideSpots.EyePathRadius;
        return (hinge - along * t).sqrMagnitude < reach * reach;
    }

    // ---------- A chair in the way ----------

    // The press: a chair in the way goes aside first (in view by hand, out of view at once), then the hide.
    void HideOrPush(FrontRoomsHideSpot spot)
    {
        if (spot == null || playerRoot == null || playerBody == null) return;
        // a desk the body gets into as things stand, with nothing on the picture's way in either: no push for a chair beside it
        var desk = spot.Kind == FrontRoomsHideKind.Desk;
        var fits = !desk || HideEntryClear(spot, playerBody.skinWidth, playerBody, map, out _);
        if (desk && fits && HidePictureClear(spot))
        {
            BeginHide(spot);
            return;
        }
        if (!HideChairPlan(spot, playerRoot.position, hidePlanMoves, out var count, out var entry))
        {
            // offered half a second ago, and no room for the chair from where they stand now: not through it (asked again next frame)
            if (!fits || !desk && count > 0)
            {
                hideOfferSeen.Remove(spot);
                return;
            }
            BeginHide(spot);
            return;
        }
        hidePushCount = 0;
        for (var i = 0; i < count; i++)
        {
            var m = hidePlanMoves[i];
            // out of view, where it stands and where it goes: at once and silent (the chair takes a move from outside as its new rest)
            if (!m.chair.InView(cam) && !m.chair.InView(cam, m.direction * m.metres)) m.chair.transform.position += m.direction * m.metres;
            else hidePushMoves[hidePushCount++] = m;
        }
        Physics.SyncTransforms();
        if (hidePushCount == 0)
        {
            BeginHide(spot);
            return;
        }
        hidePushSpot = spot;
        hidePushEntry = entry;
        hidePushStep = hidePushTime = 0f;
        hidePushDone = false;
        hidePushDrop = rig != null ? rig.StanceDrop : 0f;
        hidePushYaw = yaw;
        hidePushPitch = pitch;
        Log("HIDE · a chair in the way into " + spot + ": pushed aside first (" + hidePushCount + ", "
            + hidePushMoves[0].metres.ToString("0.00", CultureInfo.InvariantCulture) + " m)");
    }

    // Each frame of the push: a step up to the chair when it is out of reach, the look to its back and a little down, the hand on it, the
    // chairs rolling; then the hide. Ended by anything that ends play in the open (a catch, a shot, a pause of the run).
    bool HidePushStep(float dt, ref float lookYaw, ref float lookPitch)
    {
        var spot = hidePushSpot;
        var chair = hidePushMoves[0].chair;
        if (chair == null || phase != Phase.Playing || playerRoot == null || playerBody == null || !playerBody.enabled || rig != null && rig.InShot)
        {
            hidePushSpot = null;
            SetHideDrop(hidePushDrop);
            return false;
        }
        stepTime = 0f;
        var back = chair.BackPoint(playerRoot.position);
        var to = HideFlat(back - playerRoot.position);
        // camera motion 0 in the settings: the hand, the chair's roll and the wait, with no step, turn or dip of the picture
        var still = FrontRoomsSettings.CameraMotionScale <= 0f;
        if (!still && hidePushTime <= 0f && hidePushStep < HideChairStepSeconds && to.magnitude > HideChairReach)
        {
            hidePushStep += dt;
            playerBody.Move(Vector3.ClampMagnitude(to, Mathf.Min(Walk * dt, to.magnitude - HideChairReach)));
        }
        else hidePushTime += dt;
        // the look: most of the way to the back by the contact, kept there
        var eye = cam != null ? cam.transform.position : playerRoot.position + Vector3.up * EyeHeight;
        var aim = back - eye;
        var w = still ? 0f : .7f * Mathf.SmoothStep(0f, 1f, Mathf.Clamp01((hidePushStep + hidePushTime) / Mathf.Max(.01f, hidePushStep + HideChairContactSeconds)));
        lookYaw = Mathf.LerpAngle(hidePushYaw, Mathf.Atan2(aim.x, aim.z) * Mathf.Rad2Deg, w);
        lookPitch = Mathf.Lerp(hidePushPitch, Mathf.Clamp(-Mathf.Atan2(aim.y, HideFlat(aim).magnitude) * Mathf.Rad2Deg, -10f, 40f), w);
        var lean = still ? 0f : Mathf.SmoothStep(0f, 1f, Mathf.Clamp01(hidePushTime / HideChairContactSeconds));
        SetHideDrop(hidePushDrop + .08f * lean);
        if (!hidePushDone && hidePushTime >= HideChairContactSeconds)
        {
            hidePushDone = true;
            for (var i = 0; i < hidePushCount; i++)
            {
                var m = hidePushMoves[i];
                if (m.chair == null) continue;
                HideShove(m, spot);
            }
            if (rig != null) rig.Kick(.6f, .2f);
        }
        if (hidePushTime >= HideChairPushSeconds)
        {
            hidePushSpot = null;
            BeginHideTo(spot, hidePushEntry);
        }
        return true;
    }

    // The hand's push: clear of the way in before the eye comes down there, about 0.6 s on.
    void HideShove(HideChairMove m, FrontRoomsHideSpot spot)
    {
        var speed = Mathf.Clamp(Mathf.Max(Mathf.Sqrt(2f * FrontRoomsCasterChair.Friction * m.metres * 1.1f), m.metres / .6f + .48f), .8f, FrontRoomsCasterChair.MaxSpeed);
        m.chair.Shove(m.direction * speed, (Vector3.Dot(Vector3.Cross(-spot.Out, m.direction), Vector3.up) >= 0f ? 1f : -1f) * 70f, FrontRoomsChairPush.Hand, m.chair.BackPoint(playerRoot.position));
    }

    /// <summary>
    /// The caster chairs in the way into a spot and the pushes that clear them (at most two): true when the way in is clear without them
    /// (<paramref name="entry"/>: where the walk in then ends; a desk: the crawl's eye path too) and each has room to roll clear of the
    /// lane; <paramref name="count"/> 0 when none stands in the lane. Nothing moves. False too when anything but a chair is in the way.
    /// The wardrobe's door (hinge 0.42 m to the hider's left, 0.42 m wide, its feet behind it) swings inside the lane: a chair it could
    /// meet is in the lane too and goes aside first; one beside the lane is past the open door. A chair that comes there later gives way
    /// to the leaf (FrontRoomsCasterChair).
    /// </summary>
    bool HideChairPlan(FrontRoomsHideSpot spot, Vector3 from, HideChairMove[] into, out int count, out Vector3 entry)
    {
        count = 0;
        entry = HideStandFeet(spot, playerBody != null ? playerBody.skinWidth : 0f);
        if (spot.KneeHeld != null) return false;
        FrontRoomsCasterChair.Near(spot.HidePoint + spot.Out * (spot.FrontOut + .5f), 1.6f, hideChairsNear);
        if (hideChairsNear.Count == 0) return false;
        // the way in without them: their boxes out of the physics while it is asked
        for (var i = 0; i < hideChairsNear.Count; i++) hideChairsNear[i].SetSolid(false);
        var clear = HideEntryClear(spot, playerBody != null ? playerBody.skinWidth : 0f, playerBody, map, out entry);
        for (var i = 0; i < hideChairsNear.Count; i++) hideChairsNear[i].SetSolid(true);
        if (!clear) return false;
        var ok = true;
        for (var i = 0; i < hideChairsNear.Count && ok; i++)
        {
            var c = hideChairsNear[i];
            if (HideLaneClear(c, spot, from, entry, Vector3.zero) && (c.RollVelocity.sqrMagnitude < 1e-6f || HideLaneClear(c, spot, from, entry, c.RollLeft * .5f) && HideLaneClear(c, spot, from, entry, c.RollLeft))) continue;
            if (count >= into.Length) return false;
            ok = HideChairClearing(c, spot, from, entry, playerBody, out var direction, out var metres);
            into[count++] = new HideChairMove { chair = c, direction = direction, metres = metres };
        }
        hideChairsNear.Clear();
        return ok && count > 0;
    }

    // A chair, as if it stood this much further, clear of the way in: HideChairLane off the walk and the body's line to the hidden feet,
    // and under a desk HidePictureLane off the picture's way.
    static bool HideLaneClear(FrontRoomsCasterChair chair, FrontRoomsHideSpot spot, Vector3 from, Vector3 entry, Vector3 moved) =>
        chair.FootDistance(from, entry, moved) > HideChairLane && chair.FootDistance(entry, spot.HidePoint, moved) > HideChairLane
        && HidePictureOff(chair, spot, moved);

    // The picture's way under a desk is not the body's: FrontRoomsHideCamera kneels over the knee's middle, HidePictureKneel out from the
    // desk's front, wherever the walk ends (before that it is higher than a chair), goes in there, then turns to the open end where the
    // hidden eye is; its probe is a 0.1 m sphere. HidePictureLane: that and its sway.
    static bool HidePictureOff(FrontRoomsCasterChair chair, FrontRoomsHideSpot spot, Vector3 moved)
    {
        if (spot.Kind != FrontRoomsHideKind.Desk) return true;
        var mouth = spot.HidePoint + spot.Out * spot.FrontOut
            - Vector3.Cross(Vector3.up, spot.Out) * (FrontRoomsHideDress.OfficeDeskHideEye.x - FrontRoomsHideDress.OfficeDeskKnee.center.x);
        return chair.FootDistance(mouth + spot.Out * HidePictureKneel, mouth, moved) > HidePictureLane && chair.FootDistance(mouth, spot.HidePoint, moved) > HidePictureLane;
    }

    // No chair on the picture's way to the hidden eye, nor rolling onto it.
    bool HidePictureClear(FrontRoomsHideSpot spot)
    {
        if (spot.Kind != FrontRoomsHideKind.Desk) return true;
        FrontRoomsCasterChair.Near(spot.HidePoint + spot.Out * (spot.FrontOut + .5f), 1.6f, hideChairsNear);
        var clear = true;
        for (var i = 0; i < hideChairsNear.Count && clear; i++)
        {
            // where it stands, and where a roll it is still on takes it (they ran into it on the way here)
            var c = hideChairsNear[i];
            clear = HidePictureOff(c, spot, Vector3.zero) && (c.RollVelocity.sqrMagnitude < 1e-6f || HidePictureOff(c, spot, c.RollLeft * .5f) && HidePictureOff(c, spot, c.RollLeft));
        }
        hideChairsNear.Clear();
        return clear;
    }

    // The shortest of the pushes that takes a chair clear of the way in: to either side, straight or some way out from the desk (a chair
    // in the knee's mouth comes out past the desk's legs), never toward the desk; each tried with its own sweep, past
    // the player's own body (they push it past their legs).
    static bool HideChairClearing(FrontRoomsCasterChair chair, FrontRoomsHideSpot spot, Vector3 from, Vector3 entry, Collider body, out Vector3 direction, out float metres)
    {
        direction = Vector3.zero;
        metres = float.MaxValue;
        var across = Vector3.Cross(Vector3.up, spot.Out);
        var side = Vector3.Dot(chair.transform.position - spot.HidePoint, across) >= 0f ? 1f : -1f;
        for (var k = 0; k < 8; k++)
        {
            var out01 = k < 2 ? 0f : k < 4 ? .4f : k < 6 ? .8f : 1.4f;
            var d = (across * (k % 2 == 0 ? side : -side) + spot.Out * out01).normalized;
            var need = 0f;
            for (var m = .1f; m <= HideChairMostMetres && need <= 0f; m += .05f)
                if (HideLaneClear(chair, spot, from, entry, d * m)) need = m;
            if (need <= 0f || need >= metres || chair.FreeDistance(d, need, body) < need - .02f) continue;
            direction = d;
            metres = need;
        }
        return metres < float.MaxValue;
    }

    // ---------- Going in ----------

    // (The film tools and the checks call it by its name alone: no second BeginHide.)
    void BeginHide(FrontRoomsHideSpot spot) => BeginHideTo(spot, null);

    // entry: where the walk in ends when it was worked out before (a chair pushed aside still rolls clear of it); null: worked out now.
    void BeginHideTo(FrontRoomsHideSpot spot, Vector3? entry)
    {
        if (spot == null || playerRoot == null || playerBody == null) return;
        hideSpot = spot;
        hideFlinch = hideFlinchLeft = 0f;
        hideFrom = playerRoot.position;
        hideEntryFeet = entry ?? HideEntryFeet(spot, playerBody.skinWidth, playerBody, map);
        HideWayInFeet = hideEntryFeet;
        hideWalkSeconds = Mathf.Min(.6f, HideFlat(hideEntryFeet - hideFrom).magnitude / Walk);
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
        if (spot.Kind == FrontRoomsHideKind.Desk) FrontRoomsFmod.Caption(HideDeskCaption, spot.Opening);   // a closet's and a corner's: FrontRoomsHideSound
        Event("hide", "in " + spot.Kind + " " + spot.Id + (heard ? ", heard" : ""));
        Log("HIDE · going into " + spot + " at " + elapsed.ToString("0.0", CultureInfo.InvariantCulture) + " s (" + FloorLabel(floor) + ", hide " + hidesThisRun
            + " this run): " + HideRelayReport(heard));
    }

    void BeginLeaveHide()
    {
        if (hideSpot == null || HidePulledOut || hideLeaveWait > 0f) return;
        hideFlinch = hideFlinchLeft = 0f;
        var skin = playerBody != null ? playerBody.skinWidth : 0f;
        hideExitFeet = HideExitFeet(hideSpot, skin, playerBody, map);
        // a chair that came to stand in the way since they went in (off the Relay's legs, or another chair): the hand sends it off first,
        // as on the way in, and they come out once it has rolled clear (HideHoldsBody); only where no end past or beside it takes the
        // body and the picture
        if (playerBody != null && !HideWayOutClear(hideSpot, hideExitFeet, skin) && HideChairPlan(hideSpot, HideStandFeetNow, hidePlanMoves, out var chairs, out _))
        {
            for (var i = 0; i < chairs; i++) HideShove(hidePlanMoves[i], hideSpot);
            if (rig != null) rig.Kick(.6f, .2f);
            HideDoor(hideSpot, 1f, HideDoorOpenSeconds);   // a closet's door goes with it (before a shut door the chair rolled off by itself)
            hideLeaveWait = HideChairPushSeconds;
            return;
        }
        HideComeOut();
    }

    void HideComeOut()
    {
        SetHidePhase(FrontRoomsHidePhase.Leaving);
        hideExitChosen = true;
        HideWayOutFeet = hideExitFeet;
        HideDoor(hideSpot, 1f, HideDoorLeaveSeconds);
        var heard = HideNoiseAt(hideSpot, HideLeaveLoudness);
        HideLeaving?.Invoke(hideSpot);
        if (hideSpot.Kind == FrontRoomsHideKind.Desk) FrontRoomsFmod.Caption(HideDeskCaption, hideSpot.Opening);
        Event("hide", "out " + hideSpot.Kind + " " + hideSpot.Id + (heard ? ", heard" : ""));
        Log("HIDE · coming out of " + hideSpot + " at " + elapsed.ToString("0.0", CultureInfo.InvariantCulture) + " s: " + HideRelayReport(heard));
    }

    bool HideWayOutClear(FrontRoomsHideSpot spot, Vector3 exit, float skin) =>
        FrontRoomsHideSpots.ControllerClear(exit - Vector3.up * skin, skin, playerBody) && HidePictureClear(spot)
        && (spot.Kind == FrontRoomsHideKind.Desk ? FrontRoomsHideSpots.EyePathClear(spot, exit + Vector3.up * EyeHeight, playerBody) : HideNoChairBefore(spot));

    // No chair between a closet's or a corner's hidden feet and its stand point: past one right before the door the way out ended half a metre
    // farther on, and the picture shot over it at 8.5 m/s (the chair row, 12-20). It is sent off first, as before a desk.
    bool HideNoChairBefore(FrontRoomsHideSpot spot)
    {
        FrontRoomsCasterChair.Near(spot.HidePoint + spot.Out * (spot.FrontOut + .5f), 1.6f, hideChairsNear);
        var none = true;
        for (var i = 0; i < hideChairsNear.Count && none; i++) none = hideChairsNear[i].FootDistance(spot.HidePoint, spot.StandPoint) > HideChairLane;
        hideChairsNear.Clear();
        return none;
    }

    // D1 A: back in from a way out under way, from where it has got to (HideHoldsBody's Hidden runs it back over the rest).
    void HideFlinchIn()
    {
        hideFlinch = Mathf.Clamp01(hideTime / HideLeaveSecondsFor(hideSpot));
        hideFlinchLeft = Mathf.Max(.05f, HideFlinchSeconds * hideFlinch);
        SetHidePhase(FrontRoomsHidePhase.Hidden);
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
        hideTime = hideLeaveWait = 0f;
        if (next == FrontRoomsHidePhase.None) hideSpot = null;
#if FRONTROOMS_RELAY_V2
        relay?.SetHiding(hideSpot, hidePhase);
#endif
        if (next != FrontRoomsHidePhase.Hidden || hideSpot == null) return;
        // In while it looks into this spot (it came as they went in, or they flinched back) or pulls them out: the door it yanked stays
        // open. Shut, its arms would come through it 1.4 s on.
        if (!HidePulledOut && !HideRelayLooksIn(hideSpot)) HideDoor(hideSpot, 0f, HideDoorShutSeconds);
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

    /// <summary>And not while the Relay is at the spot (12-19, the clip review's D1 A; Red 21:04 「全部按推荐」: HideRelayInTheWay). Pure, for tests.</summary>
    public static bool HideLeaveOffered(FrontRoomsHidePhase phase, bool phoneRaised, bool pulledOut, bool relayAtSpot) => HideLeaveOffered(phase, phoneRaised, pulledOut) && !relayAtSpot;

    /// <summary>
    /// The Relay stands in the way of a spot's way in or out (D1 A): it looks into that spot, or it is within HideRelayNear (flat) of the
    /// line between <paramref name="a"/> and <paramref name="b"/> (the press and the walk in's end; for LEAVE the way out's end twice).
    /// Pure, for tests.
    /// </summary>
    public static bool HideRelayInTheWay(bool looksIntoIt, Vector3 relayFeet, Vector3 a, Vector3 b)
    {
        if (looksIntoIt) return true;
        var along = HideFlat(b - a);
        var t = along.sqrMagnitude > 1e-6f ? Mathf.Clamp01(Vector3.Dot(HideFlat(relayFeet - a), along) / along.sqrMagnitude) : 0f;
        return HideFlat(relayFeet - (a + along * t)).sqrMagnitude < HideRelayNear * HideRelayNear;
    }

    // The Relay is on the map and in the way between two points of a spot's way in or out.
    bool HideRelayBlocks(FrontRoomsHideSpot spot, Vector3 a, Vector3 b)
    {
#if FRONTROOMS_RELAY_V2
        return relay != null && relay.Released && HideRelayInTheWay(HideRelayLooksIn(spot), relay.Position, a, b);
#else
        return false;
#endif
    }

    // The Relay looks into this spot now (HunterState.CheckHide).
    bool HideRelayLooksIn(FrontRoomsHideSpot spot)
    {
#if FRONTROOMS_RELAY_V2
        return relay != null && spot != null && relay.State == HunterState.CheckHide && relay.HideCheckSpot == spot;
#else
        return false;
#endif
    }

    // The Relay is where the player would come out. The way out's end is worked out only while it is near at all.
    bool HideRelayAtSpot
    {
        get
        {
            if (hideSpot == null || !HideRelayBlocks(hideSpot, hideSpot.StandPoint, hideSpot.StandPoint) && (relay == null || HideFlat(relay.Position - hideSpot.StandPoint).sqrMagnitude > 2.5f * 2.5f)) return false;
            var end = HideExitFeet(hideSpot, playerBody != null ? playerBody.skinWidth : 0f, playerBody, map);
            return HideRelayBlocks(hideSpot, end, end);
        }
    }

    /// <summary>
    /// Where the Relay's hands reach in its pull-out out of <paramref name="spot"/> (12-19, the clip review's F6; Red 21:04 「全部按推荐」
    /// to the hands that come to the opening, about 0.3 m away, below the middle of the view): a desk, 0.05 m in front of its front on
    /// the hidden eye's line, 0.40 m up; a built closet, 0.20 m in front of its planned front (the wardrobe's doors stand 0.075 m behind
    /// that), 0.65 m up, on the middle line of its way in (FrontRoomsHideSpots.ClosetOpening: the moving door's half); a storage corner,
    /// 0.35 m out of the hidden feet, 0.55 m up. From FrontRoomsHideSpots.RelayAnchor both gloves get there with every part of it at
    /// least 0.20 m (the gloves 0.30 m) from the hidden eye and out of the spot's own parts (游戏视觉's FK, W/structures_assets/
    /// relay_clip/fk; the wardrobe's gloves 0.36 m). Public for the clip probe and the tests.
    /// </summary>
    public static Vector3 HidePullTargetFor(FrontRoomsHideSpot spot)
    {
        if (spot.Kind == FrontRoomsHideKind.Desk) return spot.HidePoint + spot.Out * (spot.FrontOut + .05f) + Vector3.up * .40f;
        if (spot.Closet == null) return spot.HidePoint + spot.Out * .35f + Vector3.up * .55f;
        FrontRoomsHideSpots.ClosetOpening(spot, out var middle, out _);
        return middle + spot.Out * .20f + Vector3.up * .65f;
    }

    /// <summary>
    /// What the Relay's hands reach for now (游戏视觉's arms: FrontRoomsRelayRig.PullTarget, set in UpdateRelayRig): the spot's
    /// HidePullTargetFor; found while still coming out (held at the way out's end), the player's chest, 0.25 m under the eye.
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
            if (spot != null) return HidePullTargetFor(spot);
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
    /// Where a hide has the body at a spot's stand point (the walk in ends there, a desk's where the crawl's path is clear too:
    /// HideEntryFeet; and the way out where the controller fits there: HideExitFeet): the stand point raised by the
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
    /// every other stand point was clean; their ways out now end 0.70 m beside). A desk's way out also wants the crawl's eye path
    /// clear from there (FrontRoomsHideSpots.EyePathClear, 12-19, the clip review: the same path in and out, HideEyeAt); where the
    /// controller fits but no eye path is clear, the first point it fits (no shove, as before). Public for the tests.
    /// </summary>
    public static Vector3 HideExitFeet(FrontRoomsHideSpot spot, float skinWidth, Collider ignore, FrontRoomsMapWorld world)
    {
        var across = Vector3.Cross(Vector3.up, spot.Out);
        var fits = HideStandFeet(spot, skinWidth);
        var fitFound = false;
        foreach (var t in HideExitTries)
        {
            if (spot.Closet != null && t.y != 0f) continue;
            var p = spot.StandPoint + spot.Out * t.x + across * t.y;
            if (world != null && world.CellOf(p) != spot.StandCell) continue;
            if (!FrontRoomsHideSpots.ControllerClear(p, skinWidth, ignore)) continue;
            var feet = p + Vector3.up * skinWidth;
            if (spot.Kind != FrontRoomsHideKind.Desk || FrontRoomsHideSpots.EyePathClear(spot, feet + Vector3.up * EyeHeight, ignore)) return feet;
            if (fitFound) continue;
            fits = feet;
            fitFound = true;
        }
        return fits;
    }

    /// <summary>
    /// Where the walk into <paramref name="spot"/> ends (12-19, the clip review): for a desk the first point where the way out could
    /// end (HideExitTries: the stand point, then past or beside it, in its cell) that the player's controller fits
    /// (FrontRoomsHideSpots.ControllerClear) and from whose standing eye the crawl's eye path is clear (FrontRoomsHideSpots.EyePathClear),
    /// raised by the skin; none: the stand point's HideStandFeet (HIDE is not offered there then: HideSpotOffered). Other kinds: the
    /// stand point's HideStandFeet, as before. The same signature as HideExitFeet; public for the clip probe and the tests.
    /// </summary>
    public static Vector3 HideEntryFeet(FrontRoomsHideSpot spot, float skinWidth, Collider ignore, FrontRoomsMapWorld world) =>
        HideEntryClear(spot, skinWidth, ignore, world, out var feet) ? feet : HideStandFeet(spot, skinWidth);

    /// <summary>True when the walk into <paramref name="spot"/> can end clear (HideEntryFeet), with <paramref name="feet"/> there.</summary>
    public static bool HideEntryClear(FrontRoomsHideSpot spot, float skinWidth, Collider ignore, FrontRoomsMapWorld world, out Vector3 feet)
    {
        feet = HideStandFeet(spot, skinWidth);
        if (spot.Kind != FrontRoomsHideKind.Desk) return true;
        var across = Vector3.Cross(Vector3.up, spot.Out);
        foreach (var t in HideExitTries)
        {
            var p = spot.StandPoint + spot.Out * t.x + across * t.y;
            if (world != null && world.CellOf(p) != spot.StandCell) continue;
            if (!FrontRoomsHideSpots.ControllerClear(p, skinWidth, ignore)) continue;
            var at = p + Vector3.up * skinWidth;
            if (!FrontRoomsHideSpots.EyePathClear(spot, at + Vector3.up * EyeHeight, ignore)) continue;
            feet = at;
            return true;
        }
        return false;
    }

    /// <summary>
    /// The offer-time test (12-19, the clip review; besides Allowed and the lesson window): a desk is offered only where its walk in can
    /// end clear (HideEntryClear: a chair pushed in or rolled onto every walk-in end, or in the way of the crawl's eye, refuses it). It
    /// stays a spot all the same (the same desks are spots in view and out of it), and the Relay checks it as ever. Other kinds:
    /// offered. <paramref name="why"/>: the reason when not. Public for the tests.
    /// </summary>
    public static bool HideSpotOffered(FrontRoomsHideSpot spot, float skinWidth, Collider ignore, FrontRoomsMapWorld world, out string why)
    {
        why = null;
        if (spot == null)
        {
            why = "no spot";
            return false;
        }
        if (spot.Kind != FrontRoomsHideKind.Desk) return true;
        // F7 (D4 i), 12-19: a desk read undressed (in the camera's view) with something drawn in its knee that is not its own waits for
        // its dressed read (FrontRoomsHideSpot.KneeHeld; the chair rolled out and the bin moved out of sight, then offered).
        if (spot.KneeHeld != null)
        {
            why = "read in view (undressed), " + spot.KneeHeld + " in its knee";
            return false;
        }
        if (HideEntryClear(spot, skinWidth, ignore, world, out _)) return true;
        why = "no walk-in end where the body and the crawl's eye path are clear (a chair or something else in the way)";
        return false;
    }

    // HideSpotOffered for the player, kept until the next scan (half a second); a refusal is logged once a floor.
    bool HideOffered(FrontRoomsHideSpot s)
    {
        if (hideOfferSeen.TryGetValue(s, out var known)) return known;
        // a desk only a chair blocks, or any other spot with a chair in front: offered where the push can clear it (HideOrPush)
        var chairs = 0;
        var ok = HideSpotOffered(s, playerBody != null ? playerBody.skinWidth : 0f, playerBody, map, out var why);
        if (playerRoot != null && (!ok || s.Kind != FrontRoomsHideKind.Desk))
        {
            var pushed = HideChairPlan(s, playerRoot.position, hidePlanMoves, out chairs, out _);
            if (s.Kind == FrontRoomsHideKind.Desk) ok = pushed;
            else if (!pushed && chairs > 0)
            {
                ok = false;
                why = "a chair in front of it with no room to push it aside";
            }
        }
        hideOfferSeen[s] = ok;
        if (!ok && hideRefusedLogged.Add(s)) Log("HIDE · " + s + " is not offered: " + why);
        return ok;
    }

    /// <summary>
    /// The eye's path into <paramref name="spot"/> (12-19, the clip review; Red 「确保任何情况下都不能穿模」), <paramref name="t01"/> 0 at
    /// the standing eye, 1 at the hidden eye; the way out runs it back. A desk: down to FrontRoomsHideSpots.DuckEye in front of the
    /// desk, then under to the hidden eye, each leg eased over its length's share of the time (the eye stops for an instant at the duck
    /// point, no kink; peak 4.1-5.3 m/s over the 0.6 s crawl, 1.2 times that on the 0.5 s way out; the one straight line it replaces
    /// peaked at 3.6-5.0 m/s and went through the top, the apron and the brace). Other kinds: today's straight line, eased. Pure;
    /// public for the clip probe and the tests.
    /// </summary>
    public static Vector3 HideEyeAt(FrontRoomsHideSpot spot, Vector3 standEye, Vector3 hideEye, float t01)
    {
        if (spot.Kind != FrontRoomsHideKind.Desk) return Vector3.Lerp(standEye, hideEye, Mathf.SmoothStep(0f, 1f, t01));
        var duck = FrontRoomsHideSpots.DuckEye(spot);
        var a = Vector3.Distance(standEye, duck);
        var split = a / Mathf.Max(1e-4f, a + Vector3.Distance(duck, hideEye));
        return t01 < split ? Vector3.Lerp(standEye, duck, Mathf.SmoothStep(0f, 1f, t01 / split))
            : Vector3.Lerp(duck, hideEye, Mathf.SmoothStep(0f, 1f, (t01 - split) / Mathf.Max(1e-6f, 1f - split)));
    }

    // The spot's hidden eye.
    Vector3 HideEyeNow => hideSpot.HidePoint + Vector3.up * hideSpot.EyeHeight;

    // The body straight under the eye (the rig's eye pivot sits straight over the feet), its feet's height from the stand's to the
    // hidden feet's by s, and the stance drop that puts the eye at its height over them.
    void PlaceHideEye(Vector3 eye, float standY, float s)
    {
        var feet = new Vector3(eye.x, Mathf.Lerp(standY, hideSpot.HidePoint.y, s), eye.z);
        PlaceHideBody(feet);
        SetHideDrop(EyeHeight - (eye.y - feet.y));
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

    // TW9: a closet may be built there now, its chunk in view: its box out of the camera's frustum with room to spare, and not beside the
    // player (they would turn into it).
    System.Func<Bounds, bool> hideUnseen;

    bool HideUnseen(Bounds box)
    {
        if (cam == null || playerRoot == null || box.SqrDistance(playerRoot.position) < 1.5f * 1.5f) return false;
        box.Expand(.5f);
        GeometryUtility.CalculateFrustumPlanes(cam, hideViewPlanes);
        return !GeometryUtility.TestPlanesAABB(hideViewPlanes, box);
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
            hideOfferSeen.Clear();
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

    /// <summary>
    /// The camera's near clip is the hide's (HideClosetNearClip) in this phase with this spot: in any spot of any kind, going in, in and
    /// coming out (12-19, the clip review; before, only hidden in a built closet). HideKeepUp asks it each frame before the press can
    /// change the phase, so it is lowered from the frame after the press, kept through a found pull-out and the catch (the phase stays),
    /// and put back on the frame after EndHide, or at ResetHide. Pure; public for the clip probe and the tests.
    /// </summary>
    public static bool HideNearLowered(FrontRoomsHidePhase phase, FrontRoomsHideSpot spot) => phase != FrontRoomsHidePhase.None && spot != null;

    // Each frame and at a run's reset: the near clip lowered while in a spot (HideNearLowered), put back otherwise (never raised past
    // what it found, never lowered twice).
    void HideNearClip()
    {
        if (cam == null) return;
        var low = HideNearLowered(hidePhase, hideSpot);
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
        if (spot.Kind == FrontRoomsHideKind.Desk && playerRoot != null && HideFlat(spot.Opening - playerRoot.position).magnitude <= HideCaptionMetres)
            FrontRoomsFmod.Caption(HideCheckDeskCaption, spot.Opening);
        // D1 A: only just coming out when its look begins: back in along the same path; the look finds them there.
        if (mine && hidePhase == FrontRoomsHidePhase.Leaving)
        {
            HideFlinchIn();
            Log("HIDE · back in: the Relay looks in as they came out (" + (hideFlinch * 100f).ToString("0", CultureInfo.InvariantCulture) + " % of the way)");
        }
        HideDoor(spot, 1f, HideDoorYankSeconds);
    }

    void OnHideCheckEnded(FrontRoomsHideSpot spot, bool found)
    {
        if (spot == null) return;
        Event("hide check", spot.Kind + " " + spot.Id + (found ? ": FOUND the player" : ": empty"));
        if (!found) HideDoor(spot, FrontRoomsHideCloset.DefaultOpen, HideDoorDropSeconds);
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
        hideOfferSeen.Clear();
        hideRefusedLogged.Clear();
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
            added += FrontRoomsHideSpots.Read(map, coord, root, entry.spots, ref hideNextId, playerBody, entry.dressed, hideUnseen ??= HideUnseen);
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
