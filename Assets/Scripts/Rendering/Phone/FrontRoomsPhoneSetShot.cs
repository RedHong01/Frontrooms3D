using System;
using System.Collections.Generic;
using UnityEngine;
using I = FrontRoomsShotTimings.Inspect;

/// <summary>
/// The charging set's hand-off close-up (20_design D11; structures_assets/kits/player_phone/research/closeup/closeup_brief.md
/// sections 1, 3, 4 and 6, as corrected by contract_check.md; the entry it uses: map_ask_corrected.md).
/// At the launch's first take of the set the level line's hook (FrontRoomsMapWorld.PhoneSetPresenter) hands us the set. We
/// queue an object close-up of an empty carrier into the game's own C5b commit (FrontRoomsInspectHandOff.Queue, the level
/// line's entry), so the world pauses and every exit is the game's, and place the visible pieces ourselves, every frame, in
/// camera space, from the shot's own weights: the hero card (Kit_PhoneChargeCard) square on in the free rect at the share
/// Share() gives (readable by the 18.6 arcmin rule on desktop, iPad and iPhone), the set behind and below it in its
/// three-quarter view. At the exit both drop out of the frame's bottom right (the pocket beat) and are destroyed once the
/// close-up is over. closed() (the map's: the game files the card) is called exactly once on every path (contract_check 5).
/// - Inert until the entry fills the slot: in mode Auto BeginSet returns false before anything is built while Queue is null,
///   and also when the card kit or the set's card anchors are missing, so the take stays today's plain take.
/// - Mode Examine (DECISIONS #18's hold; the tutorial line rules on it) needs no entry: the set is held low right for up to
///   2.0 s with the carrier on the crosshair, and a second E opens the same close-up through the aimed-E path.
/// - The empty carrier relies on two facts of FrontRoomsInspect (brief risk 3): with no renderers ObjectFovDelta keeps the
///   def's FOV delta and BindDisplay falls back to the box centre. FrontRoomsPhoneSetShotTest (d) checks both.
/// - Nothing runs on a clock of its own while the close-up holds (the shot's weights, FrontRoomsInspect.Age), so the pause
///   sheet, Camera motion 50 % (x1.5) and Off (a cut) all hold. Allocation-free per frame (no LINQ, no closures in the tick).
/// </summary>
public static class FrontRoomsPhoneSetShot
{
    /// <summary>How the take hands the set over: Auto = the take opens the reading close-up; Examine = the hold, a second E opens it.</summary>
    public enum Mode { Auto, Examine }

    /// <summary>The switch's one line (the tutorial line's ruling): the mode every launch starts in.</summary>
    public const Mode DefaultHandOff = Mode.Auto;
    /// <summary>The mode now; reset to <see cref="DefaultHandOff"/> at SubsystemRegistration (a clone harness sets it after).</summary>
    public static Mode HandOff = DefaultHandOff;

    public const string CardKit = "Kit_PhoneChargeCard";
    public const string Transcript = "paper_charger_card";

    // ---- the composition (brief 3.2; desktop is the reference)
    /// <summary>36 degrees vertical while the close-up holds (base 76): the card shows no perspective, the set compresses.</summary>
    public const float FovDelta = -40f;
    /// <summary>The card's distance at the desktop share: the def's dist, so the core's carrier and the desktop DOF sit on the card's plane.</summary>
    public const float DeskDist = .213f;
    /// <summary>The card (127.0 x 76.2 mm, landscape, metres) and its body caps (mm): every language's print is set at 2.90 mm
    /// (Tools/lookdev/gen_phone_card_print.py fills each card; its CLOSEUP_CAP stops a run that would set a language smaller).</summary>
    public const float CardW = .127f, CardH = .0762f, CapMm = 2.9f;
    /// <summary>The card's share of the free rect's height: what the 18.6 arcmin rule needs times LegibleMargin, at least ShareMin
    /// (DesktopShareMin on the desktop's screen class), at most ShareSafeMax, and at most the share at which the card's width is
    /// FreeWidthMax of the free width. Desktop 0.50 (12-04 run closeup1: at 0.55 the set sat so low that both lamps fell into the
    /// hint band and the frame cut the cradle's foot; 2.9 mm caps still read at 32 arcmin, the rule 18.6).</summary>
    public const float ShareMin = .55f, DesktopShareMin = .50f, ShareSafeMax = .86f, LegibleMargin = 1.15f, FreeWidthMax = .90f;
    /// <summary>The card's centre at this height of the free rect on desktop (the set and the hint line below stay clear); handhelds centre it.</summary>
    public const float DesktopCentreY = .60f;
    /// <summary>The set: SetDepth x the card's distance away (pulled nearer by a surface, never nearer than SetMinDepth x), its bounds
    /// centre SetBelow of the frame height under the card's bottom edge and SetRight of the frame width right of the card's centre,
    /// its top seen at SetPitch degrees, yawed SetYaw degrees (positive brings the transformer end, the viewer's right, toward the eye).</summary>
    public const float SetDepth = 2.6f, SetMinDepth = 1.6f, SetBelow = .06f, SetRight = .10f, SetPitch = 40f, SetYaw = 15f;   // closeup1: .11 / .06 put the lamps in the hint band
    /// <summary>The sphere swept from the eye to the set's spot (m).</summary>
    public const float SetSweep = .13f;
    // ---- the travel and the pocket beat (brief 3.2)
    /// <summary>The card's progress lags the shot's weight by CardDelay; the set first lifts Lift off the desk; the card first slides
    /// CardSlide toward the eye along the desk (out from under the cradle's foot), then rises.</summary>
    public const float CardDelay = .12f, Lift = .12f, CardSlide = .06f;
    /// <summary>The pocket: toward a point PocketRight x d right, PocketDown x the half visible height down and PocketNear x d nearer
    /// (d = the card's distance), the card tipping PocketTip degrees face-down; the pieces hide below HideBelow of the shot's weight.</summary>
    public const float PocketDown = 1.4f, PocketRight = .30f, PocketNear = .25f, PocketTip = 25f, HideBelow = .04f;
    // ---- mode Examine: the hold (brief 1 and 6; FrontRoomsShotTimings.Inspect.FirstKeyHoldMax, FirstKeyBreakMove, FirstKeyBreakLookDeg)
    /// <summary>The set comes up in HoldRise seconds to its held pose low right: its bounds centre at viewport (HoldX, HoldY), HoldDepth m ahead.</summary>
    public const float HoldRise = .45f, HoldX = .70f, HoldY = .24f, HoldDepth = .42f;
    /// <summary>The invisible carrier on the crosshair: HoldAim m ahead (nearer in front of a surface, never nearer than HoldAimMin, so its
    /// own aim box stays clear of the open's sweep), and the reach the aim finds it within.</summary>
    public const float HoldAim = .9f, HoldAimMin = .3f, HoldReach = 1.2f;

