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
///   (FrontRoomsHideSpots.Allowed, asked again when HIDE is offered).
/// - The verb is USE (E, the pad's A, the touch USE disc) in the crosshair grammar: "E · HIDE" at a spot within HideReach, in front of
///   it; "E · LEAVE" inside one. The touch disc says HIDE and LEAVE (UseKind Hide, Leave). No new key, nothing about the Relay in it.
/// - Going in: the body walks to the opening and crawls in (HideEnterSeconds), the eye going down (the rig's StanceDrop) and the look
///   turning out; coming out takes HideLeaveSeconds. Each makes a small noise at the spot as it begins (HideEnterLoudness,
///   HideLeaveLoudness), heard by the Relay's path hearing (FrontRoomsMapHunter.HideNoise). Inside, the body does not move (its
///   controller off), the eye is low and the look keeps to a narrow peek round the way out.
/// - A closet's door (游戏视觉's FrontRoomsHideCloset) opens as the player goes in or out and shuts once they are in; the Relay's look
///   yanks it open, and an empty look leaves it ajar again. A chunk is read (its desks dressed, its closets built) only out of the
///   camera's view, so nothing is seen to move or appear.
/// - The phone may be raised inside (Red to decide): while it is up its light shows the player and the spot hides nothing
///   (FrontRoomsMapHunter.HidePhoneUp). USE, and so LEAVE, waits for it to come down, as everywhere.
/// - Logs: "HIDE · ..." lines and "hide" event rows. Sound (audio as events, briefs/sound.md): HideEntering, HideLeaving and the
///   Relay's HideCheckBegan / HideCheckEnded; their captions go through the sound layer (FrontRoomsFmod.Caption) until it takes them.
/// - Codex (TR15): FrontRoomsCodex.Learn(HideWhenItComes) only from a hide with the Relay on the map (hidden while it is there, or
///   still hidden when it steps on), tried once a run; HideFirstTime once a run, when the player is first hidden.
/// </summary>
public sealed partial class FrontRooms3DGame
{
    /// <summary>Going in and coming out of a hide spot, seconds (the walk to the opening comes first, at the walk's pace).</summary>
    public const float HideEnterSeconds = .6f, HideLeaveSeconds = .5f;
    /// <summary>Their noises: metres of path at the v2 loudness (times the tier's hearing), as a door eased open (6 m). Red may tune.</summary>
    public const float HideEnterLoudness = 6f, HideLeaveLoudness = 6f;
    /// <summary>HIDE is offered within this many flat metres of a spot's stand point, in front of its opening.</summary>
    public const float HideReach = 1.4f;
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
    static readonly Plane[] hideViewPlanes = new Plane[6];

    /// <summary>Sound (audio as events only): the player began to go into a hide spot (its Opening and Kind).</summary>
    public static event Action<FrontRoomsHideSpot> HideEntering;
    /// <summary>Sound: the player began to come out of a hide spot.</summary>
    public static event Action<FrontRoomsHideSpot> HideLeaving;
    /// <summary>The first time this run the player is hidden (the phone's codex learns hiding: FrontRoomsCodex.Learn once it lands).</summary>
    public static event Action<FrontRoomsHideSpot> HideFirstTime;

    sealed class HideChunk
    {
        public GameObject root;
        public readonly List<FrontRoomsHideSpot> spots = new List<FrontRoomsHideSpot>();
    }

    readonly Dictionary<GridCoord, HideChunk> hideChunks = new Dictionary<GridCoord, HideChunk>();
    readonly List<FrontRoomsHideSpot> hideSpots = new List<FrontRoomsHideSpot>();
    // Office closets planned where the desks leave an Office zone thin: offered to nobody until 游戏视觉's closet is built there.
    readonly List<FrontRoomsHideSpot> hidePlanned = new List<FrontRoomsHideSpot>();
    readonly List<GridCoord> hideBuilt = new List<GridCoord>();
    readonly List<GridCoord> hideGone = new List<GridCoord>();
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
        HideForgetFloor();
        UnbindHideRelay();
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
                PlaceHideBody(crawl <= 0f ? Vector3.Lerp(hideFrom, hideSpot.StandPoint, Mathf.SmoothStep(0f, 1f, walk)) : Vector3.Lerp(hideSpot.StandPoint, hideSpot.HidePoint, s));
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
                PlaceHideBody(Vector3.Lerp(hideSpot.HidePoint, hideSpot.StandPoint, s));
                SetHideDrop(Mathf.Lerp(drop, 0f, s));
                if (t >= 1f) EndHide();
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
            if (hidePhase != FrontRoomsHidePhase.Hidden || FrontRoomsPhoneLink.Raised) return;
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