    /// <summary>The hook's value, one delegate (compared to tell ours from another presenter).</summary>
    public static readonly Func<Transform, Action, bool> Presenter = BeginSet;

    /// <summary>The harness's readings: a take is being presented (queued, held, open or pocketing), and its pieces (null when none).</summary>
    public static bool Presenting => state != State.Idle;
    public static GameObject HeroCard => card;
    public static Transform PresentedSet => set;

    const string FoundCardPrefix = "card";          // the set's own card renderers: card_LOD0..2 (Kit_PhoneChargeSet's foundCard)
    const string PlasticBlack = "Prop_PlasticBlack", PresentedPlastic = "Prop_PhonePlastic";

    enum State { Idle, Queued, Holding, HoldPocket, Open, Pocket }
    static State state;
    static FrontRoomsMapWorld map;
    static FrontRoomsMapHunter hunter;
    static Transform set;
    static GameObject carrierObject, card, orphan;
    static FrontRoomsInspectable carrier;
    static Action closeCall;
    static bool closedCalled, gamePaused;
    static int serial, queuedFrame;
    static readonly List<Renderer> setRenderers = new List<Renderer>(8), foundCard = new List<Renderer>(4), cardRenderers = new List<Renderer>(4);
    static readonly List<Renderer> scratch = new List<Renderer>(16);
    static MaterialPropertyBlock block;
    // The pieces' reference points in their own frames: the card's face centre, the set's bounds centre (scale applied at use).
    static Vector3 cardFace, setCentre;
    // The card kit's face frame: its face normal to +Z, its text-up to +Y.
    static Quaternion cardFrame;
    // Where a leg starts: world points and rotations for the travel (the desk, or the hold), camera-local ones for a pocket.
    static Vector3 setFromAt, cardFromAt;
    static Quaternion setFromRot, cardFromRot;
    // The card under the set's foot while they move as one (the hold): its face centre and rotation in the set's frame.
    static Vector3 cardInSetAt;
    static Quaternion cardInSetRot;
    static float pocketFrom, pocketD, clock, lastD;
    static Vector3 holdEye, holdForward;
    // The composition: viewport x and y of the card's centre, z its share of the frame height; eased when the free rect changes.
    static Vector3 compFrom, compTo;
    static float compK, compSeconds, compAge;
    static bool compSet;
    // The camera this frame.
    static Vector3 camPos;
    static Quaternion camRot = Quaternion.identity;
    static readonly RaycastHit[] hits = new RaycastHit[16];
    static readonly Func<bool> HoldingNow = () => state == State.Holding;
    static Runner runner;

    // ---------------------------------------------------------------- wiring (the pattern of FrontRoomsInspect.ResetStatics)
    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.SubsystemRegistration)]
    static void ResetStatics()
    {
        Cleanup(true);
        orphan = null;
        closeCall = null;
        closedCalled = false;
        Unhook();
        map = null;
        gamePaused = false;
        HandOff = DefaultHandOff;
        FrontRooms3DGame.MapRunStarted -= OnMapRunStarted;
        FrontRooms3DGame.MapRunStarted += OnMapRunStarted;
        FrontRooms3DGame.MapRunEnded -= OnMapRunEnded;
        FrontRooms3DGame.MapRunEnded += OnMapRunEnded;
        FrontRooms3DGame.Paused -= OnPaused;
        FrontRooms3DGame.Paused += OnPaused;
        FrontRoomsInspect.Opened -= OnOpened;
        FrontRoomsInspect.Opened += OnOpened;
        FrontRoomsInspect.Closed -= OnClosed;
        FrontRoomsInspect.Closed += OnClosed;
    }

    static void OnMapRunStarted(FrontRoomsMapWorld world, FrontRoomsMapHunter relay)
    {
        // Anything left from an earlier run is over (it files nothing once that map is gone).
        CallClosed();
        Cleanup(true);
        Unhook();
        map = world;
        hunter = relay;
        // Only to end an Examine hold at a catch (contract_check 4.6); nothing here reads the Relay's state.
        if (hunter != null) hunter.Caught += OnCaught;
        gamePaused = false;
        // The hook is the level line's: set it only when free or already ours, never over another presenter.
        if (map != null && (map.PhoneSetPresenter == null || map.PhoneSetPresenter == Presenter)) map.PhoneSetPresenter = Presenter;
    }

    static void OnMapRunEnded()
    {
        // Teardown: after PhoneRunOff, so a closed() still due files nothing (contract_check 3.2); then the pieces go.
        CallClosed();
        Cleanup(true);
        if (map != null && map.PhoneSetPresenter == Presenter) map.PhoneSetPresenter = null;
        Unhook();
        map = null;
        gamePaused = false;
    }

    static void Unhook()
    {
        if (!ReferenceEquals(hunter, null)) hunter.Caught -= OnCaught;
        hunter = null;
    }

    static void OnPaused(bool paused) => gamePaused = paused;

    // ---------------------------------------------------------------- the take
    /// <summary>
    /// The level line's hook (FrontRoomsMapWorld.PhoneSetPresenter), called at the take inside UpdateAim with the set (already under
    /// the map, its world pose kept) and what to call once its close-up has shut. False = the plain take (the map destroys the set
    /// and files the card): no set, (Auto) no entry in this build, which is checked before anything is built so the take is exactly
    /// today's, a presentation already running, a missing card kit or card anchor, or the entry refusing now. True = ours: shown,
    /// destroyed, and closed() called exactly once. Never throws (it runs inside the game's UpdateAim: contract_check 4.1).
    /// </summary>
    public static bool BeginSet(Transform setTransform, Action closed)
    {
        if (setTransform == null) return false;
        if (HandOff == Mode.Auto && !FrontRoomsInspectHandOff.Ready) return false;
        if (state != State.Idle) return false;
        try
        {
            if (!Build(setTransform)) { Cleanup(false); return false; }
            closeCall = closed;
            closedCalled = false;
            if (HandOff == Mode.Examine)
            {
                BeginHold();
                return true;
            }
            // Queued before the call, so an answer finds the state; the token tells this take's answer from a late one.
            var token = ++serial;
            state = State.Queued;
            queuedFrame = Time.frameCount;
            if (FrontRoomsInspectHandOff.Queue(carrier, opened => OnAnswer(token, opened))) return true;
            // Refused now: the map's plain take destroys the set and files the card, so closed() is not ours to call.
            closeCall = null;
            Cleanup(false);
            return false;
        }
        catch (Exception e)
        {
            Debug.LogException(e);
            closeCall = null;
            Cleanup(false);
            return false;
        }
    }

    /// <summary>
    /// The hero card at the found card's pose (the set's card / card_dir / card_up anchors), the found card hidden, the presented
    /// set's plastic swapped on this instance (Prop_PhonePlastic: Prop_PlasticBlack's 1024 px/m sheet would pass the 2x texel cap at
    /// 0.55 m) and its world-space wear off (it would slide as the set travels; brief 7.2), and the empty carrier at the set's pose.
    /// False before any change to the set when the card kit or an anchor is missing.
    /// </summary>
    static bool Build(Transform s)
    {
        var parent = s.parent;
        var setInfo = FrontRoomsKitLibrary.GetInfo(FrontRoomsMapWorld.PhoneSetKit);
        if (setInfo == null || !setInfo.TryAnchor("card", out var cardAt) || !setInfo.TryAnchor("card_dir", out var cardDirAt)
            || !setInfo.TryAnchor("card_up", out var cardUpAt)) return false;
        var cardInfo = FrontRoomsKitLibrary.GetInfo(CardKit);
        if (cardInfo == null || !cardInfo.TryAnchor("face", out var faceAt) || !cardInfo.TryAnchor("face_dir", out var faceDirAt)
            || !cardInfo.TryAnchor("up", out var upAt)) return false;
        var kitNormal = faceDirAt - faceAt;
        var kitUp = upAt - faceAt;
        var foundNormal = s.TransformDirection(cardDirAt - cardAt);
        var foundUp = s.TransformDirection(cardUpAt - cardAt);
        if (Vector3.Cross(kitNormal, kitUp).sqrMagnitude < 1e-10f || Vector3.Cross(foundNormal, foundUp).sqrMagnitude < 1e-10f) return false;
        EnsureRunner();
        card = FrontRoomsKitLibrary.Spawn(CardKit, parent, Vector3.zero, Quaternion.identity, colliders: false, inspectable: false);
        if (card == null) return false;
        cardFace = faceAt;
        cardFrame = Quaternion.Inverse(Quaternion.LookRotation(kitNormal, kitUp));
        var ct = card.transform;
        ct.rotation = Quaternion.LookRotation(foundNormal, foundUp) * cardFrame;
        ct.position += s.TransformPoint(cardAt) - ct.TransformPoint(faceAt);
        // It stays at the eye in the close-up: its first level throughout, so no level swaps in while it flies (Red 11-13).
        var lod = card.GetComponentInChildren<LODGroup>();
        if (lod != null) lod.ForceLOD(0);
        // The carrier: no renderers, so the core's fill keeps the def's FOV delta and its display is the box centre (risk 3).
        carrierObject = new GameObject(FrontRoomsInspectCatalog.PhoneSetHandOffKit);
        var t = carrierObject.transform;
        // Out of the scene (12-04 run closeup1, CL-6e): an inspectable disabled while it is the open target raises AbortRequested, and a
        // scene unload (END RUN, TRY AGAIN) can disable a carrier under the map before the game's OnDestroy has aborted the close-up, so the
        // game ran EndInspect into its own destroyed UI and filed the card in the teardown. Ours to destroy: Cleanup, or the idle tick.
        if (Application.isPlaying) UnityEngine.Object.DontDestroyOnLoad(carrierObject);
        else t.SetParent(parent, false);
        t.SetPositionAndRotation(s.position, s.rotation);
        carrier = carrierObject.AddComponent<FrontRoomsInspectable>();   // OnEnable ran before Configure: not registered (Auto)
        carrier.Configure(FrontRoomsInspectCatalog.PhoneSetHandOffKit, Def(), CarrierInfo());
        carrier.Available = HoldingNow;
        set = s;
        setCentre = (setInfo.Min + setInfo.Max) * .5f;
        var setCentreWorld = s.TransformPoint(setCentre);
        cardInSetAt = Quaternion.Inverse(s.rotation) * (ct.TransformPoint(faceAt) - setCentreWorld);
        cardInSetRot = Quaternion.Inverse(s.rotation) * ct.rotation;
        // The set's renderers: the found card off for good; the rest are the ones the kit shows (as the station's list).
        s.GetComponentsInChildren(true, scratch);
        for (var i = 0; i < scratch.Count; i++)
        {
            var r = scratch[i];
            if (r == null) continue;
            if (r.name.StartsWith(FoundCardPrefix, StringComparison.Ordinal)) { foundCard.Add(r); r.enabled = false; }
            else if (r.enabled) setRenderers.Add(r);
        }
        if (setRenderers.Count == 0)   // the station had the set hidden at the take: every renderer but the card
            for (var i = 0; i < scratch.Count; i++)
                if (scratch[i] != null && !scratch[i].name.StartsWith(FoundCardPrefix, StringComparison.Ordinal)) setRenderers.Add(scratch[i]);
        scratch.Clear();
        if (block == null) block = new MaterialPropertyBlock();
        var plastic = FrontRoomsSurfaces.TryGet(PresentedPlastic);
        for (var i = 0; i < setRenderers.Count; i++) PresentLook(setRenderers[i], plastic);
        card.GetComponentsInChildren(true, scratch);
        for (var i = 0; i < scratch.Count; i++)
            if (scratch[i] != null && scratch[i].enabled) cardRenderers.Add(scratch[i]);
        scratch.Clear();
        return true;
    }

    /// <summary>On this instance only (the shared materials and every found set stay as they are, brief 7.2): Prop_PlasticBlack becomes
    /// Prop_PhonePlastic, and the world-space wear (_MacroDirt, and _MacroTone, the same field) is off by a property block.</summary>
    static void PresentLook(Renderer r, Material plastic)
    {
        if (r == null) return;
        if (plastic != null)
        {
            var materials = r.sharedMaterials;
            var swapped = false;
            for (var i = 0; i < materials.Length; i++)
            {
                var m = materials[i];
                if (m == null || !m.name.StartsWith(PlasticBlack, StringComparison.Ordinal)) continue;
                if (m.name.Length > PlasticBlack.Length && m.name[PlasticBlack.Length] != ' ') continue;   // not Prop_PlasticBlack_StairInside
                materials[i] = plastic;
                swapped = true;
            }
            if (swapped) r.sharedMaterials = materials;
        }
        r.GetPropertyBlock(block);
        block.SetFloat("_MacroDirt", 0f);
        block.SetFloat("_MacroTone", 0f);
        r.SetPropertyBlock(block);
    }

    /// <summary>The carrier's hand-made kit info (no sidecar): a 0.30 x 0.20 x 0.30 m box on the set's base. Its bounding radius (0.23 m)
    /// sizes the open's sweep: the close-up refuses when a surface is within about 0.40 m in front of the eye (brief 6, Build).</summary>
    public static FrontRoomsKitLibrary.Info CarrierInfo() => new FrontRoomsKitLibrary.Info
    {
        name = FrontRoomsInspectCatalog.PhoneSetHandOffKit,
        boundsMin = new[] { -.15f, 0f, -.15f },
        boundsMax = new[] { .15f, .20f, .15f },
    };

    /// <summary>
    /// The carrier's close-up (brief 6, Def): an object close-up that reads (transcript paper_charger_card, so a handheld's TEXT chip
    /// shows) and pauses explicitly (pause "pause": it never depends on the catalog), paper Foley, at DeskDist with no zoom step (the
    /// zoom distance equals the base), 36 degrees, no turn, the threat gate kept (C36). Only in mode Examine does the aim find it
    /// (ship), on a thin 0.24 x 0.24 m plate within 1.2 m (contract_check 3.10: the box also sizes the open's sweep).
    /// </summary>
    public static InspectDef Def()
    {
        var examine = HandOff == Mode.Examine;
        var d = new InspectDef
        {
            kind = "object", verb = "read", transcript = Transcript, pause = InspectDef.PauseAlways, sound = "paper",
            dist = new[] { DeskDist, DeskDist }, minDist = .15f, fovDelta = FovDelta, noTurn = true, ship = examine, noThreatGate = false,
        };
        if (examine)
        {
            d.reach = HoldReach;
            d.box = new InspectDef.Box { c = new[] { 0f, 0f, 0f }, s = new[] { .24f, .24f, .02f } };
        }
        return d;
    }

    /// <summary>The card's share of the frame height in a free rect (viewport, y up) at this aspect, on this device's screen class.</summary>
    public static float Share(Rect free, float aspect) =>
        Share(free, aspect, FrontRoomsInspectFraming.ScreenArcmin(FrontRoomsHandheld.Active, FrontRoomsHandheld.IsTablet));

    /// <summary>
    /// Brief 6, Share: the share of the free rect's height the 18.6 arcmin rule needs for CapMm caps (times LegibleMargin), at least
    /// ShareMin, at most ShareSafeMax and at most the share at which the card's width is FreeWidthMax of the free width; returned as
    /// the card's share of the whole frame's height. Desktop 0.50, iPad 11-inch 0.537, iPhone 16 Pro 0.738 (2.9 mm caps; brief 2.2 had 0.55 and 0.815).
    /// </summary>
    public static float Share(Rect free, float aspect, float screenArcmin)
    {
        var least = screenArcmin >= FrontRoomsInspectFraming.DesktopArcmin - .5f ? DesktopShareMin : ShareMin;
        if (free.width <= 0f || free.height <= 0f || aspect <= 0f || screenArcmin <= 0f) return least;
        var need = FrontRoomsInspectFraming.ReadArcmin / screenArcmin * CardH * 1000f / CapMm * LegibleMargin;
        var s = Mathf.Min(Mathf.Max(least, need / free.height),
            Mathf.Min(ShareSafeMax, FreeWidthMax * free.width * aspect * CardH / CardW / free.height));
        return s * free.height;
    }

    // ---------------------------------------------------------------- the answers and the close-up's events
    /// <summary>The entry's answer (inside the game's C5b, before rig.Tick). Never throws (contract_check 4.1).</summary>
    static void OnAnswer(int token, bool opened)
    {
        try
        {
            if (token != serial || state != State.Queued) return;   // after our timeout, or not this take's: ignored (contract_check 4.3)
            if (opened && carrier != null && FrontRoomsInspect.Active && ReferenceEquals(FrontRoomsInspect.Current, carrier))
            {
                BeginOpen();
                return;
            }
            // Refused after true (this frame's Relay tick, a catch, a rig shot): the launch's offer is spent, the set goes and the card
            // is filed now; the PH10 row reads "shut after 0.0 s", which no read close-up can (contract_check 4.4).
            Cleanup(true);
            CallClosed();
        }
        catch (Exception e)
        {
            Debug.LogException(e);
            Cleanup(true);
            CallClosed();
        }
    }

    static void OnOpened(FrontRoomsInspectable t)
    {
        // Auto: the answer that follows starts it. Examine: the aimed E opened our held carrier.
        if (ReferenceEquals(t, null) || !ReferenceEquals(t, carrier) || state != State.Holding) return;
        BeginOpen();
    }

    static void OnClosed(FrontRoomsInspectable t)
    {
        // Raised as the return starts (Close inside the game's EndInspect, or LateTick when the shot went on its own): the pocket beat,
        // and the card is filed now. A destroyed carrier is still compared by reference.
        if (ReferenceEquals(t, null) || !ReferenceEquals(t, carrier) || state != State.Open) return;
        BeginPocket();
        CallClosed();
    }

    static void OnCaught()
    {
        // A catch while the world runs under an Examine hold ends it at once (contract_check 4.6).
        if (state != State.Holding && state != State.HoldPocket) return;
        CallClosed();
        Cleanup(true);
    }

    /// <summary>The map's closed(), once (closedCalled; the map's own read flag is the second guard). Its exceptions stay here.</summary>
    static void CallClosed()
    {
        if (closedCalled) return;
        var call = closeCall;
        closeCall = null;
        if (call == null) return;
        closedCalled = true;
        try { call(); }
        catch (Exception e) { Debug.LogException(e); }
    }

    static void BeginOpen()
    {
        state = State.Open;
        if (set != null)
        {
            setFromAt = set.TransformPoint(setCentre);
            setFromRot = set.rotation;
        }
        if (card != null)
        {
            cardFromAt = card.transform.TransformPoint(cardFace);
            cardFromRot = card.transform.rotation;
        }
        compSet = false;
        ShowPieces(true);
    }

    static void BeginPocket()
    {
        state = State.Pocket;
        var shot = FrontRoomsInspect.Shot;
        // The return starts from the pull at the press (an early exit returns from where it is): progress is normalised by it.
        pocketFrom = shot != null ? shot.EasedWeight : 0f;
        pocketD = lastD > 0f ? lastD : DeskDist;
        var cam = Cam();
        if (cam != null) ReadCamera(cam);
        RecordLocal();
    }

    // The pieces' camera-local poses now: a pocket rides the camera, since look is free again during the return (F4).
    static void RecordLocal()
    {
        var inv = Quaternion.Inverse(camRot);
        if (set != null)
        {
            setFromAt = inv * (set.TransformPoint(setCentre) - camPos);
            setFromRot = inv * set.rotation;
        }
        if (card != null)
        {
            cardFromAt = inv * (card.transform.TransformPoint(cardFace) - camPos);
            cardFromRot = inv * card.transform.rotation;
        }
    }

    // ---------------------------------------------------------------- mode Examine: the hold
    static void BeginHold()
    {
        state = State.Holding;
        clock = 0f;
        setFromAt = set.TransformPoint(setCentre);
        setFromRot = set.rotation;
        var cam = Cam();
        if (cam != null)
        {
            ReadCamera(cam);
            PlaceHoldCarrier(cam);
        }
        holdEye = camPos;
        holdForward = camRot * Vector3.forward;
        // The aim finds it (ship, Available while holding): the eye and E  READ CARD, and E opens it through C5b.
        FrontRoomsInspect.Register(carrier);
    }

    static void TickHold()
    {
        if (carrier == null || set == null) { CallClosed(); Cleanup(true); return; }   // the run went (contract_check 3.6)
        var cam = Cam();
        if (cam == null) return;
        ReadCamera(cam);
        // Scaled time stops under the reader's hold and a paused close-up; a pause from play keeps timeScale 1, so it also waits on Paused.
        clock += gamePaused ? 0f : Time.deltaTime;
        if (Vector3.Distance(camPos, holdEye) > I.FirstKeyBreakMove || Vector3.Angle(camRot * Vector3.forward, holdForward) > I.FirstKeyBreakLookDeg
            || clock >= I.FirstKeyHoldMax)
        {
            // Walked, looked away or waited: the set goes to the pocket and the card is filed unseen.
            state = State.HoldPocket;
            clock = 0f;
            pocketFrom = 1f;
            pocketD = DeskDist;
            RecordLocal();
            TickHoldPocket();
            return;
        }
        PlaceHoldCarrier(cam);
        TanOf(cam, out var tanV, out var tanH);
        var at = new Vector3((2f * HoldX - 1f) * tanH, (2f * HoldY - 1f) * tanV, 1f) * HoldDepth;
        var e = FrontRoomsCameraRig.SineIn(clock / HoldRise);
        var rot = Quaternion.Slerp(setFromRot, camRot * ProductView(at), e);
        var setAt = FrontRoomsInspect.ObjectPath(setFromAt, Vector3.up * Lift, World(at), e);
        Place(set, setCentre, setAt, rot);
        if (card != null) Place(card.transform, cardFace, setAt + rot * cardInSetAt, rot * cardInSetRot);
        ShowPieces(true);
    }

    static void TickHoldPocket()
    {
        if (set == null) { CallClosed(); Cleanup(true); return; }
        var cam = Cam();
        if (cam != null) ReadCamera(cam);
        clock += gamePaused ? 0f : Time.deltaTime;
        var k = Mathf.Clamp01(clock / I.BlendOut);
        var p = 1f - FrontRoomsCameraRig.SineOut(1f - k);   // the return's curve: fastest at the start, settling
        TanOf(cam, out var tanV, out _);
        PlacePocket(p, tanV);
        ShowPieces(p < 1f - HideBelow);
        if (k >= 1f) { CallClosed(); Cleanup(true); }
    }

    // The carrier on the crosshair, in front of the first surface the eye's ray meets (contract_check 4.6: the aim asks the registry
    // only up to the physics hit), its thin box square to the view.
    static void PlaceHoldCarrier(Camera cam)
    {
        if (carrierObject == null) return;
        var forward = camRot * Vector3.forward;
        var dist = HoldAim;
        var body = Body(cam);
        var n = Physics.RaycastNonAlloc(camPos, forward, hits, HoldAim + .05f, ~0, QueryTriggerInteraction.Ignore);
        for (var i = 0; i < n; i++)
        {
            var c = hits[i].collider;
            if (c == null || c is CharacterController || (body != null && c.transform.IsChildOf(body))) continue;
            dist = Mathf.Min(dist, hits[i].distance - .05f);
        }
        carrierObject.transform.SetPositionAndRotation(camPos + forward * Mathf.Max(HoldAimMin, dist), camRot);
    }

    // ---------------------------------------------------------------- the runner (after FrontRoomsInspect's: DefaultExecutionOrder 1000)
    static void Tick()
    {
        if (state == State.Idle)
        {
            if (orphan != null && !(FrontRoomsInspect.Active && ReferenceEquals(FrontRoomsInspect.Current, orphan.GetComponent<FrontRoomsInspectable>()))) { Kill(orphan); orphan = null; }
            return;
        }
        try
        {
            switch (state)
            {
                case State.Queued: TickQueued(); break;
                case State.Holding: TickHold(); break;
                case State.HoldPocket: TickHoldPocket(); break;
                default: TickShot(); break;
            }
        }
        catch (Exception e)
        {
            Debug.LogException(e);
            if (FrontRoomsInspect.Active && ReferenceEquals(FrontRoomsInspect.Current, carrier)) FrontRoomsInspect.RequestEnd();
            CallClosed();
            Cleanup(true);
        }
    }

    static void TickQueued()
    {
        // The answer comes in the take's frame (or the next C5b). Past the next frame it never will (an exception cut UpdateMapPlay):
        // refused after true. The carrier goes, so a late commit refuses it (CanShowInspect's t != null) and its answer is ignored.
        if (carrier == null || set == null || Time.frameCount > queuedFrame + 1)
        {
            Cleanup(true);
            CallClosed();
        }
    }

    static void TickShot()
    {
        // The close-up is over (it finished, was aborted, or the carrier went): closed() if still due, and everything goes.
        if (carrier == null || !FrontRoomsInspect.Active || !ReferenceEquals(FrontRoomsInspect.Current, carrier))
        {
            CallClosed();
            Cleanup(true);
            return;
        }
        // A piece went while it holds: the game ends it (WantsEnd), never by touching the carrier (contract_check 4.2).
        if (set == null || card == null) FrontRoomsInspect.RequestEnd();
        // The return began without our Closed (not expected): pocket from here.
        if (state == State.Open && FrontRoomsInspect.Closing) { BeginPocket(); CallClosed(); }
        var cam = Cam();
        var shot = FrontRoomsInspect.Shot;
        if (cam == null || shot == null) return;
        ReadCamera(cam);
        TanOf(cam, out var tanV, out var tanH);
        var w = shot.EasedWeight;
        if (state == State.Pocket)
        {
            // From the poses at the press toward a point below the frame's bottom right, on the return's own weight (BlendOut, sine).
            var p = pocketFrom > 1e-4f ? Mathf.Clamp01(1f - w / pocketFrom) : 1f;
            PlacePocket(p, tanV);
            ShowPieces(w >= HideBelow && p < 1f);
            return;
        }
        var comp = Composition(cam.aspect, tanV, tanH);
        CardTarget(comp, tanV, tanH, out var cardAt, out var d);
        lastD = d;
        var setAt = SetTarget(cam, comp, d, tanV, tanH);
        var r = shot.RotationWeight;
        if (set != null)
            Place(set, setCentre, FrontRoomsInspect.ObjectPath(setFromAt, Vector3.up * Lift, World(setAt), w),
                Quaternion.Slerp(setFromRot, camRot * ProductView(setAt), r));
        if (card != null)
        {
            // Square on: the face toward the eye, text-up = camera up, parallel to the image plane wherever it sits (no keystone).
            var cardRot = camRot * Quaternion.LookRotation(Vector3.back, Vector3.up) * cardFrame;
            var slide = Vector3.ProjectOnPlane(camPos - cardFromAt, Vector3.up);
            slide = slide.sqrMagnitude > 1e-8f ? slide.normalized * CardSlide : Vector3.zero;
            Place(card.transform, cardFace, FrontRoomsInspect.ObjectPath(cardFromAt, slide, World(cardAt), Delayed(w)),
                Quaternion.Slerp(cardFromRot, cardRot, Delayed(r)));
        }
        ShowPieces(true);
    }

    // ---------------------------------------------------------------- the composition (camera-local: x right, y up, z ahead)
    /// <summary>The card's centre (viewport) and share of the frame height in the free rect, eased over the core's reframe rule when the
    /// free rect changes (a handheld's TEXT panel: 0.30 s + 0.12 s a metre, 0.40-0.55 s, sine, x1.5 at Camera motion 50 %, a cut at
    /// Off), timed on FrontRoomsInspect.Age so it holds under the pause sheet.</summary>
    static Vector3 Composition(float aspect, float tanV, float tanH)
    {
        var free = FrontRoomsInspect.FreeScreenRect;
        var cy = FrontRoomsHandheld.Active ? .5f : DesktopCentreY;
        var target = new Vector3(free.x + free.width * .5f, free.y + free.height * cy, Share(free, aspect));
        var age = FrontRoomsInspect.Age;
        if (!compSet)
        {
            compSet = true;
            compFrom = compTo = target;
            compK = 1f;
            compAge = age;
            return target;
        }
        if (compK < 1f) compK = compSeconds > 0f ? Mathf.Min(1f, compK + Mathf.Max(0f, age - compAge) / compSeconds) : 1f;
        compAge = age;
        if ((target - compTo).sqrMagnitude > 1e-10f)
        {
            var now = Vector3.Lerp(compFrom, compTo, FrontRoomsCameraRig.SineIn(compK));
            CardTarget(now, tanV, tanH, out var a, out _);
            CardTarget(target, tanV, tanH, out var b, out _);
            var seconds = Mathf.Clamp(I.TravelBase + I.TravelPerMetre * Vector3.Distance(a, b), I.TravelMin, I.TravelMax);
            var motion = FrontRoomsSettings.CameraMotionScale;
            compSeconds = motion <= 0f ? 0f : motion < 1f ? seconds * I.HalfMotionTimeScale : seconds;
            compFrom = now;
            compTo = target;
            compK = compSeconds > 0f ? 0f : 1f;
        }
        return Vector3.Lerp(compFrom, compTo, FrontRoomsCameraRig.SineIn(compK));
    }

    /// <summary>The card's face centre for a composition: its distance makes its height the share of the frame (d = H / (s 2 tan(v/2))).</summary>
    static void CardTarget(Vector3 comp, float tanV, float tanH, out Vector3 at, out float d)
    {
        d = CardH / (Mathf.Max(comp.z, .05f) * 2f * tanV);
        at = new Vector3((2f * comp.x - 1f) * tanH * d, (2f * comp.y - 1f) * tanV * d, d);
    }

    /// <summary>The set's bounds centre: behind and below the card at SetDepth x d on its screen spot, pulled nearer by a surface on the
    /// way (a sphere swept from the eye), never nearer than SetMinDepth x d.</summary>
    static Vector3 SetTarget(Camera cam, Vector3 comp, float d, float tanV, float tanH)
    {
        var ray = new Vector3((2f * (comp.x + SetRight) - 1f) * tanH, (2f * (comp.y - comp.z * .5f - SetBelow) - 1f) * tanV, 1f);
        var perMetre = ray.magnitude;
        var depth = SetDepth * d;
        var reach = Sweep(cam, camRot * (ray / perMetre), perMetre * depth, SetSweep);
        if (reach < perMetre * depth) depth = Mathf.Max(SetMinDepth * d, reach / perMetre);
        return ray * depth;
    }

    /// <summary>The set's product view on its line of sight: the front toward the eye, the top seen at SetPitch, yawed SetYaw.</summary>
    static Quaternion ProductView(Vector3 at)
    {
        var los = at.sqrMagnitude > 1e-8f ? at.normalized : Vector3.forward;
        var up = Vector3.ProjectOnPlane(Vector3.up, los);
        if (up.sqrMagnitude < 1e-6f) up = Vector3.ProjectOnPlane(Vector3.forward, los);
        var facing = Quaternion.LookRotation(-los, up.normalized);
        return Quaternion.AngleAxis(SetPitch, facing * Vector3.right) * facing * Quaternion.AngleAxis(SetYaw, Vector3.up);
    }

    /// <summary>Both pieces from their camera-local poses at the press toward their pocket points, the card tipping face-down.</summary>
    static void PlacePocket(float p, float tanV)
    {
        if (set != null) Place(set, setCentre, World(PocketPath(setFromAt, p, tanV)), camRot * setFromRot);
        if (card != null)
            Place(card.transform, cardFace, World(PocketPath(cardFromAt, p, tanV)),
                camRot * Quaternion.Slerp(cardFromRot, Quaternion.AngleAxis(-PocketTip, Vector3.right) * cardFromRot, p));
    }

    // A quadratic Bezier from the pose at the press to below the frame's bottom right, swinging a little to the right on the way down.
    static Vector3 PocketPath(Vector3 from, float p, float tanV)
    {
        var z = Mathf.Max(.08f, from.z - PocketNear * pocketD);
        var to = new Vector3(from.x + PocketRight * pocketD, -PocketDown * z * tanV, z);
        var mid = Vector3.Lerp(from, to, .5f) + Vector3.right * (PocketRight * pocketD * .5f);
        var u = 1f - p;
        return u * u * from + 2f * u * p * mid + p * p * to;
    }

    // ---------------------------------------------------------------- helpers
    static float Delayed(float w) => Mathf.Clamp01((w - CardDelay) / (1f - CardDelay));

    static Camera Cam()
    {
        // Before the launch's first close-up the rig camera may be unknown (the Examine hold): the main camera then.
        var c = FrontRoomsInspect.RigCamera;
        return c != null ? c : Camera.main;
    }

    static void ReadCamera(Camera cam)
    {
        var t = cam.transform;
        camPos = t.position;
        camRot = t.rotation;
    }

    // Tangents of the half angles the camera draws now (a handheld squarer than 16:9 draws a wider FOV: the fill stays exact).
    static void TanOf(Camera cam, out float tanV, out float tanH)
    {
        var fov = cam != null ? Mathf.Clamp(cam.fieldOfView, 1f, 179f) : 76f + FovDelta;
        tanV = Mathf.Tan(fov * .5f * Mathf.Deg2Rad);
        tanH = tanV * (cam != null ? Mathf.Max(cam.aspect, .1f) : 16f / 9f);
    }

    static Vector3 World(Vector3 local) => camPos + camRot * local;

    // A piece placed so its reference point (the card's face centre, the set's bounds centre) is at `at` with rotation `rot`.
    static void Place(Transform t, Vector3 refLocal, Vector3 at, Quaternion rot) =>
        t.SetPositionAndRotation(at - rot * Vector3.Scale(refLocal, t.lossyScale), rot);

    // The player's body under the rig (FrontRoomsCameraRig.Attach: body / "Eye" / camera): never a surface for our sweeps. A camera not
    // under the rig has none (its capsule is still skipped as a CharacterController).
    static Transform Body(Camera cam)
    {
        var eye = cam.transform.parent;
        return eye != null && eye.name == "Eye" ? eye.parent : null;
    }

    static float Sweep(Camera cam, Vector3 dir, float length, float radius)
    {
        var body = Body(cam);
        var reach = length;
        var n = Physics.SphereCastNonAlloc(camPos, radius, dir, hits, length, ~0, QueryTriggerInteraction.Ignore);
        for (var i = 0; i < n; i++)
        {
            var c = hits[i].collider;
            if (c == null || c is CharacterController || (body != null && c.transform.IsChildOf(body))) continue;
            reach = Mathf.Min(reach, hits[i].distance);
        }
        return reach;
    }

    /// <summary>Held every frame while we own the set (contract_check 3.7: the station's SetVisible would bring the found card back).</summary>
    static void ShowPieces(bool show)
    {
        for (var i = 0; i < setRenderers.Count; i++)
        {
            var r = setRenderers[i];
            if (r != null && r.enabled != show) r.enabled = show;
        }
        for (var i = 0; i < foundCard.Count; i++)
        {
            var r = foundCard[i];
            if (r != null && r.enabled) r.enabled = false;
        }
        for (var i = 0; i < cardRenderers.Count; i++)
        {
            var r = cardRenderers[i];
            if (r != null && r.enabled != show) r.enabled = show;
        }
    }

    /// <summary>Everything goes: the hero card, the set when it is ours (destroySet), and the carrier, which is never destroyed while it
    /// is the open close-up's target (that raises AbortRequested: contract_check 4.2), so then the game is asked to end it instead.</summary>
    static void Cleanup(bool destroySet)
    {
        state = State.Idle;
        if (carrierObject != null)
        {
            // Still the open target: the game is asked to end it, and the idle tick destroys the carrier once the close-up is over.
            if (FrontRoomsInspect.Active && ReferenceEquals(FrontRoomsInspect.Current, carrier)) { FrontRoomsInspect.RequestEnd(); orphan = carrierObject; }
            else Kill(carrierObject);
        }
        Kill(card);
        if (destroySet && set != null) Kill(set.gameObject);
        carrierObject = null;
        carrier = null;
        card = null;
        set = null;
        setRenderers.Clear();
        foundCard.Clear();
        cardRenderers.Clear();
        compSet = false;
    }

    static void Kill(GameObject go)
    {
        if (go == null) return;
        if (Application.isPlaying) UnityEngine.Object.Destroy(go);
        else UnityEngine.Object.DestroyImmediate(go);
    }

    static void EnsureRunner()
    {
        if (runner != null || !Application.isPlaying) return;
        // Like FrontRoomsInspect's runner: hidden, kept across R restarts (it holds no state of its own).
        var go = new GameObject("FrontRoomsPhoneSetShot runner") { hideFlags = HideFlags.HideAndDontSave };
        UnityEngine.Object.DontDestroyOnLoad(go);
        runner = go.AddComponent<Runner>();
    }

    /// <summary>After FrontRoomsInspect's runner (its LateUpdate places the carrier and drives the look), so the pieces never lag the
    /// camera by a frame (brief risk 4).</summary>
    [AddComponentMenu("")]
    [DefaultExecutionOrder(1000)]
    sealed class Runner : MonoBehaviour
    {
        void LateUpdate() => Tick();

        void OnDestroy()
        {
            if (runner == this) runner = null;
        }
    }
}