    // The nearest spot the ray meets in its aim box within reach, nothing solid in front of it, the player in front of its opening.
    FrontRoomsHideSpot HideSpotOnRay(Ray ray)
    {
        if (hideSpots.Count == 0) return null;
        var feet = playerRoot.position;
        var solid = AimCast(ray, out var hit) ? hit.distance + FrontRoomsInspect.SurfaceSlack : Reach;
        FrontRoomsHideSpot best = null;
        var bestDistance = float.MaxValue;
        for (var i = 0; i < hideSpots.Count; i++)
        {
            var s = hideSpots[i];
            var toStand = HideFlat(s.StandPoint - feet);
            if (toStand.sqrMagnitude > HideReach * HideReach) continue;
            if (Vector3.Dot(HideFlat(feet - s.HidePoint), s.Out) <= .2f) continue;
            if (!s.AimBox.IntersectRay(ray, out var distance) || distance > Reach || distance > solid || distance >= bestDistance) continue;
            if (!FrontRoomsHideSpots.Allowed(map, s, out _)) continue;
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
        if (hideSpot == null) return;
        SetHidePhase(FrontRoomsHidePhase.Leaving);
        HideDoor(hideSpot, 1f, HideDoorOpenSeconds);
        var heard = HideNoiseAt(hideSpot, HideLeaveLoudness);
        HideLeaving?.Invoke(hideSpot);
        FrontRoomsFmod.Caption(hideSpot.Kind == FrontRoomsHideKind.Desk ? HideDeskCaption : HideClosetCaption, hideSpot.Opening);
        Event("hide", "out " + hideSpot.Kind + " " + hideSpot.Id + (heard ? ", heard" : ""));
        Log("HIDE · coming out of " + hideSpot + " at " + elapsed.ToString("0.0", CultureInfo.InvariantCulture) + " s: " + HideRelayReport(heard));
    }

    // Out, standing at the stand point: the body's controller back on, the eye up.
    void EndHide()
    {
        if (playerRoot != null && hideSpot != null) playerRoot.position = hideSpot.StandPoint;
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
        HideDoor(hideSpot, 0f, HideDoorShutSeconds);
        Log("HIDE · hidden in " + hideSpot + " at " + elapsed.ToString("0.0", CultureInfo.InvariantCulture) + " s" + HideCheckText());
        HideLearnRule();
        if (hideFirstDone) return;
        hideFirstDone = true;
        Event("hide", "first hide this run");
        HideFirstTime?.Invoke(hideSpot);
    }

    // TR15 (总控's list, Red 12-17): HIDE WHEN IT COMES is learned only by a hide with the Relay on the map: hidden while it is there,
    // or still hidden when it steps on (Away and Arrive are backstage). Tried once a run: FrontRoomsCodex.Learn stores it once, and the
    // phone holds a new rule for the next landing or the caught card.
    void HideLearnRule()
    {
        if (hideRuleDone || hidePhase != FrontRoomsHidePhase.Hidden || hideSpot == null || relay == null || !relay.OnMap) return;
        hideRuleDone = true;
        if (FrontRoomsCodex.Learn(FrontRoomsRule.HideWhenItComes)) Log("HIDE · codex: HIDE WHEN IT COMES learned");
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
        return relay != null && relay.HideCheckSpot == hideSpot && hideSpot != null ? " (it means to check this spot: " + relay.HideCheckWhy + ")" : "";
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
        Log("HIDE · the Relay's check of " + spot + (found ? " FOUND the player (caught)" : " was empty") + " at " + elapsed.ToString("0.0", CultureInfo.InvariantCulture) + " s");
    }
#endif

    // ---------- The floor's spots ----------

    void HideForgetFloor()
    {
        hideChunks.Clear();
        hideSpots.Clear();
        hidePlanned.Clear();
        hideMap = null;
        hideFloor = -1;
        hideScanClock = 0f;
#if FRONTROOMS_RELAY_V2
        relay?.SetHideSpots(hideSpots);
#endif
    }

    // Every built chunk read once its rooms are furnished (the map settled); a dropped or rebuilt chunk's spots go; a new floor or a
    // moved root starts again. The Relay gets the list whenever it changes.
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
        if (!map.Settled) return;
        hideBuilt.Clear();
        map.BuiltChunks(hideBuilt);
        hideGone.Clear();
        foreach (var pair in hideChunks)
            if (pair.Value.root == null || !hideBuilt.Contains(pair.Key) || map.ChunkRoot(pair.Key) != pair.Value.root) hideGone.Add(pair.Key);
        var changed = hideGone.Count > 0;
        for (var i = 0; i < hideGone.Count; i++) hideChunks.Remove(hideGone[i]);
        var synced = false;
        var planes = false;
        var read = 0;
        var added = 0;
        var waiting = 0;
        for (var i = 0; i < hideBuilt.Count; i++)
        {
            var coord = hideBuilt[i];
            if (hideChunks.ContainsKey(coord)) continue;
            var root = map.ChunkRoot(coord);
            if (root == null) continue;
            // Reading dresses (chairs out, closets built): never where the camera would see it; the next scan tries again.
            if (HideChunkInView(coord, ref planes))
            {
                waiting++;
                continue;
            }
            if (!synced)
            {
                Physics.SyncTransforms();
                synced = true;
            }
            var entry = new HideChunk { root = root };
            added += FrontRoomsHideSpots.Read(map, coord, root, entry.spots, ref hideNextId, playerBody);
            hideChunks[coord] = entry;
            read++;
            changed = true;
        }
        if (!changed) return;
        hideSpots.Clear();
        hidePlanned.Clear();
        foreach (var pair in hideChunks)
            foreach (var s in pair.Value.spots)
                (s.Planned ? hidePlanned : hideSpots).Add(s);
        // The player's own spot, its chunk read again: the same place keeps them.
        if (hideSpot != null && !hideSpots.Contains(hideSpot))
        {
            for (var i = 0; i < hideSpots.Count; i++)
                if ((hideSpots[i].HidePoint - hideSpot.HidePoint).sqrMagnitude < .0025f) { hideSpot = hideSpots[i]; break; }
        }
#if FRONTROOMS_RELAY_V2
        relay?.SetHideSpots(hideSpots);
#endif
        var desks = 0;
        for (var i = 0; i < hideSpots.Count; i++)
            if (hideSpots[i].Kind == FrontRoomsHideKind.Desk) desks++;
        Log("HIDE · " + FloorLabel(floor) + ": " + hideSpots.Count + " hide spots (" + desks + " desks, " + (hideSpots.Count - desks) + " storage corners) and "
            + hidePlanned.Count + " office closets planned (waiting for their dressing) in " + hideChunks.Count + " chunks; " + read + " chunks read now (+" + added + "), "
            + hideGone.Count + " gone, " + waiting + " in view, waiting");
    }
}
